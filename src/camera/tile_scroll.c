/* Scrolling of the level and its background on the slave CPU.

   The level layer is one page of 32 by 32 tiles and works as a ring buffer in both directions. The screen shows 20 by
   14 of them. Whenever the camera has moved by a tile, the row or column of the map that comes into view overwrites one
   that is off screen.

   A background that scrolls horizontally is divided into bands with their own speeds. This uses the line scroll table
   of NBG1. One that scrolls vertically has three groups of columns instead and uses the vertical cell scroll table.
   Both tables are prepared one frame ahead and copied to VRAM at the start of the next.

   The CPUs have separate caches. The map and game_paused are written by the master CPU and are therefore read
   uncached. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "slave_cpu.h"

#define LEVEL_PAGE (VDP2_MEMORY + 0x7F000)      /* two halfwords per name */
#define BACKGROUND_PAGE (VDP2_MEMORY + 0x3F000) /* one halfword per name */
#define BACKGROUND_PAGE_2 (VDP2_MEMORY + 0x3F800)
#define COLUMN_TABLE (VDP2_MEMORY + 0x37800)
#define LINE_TABLE (VDP2_MEMORY + 0x37C00)

#define PAGE_NAMES 32
#define PAGE_PIXELS 512

#define BAND_END(band) background_bands[scroll_world - 1][scroll_background][band][0]
#define BAND_SLOWNESS(band) background_bands[scroll_world - 1][scroll_background][band][1]
#define BAND_COUNT background_band_counts_by_world[scroll_world][scroll_background]
#define BACKGROUND_WIDTH (background_widths_by_world[scroll_world][scroll_background] * 16)

/* The palettes of a level. Each tile belongs to a palette class, and the position of the class in level_palette_classes
   selects the palette. The first index is the world, the second the level - 1. There is no world 0, so its rows overlap
   other data. */
extern u8 level_palette_class_counts[][25];
extern u8 level_palette_classes[][25][10];
extern s16 palette_class_slots[20]; /* position by class */

extern s32 scroll_move_x;
extern s32 scroll_move_y;

/* Map cell in the upper left corner of the screen, and the pixels of it that are scrolled off */
extern s32 scroll_corner_cell_x;
extern s32 scroll_corner_cell_y;
extern s32 scroll_cell_offset_x;
extern s32 scroll_cell_offset_y;

/* Position of the screen in the page, and the rows and columns right outside it, where the next tiles are written */
extern s32 scroll_page_x;
extern s32 scroll_page_y;
extern s32 scroll_page_top_row;
extern s32 scroll_page_bottom_row;
extern s32 scroll_page_left_column;
extern s32 scroll_page_right_column;

/* The _shown variables belong to the frame on the screen, their counterparts to the next one. */
extern u8 background_follows_x;     /* 0: the next slave_scroll_level leaves the background alone */
extern u8 background_follows_y;
extern float background_y_ratio;    /* background pixels per camera pixel */
extern s32 background_moved_y;      /* sum of the camera's y moves */
extern s32 background_shown_x;
extern s32 band_shown_x[5];
extern s32 band_shown_y[5];         /* of background_band_scrolls */
extern s32 first_band_extra_x;      /* never written */
extern s32 column_scroll_table[64]; /* 16.16 fixed point */
extern Line line_scroll_table[288];

/* Waves above the lava in Caves 10 */
extern s32 wave_line_shifts[16]; /* offsets of 16 successive lines */
extern s32 wave_shift_start;     /* index for the first line (moves on every frame) */

extern s32 scroll_unread_start;   /* never read */
extern s32 scroll_unread_moved_y; /* never read */

/* Uncached. The tile number is the first halfword of a cell. */
#define LEVEL_MAP_WIDTH (*(s16 *)((u32)&level_map.w + CACHE_THROUGH))
#define TILE_IN_CELL(cell) (*(s16 *)((u32)(level_map.map + (cell) * 4) + CACHE_THROUGH))

#define PAGE_NAME(row, column) ((s16 *)LEVEL_PAGE + (row) * PAGE_NAMES * 2 + (column) * 2)

/* Palettes count down from 6. The character number is in units of 32 bytes: a tile has 256 bytes, and the first one is
   at 0x40000 in VRAM. */
#define NAME_PALETTE(tile) ((6 - palette_class_slots[tile_palette_numbers[(u16)(tile)]]) << 4)
#define NAME_PIXELS(tile) (((tile) << 3) + 0x2000)

/* 22 by 16 tiles (one more on each side than the screen shows). */
void level_scroll_fill_page(void) {
    s32 x;
    s32 y;
    s32 column;
    s32 row;
    s16 tile;
    s16 *name;

    for (y = 0; y < level_palette_class_counts[scroll_world][scroll_with_level - 1]; y++)
        palette_class_slots[level_palette_classes[scroll_world][scroll_with_level - 1][y]] = y;
    for (y = -1; y < 15; y++) {
        for (x = -1; x < 21; x++) {
            column = scroll_page_left_column + x + 1;
            if (column >= PAGE_NAMES)
                column -= PAGE_NAMES;
            row = scroll_page_top_row + y + 1;
            if (row >= PAGE_NAMES)
                row -= PAGE_NAMES;
            tile = TILE_IN_CELL(scroll_corner_cell_x + x + (y + scroll_corner_cell_y) * scroll_map_width);
            name = PAGE_NAME(row, column);
            *name++ = NAME_PALETTE(tile);
            *name = NAME_PIXELS(tile);
        }
    }
}

/* In tiles */
#define PICTURE_WIDTH background_widths_by_world[current_world][level_background]

void background_set_up_columns(void) {
    LineTable line_table;
    u32 x;
    u32 y;
    s32 column; /* address of the name in row 0 */

    vdp2_nbg1_map_for_columns();
    for (y = 0; y < PAGE_NAMES; y++) {
        for (x = 0; x < PAGE_NAMES; x++) {
            column = x * 2 + BACKGROUND_PAGE_2;
            *(s16 *)(y * 64 + column) = (x % PICTURE_WIDTH + y % 18 * PICTURE_WIDTH) << 2;
        }
    }
    layer_lines_clear(&line_table);
    line_table.use_step = 1;
    line_table.use_x = 1;
    line_table.use_y = 1;
    line_table.use_columns = 1;
    line_table.interval = 0;
    line_table.line_address = LINE_TABLE;
    line_table.column_address = COLUMN_TABLE;
    for (y = 0; y < 256; y++) {
        line_table.lines[y].x = 0;
        line_table.lines[y].y = y * 65536.0;
        line_table.lines[y].step = 0x10000;
    }
    for (y = 0; y < 64; y++)
        line_table.columns[y] = 0;
    layer_select(LAYER_NBG1);
    layer_lines_apply(&line_table);
    layer_finish();
    for (y = 0; y < background_band_counts_by_world[current_world][level_background]; y++)
        background_band_scrolls[y] = band_shown_y[y] = 0;
}

void background_set_up_bands(void) {
    LineTable line_table;
    u32 x;
    u32 y;
    s32 column;

    vdp2_nbg1_map_for_bands();
    for (y = 0; y < PAGE_NAMES; y++) {
        for (x = 0; x < PAGE_NAMES; x++) {
            column = x * 2 + BACKGROUND_PAGE;
            *(s16 *)(y * 64 + column) = (x % PICTURE_WIDTH + y * PICTURE_WIDTH) << 2;
            /* continues the first page */
            column = x * 2 + BACKGROUND_PAGE_2;
            *(s16 *)(y * 64 + column) = ((x + PAGE_NAMES) % PICTURE_WIDTH + y * PICTURE_WIDTH) << 2;
        }
    }
    layer_lines_clear(&line_table);
    line_table.use_step = 1;
    line_table.use_x = 1;
    line_table.use_y = 1;
    line_table.use_columns = 0;
    line_table.interval = 0;
    line_table.line_address = LINE_TABLE;
    line_table.column_address = COLUMN_TABLE;
    for (y = 0; y < SCREEN_HEIGHT; y++) {
        line_table.lines[y].x = 0;
        line_table.lines[y].y = y * 65536.0;
        line_table.lines[y].step = 0x10000;
    }
    layer_select(LAYER_NBG1);
    layer_lines_apply(&line_table);
    layer_finish();
    for (y = 0; y < background_band_counts_by_world[current_world][level_background]; y++)
        band_scroll_x[y] = band_shown_x[y] = 0;
}

/* background_y_ratio is chosen so that the background reaches its bottom at the same time as the level. */
void level_scroll_begin(void) {
    s32 world;
    u16 band;
    s32 row_offset = 0;
    s32 band_offset, last_band;

    if (scroll_camera_y > scroll_map_height * 16 - SCREEN_HEIGHT)
        scroll_camera_y = scroll_map_height * 16 - SCREEN_HEIGHT;
    if (scroll_camera_x > scroll_map_width * 16 - SCREEN_WIDTH)
        scroll_camera_x = scroll_map_width * 16 - SCREEN_WIDTH;
    if (scroll_camera_x < 0)
        scroll_camera_x = 0;
    scroll_last_camera_x = scroll_camera_x;
    scroll_last_camera_y = scroll_camera_y;
    scroll_corner_cell_x = scroll_camera_x / 16;
    scroll_corner_cell_y = scroll_camera_y / 16;
    scroll_page_bottom_row = 14;
    scroll_page_top_row = PAGE_NAMES - 1;
    scroll_page_right_column = 20;
    scroll_page_left_column = PAGE_NAMES - 1;
    level_scroll_fill_page();
    scroll_page_x = scroll_camera_x - scroll_corner_cell_x * 16;
    scroll_page_y = scroll_camera_y - scroll_corner_cell_y * 16;
    scroll_cell_offset_x = scroll_page_x;
    scroll_cell_offset_y = scroll_page_y;
    loose_sprite_scroll_y = 0;
    scroll_unread_start = 0;
    scroll_unread_moved_y = 0;
    background_scroll_x = 0;
    background_shown_x = 0;
    world = scroll_world;
    /* The byte offset of BAND_END for the last band. Any simpler way to write this gives different code. */
    band_offset = background_band_counts_by_world[world][scroll_background] - 1;
    band_offset *= sizeof background_bands[0][0][0];
    row_offset = band_offset;
    last_band = row_offset + scroll_background * sizeof background_bands[0][0] +
                (world - 1) * sizeof background_bands[0];
    background_y_ratio = (float)(*(u16 *)((u8 *)background_bands + last_band) - SCREEN_HEIGHT) /
                         (scroll_map_height * 16 - SCREEN_HEIGHT);
    background_scroll_y = (s16)((float)scroll_camera_y * background_y_ratio);
    background_moved_y = 0;
    switch (level_background_types[world][scroll_with_level]) {
    case BACKGROUND_WHOLE:
    case BACKGROUND_BANDS:
    case BACKGROUND_STILL:
        for (band = 0; band < BAND_COUNT; band++)
            band_scroll_x[band] = band_shown_x[band] = 0;
        break;
    case BACKGROUND_VERTICAL:
        break;
    }
}

/* These four write the row or column that comes into view. They start one tile outside the screen and wrap around at
   the end of the page. */

void level_scroll_copy_top_row(void) {
    s32 i, column, cell;
    s16 *name;
    s16 tile;

    column = scroll_page_left_column;
    name = PAGE_NAME(scroll_page_top_row, column);
    cell = scroll_corner_cell_x + (scroll_corner_cell_y - 1) * LEVEL_MAP_WIDTH - 1;
    for (i = -1; i < 21; i++, cell++) {
        if (column++ > 31) {
            column -= PAGE_NAMES;
            name -= PAGE_NAMES * 2;
        }
        tile = TILE_IN_CELL(cell);
        *name++ = NAME_PALETTE(tile);
        *name++ = NAME_PIXELS(tile);
    }
}

void level_scroll_copy_bottom_row(void) {
    s32 i, column, cell;
    s16 *name;
    s16 tile;

    column = scroll_page_left_column;
    name = PAGE_NAME(scroll_page_bottom_row, column);
    cell = scroll_corner_cell_x + (scroll_corner_cell_y + 14) * LEVEL_MAP_WIDTH - 1;
    for (i = -1; i < 21; i++, cell++) {
        if (column++ > 31) {
            column -= PAGE_NAMES;
            name -= PAGE_NAMES * 2;
        }
        tile = TILE_IN_CELL(cell);
        *name++ = NAME_PALETTE(tile);
        *name++ = NAME_PIXELS(tile);
    }
}

void level_scroll_copy_right_column(void) {
    s32 i, row, cell;
    s16 *palette, *pixels;
    s16 tile;

    cell = scroll_corner_cell_x + 20 + (scroll_corner_cell_y - 1) * LEVEL_MAP_WIDTH;
    row = scroll_page_top_row;
    palette = PAGE_NAME(row, scroll_page_right_column);
    pixels = palette + 1;
    for (i = -1; i < 15; i++, cell += LEVEL_MAP_WIDTH, pixels += PAGE_NAMES * 2, palette += PAGE_NAMES * 2) {
        if (row++ > 31) {
            row -= PAGE_NAMES;
            pixels -= PAGE_NAMES * PAGE_NAMES * 2;
            palette -= PAGE_NAMES * PAGE_NAMES * 2;
        }
        tile = TILE_IN_CELL(cell);
        *palette = NAME_PALETTE(tile);
        *pixels = NAME_PIXELS(tile);
    }
}

void level_scroll_copy_left_column(void) {
    s32 i, row, cell;
    s16 *palette, *pixels;
    s16 tile;

    cell = scroll_corner_cell_x - 1 + (scroll_corner_cell_y - 1) * LEVEL_MAP_WIDTH;
    row = scroll_page_top_row;
    palette = PAGE_NAME(row, scroll_page_left_column);
    pixels = palette + 1;
    for (i = -1; i < 15; i++, cell += LEVEL_MAP_WIDTH, pixels += PAGE_NAMES * 2, palette += PAGE_NAMES * 2) {
        if (row++ > 31) {
            row -= PAGE_NAMES;
            pixels -= PAGE_NAMES * PAGE_NAMES * 2;
            palette -= PAGE_NAMES * PAGE_NAMES * 2;
        }
        tile = TILE_IN_CELL(cell);
        *palette = NAME_PALETTE(tile);
        *pixels = NAME_PIXELS(tile);
    }
}

/* Applied to unused_y, which is computed for every column and then dropped. */
#define WRAP_288(y) \
    if (y > 288)    \
        y -= 288;   \
    if (y < 0)      \
        y += 288

/* The table index is the column of 8 pixels. The first test of background_scroll_x is redundant because of the
   remainder. */
void background_scroll_columns(void) {
    s16 i;
    s32 scroll, unused_y;

    memcpy((void *)COLUMN_TABLE, column_scroll_table, sizeof column_scroll_table);
    scroll = band_shown_y[0] / BAND_SLOWNESS(0) * 65536.0;
    for (i = -3; i < 12; i++) {
        unused_y = background_moved_y / 2;
        WRAP_288(unused_y);
        if (i >= 0)
            column_scroll_table[i] = scroll;
    }
    scroll = band_shown_y[1] / BAND_SLOWNESS(1) * 65536.0;
    for (i = 12; i < 28; i++) {
        unused_y = background_moved_y / 4;
        WRAP_288(unused_y);
        column_scroll_table[i] = scroll;
    }
    scroll = band_shown_y[2] / BAND_SLOWNESS(2) * 65536.0;
    for (i = 28; i < 61; i++) {
        unused_y = background_moved_y / 2;
        WRAP_288(unused_y);
        column_scroll_table[i] = scroll;
    }
    if (background_scroll_x > 703)
        background_scroll_x -= BACKGROUND_WIDTH;
    if (background_scroll_x < 0)
        background_scroll_x += BACKGROUND_WIDTH;
    background_scroll_x = background_scroll_x % BACKGROUND_WIDTH;
    for (i = 0; i < BAND_COUNT; i++)
        band_shown_y[i] = background_band_scrolls[i];
    background_shown_x = background_scroll_x;
}

#define SET_LINE(line, line_x)              \
    line_scroll_table[line].x = line_x;     \
    line_scroll_table[line].y = y;          \
    line_scroll_table[line].step = 0x10000; \
    y += 0x10000

/* In Picture City 11 all bands but the first drift on their own. In Caves 10 the background waves from wave_first_line
   down, 50 lines above the lava, and more strongly toward the bottom. Both stop during a pause. */
void background_scroll_bands(void) {
    s32 band;
    s16 width;
    u8 paused;
    s32 i, start, end; /* screen lines of the band */
    s32 x, y;          /* 16.16 fixed point */
    s32 at, wave, shift;
    s16 depth;
    u16 *size;
    s32 value, scroll;

    paused = *(u8 *)((u32)&game_paused + CACHE_THROUGH);
    if (scroll_world == WORLD_PICTURE_CITY && scroll_with_level == 11 && paused == 0)
        background_scroll_x += 8;
    memcpy((void *)LINE_TABLE, line_scroll_table, sizeof line_scroll_table);
    background_shown_y = background_scroll_y;
    background_scroll_y = (s16)(s32)(scroll_camera_y * background_y_ratio);
    y = background_shown_y * 65536.0;
    width = BACKGROUND_WIDTH;
    for (band = 0; band < BAND_COUNT; band++) {
        size = background_bands[scroll_world - 1][scroll_background][band];
        band_shown_x[band] = band_scroll_x[band];
        if (scroll_world != WORLD_PICTURE_CITY || scroll_with_level != 11 || band != 0)
            band_scroll_x[band] = background_scroll_x / size[1];
        /* The value has to be read before the test. */
        band_scroll_x[band] = (value = band_scroll_x[band], band == 0) ? first_band_extra_x + value : value;
        while (band_scroll_x[band] < 0)
            band_scroll_x[band] += width;
        while (band_scroll_x[band] >= width)
            band_scroll_x[band] -= width;
        x = band_shown_x[band] * 65536.0;
        if (band != 0)
            start = BAND_END(band - 1) - background_shown_y;
        else
            start = 0;
        /* Both branches are the same. */
        if (band == BAND_COUNT - 1)
            end = *size - (scroll = background_shown_y);
        else
            end = *size - (scroll = background_shown_y);
        if (scroll_world == WORLD_CAVES && scroll_with_level == 10) {
            if (paused == 0) {
                wave_shift_start++;
                if (wave_shift_start == 16)
                    wave_shift_start = 0;
            }
            at = wave_shift_start;
            if (wave_first_line == -1000)
                continue;
            start = wave_first_line;
            if (start > SCREEN_HEIGHT)
                start = SCREEN_HEIGHT;
            if (start < 0)
                start = SCREEN_HEIGHT;
            for (i = 0; i < start; i++) {
                SET_LINE(i, x);
            }
            depth = 160;
            if (start > SCREEN_HEIGHT - 1)
                continue;
            for (i = start; i <= SCREEN_HEIGHT - 1; i++) {
                /* depth starts at 160, so the first 39 lines stay straight. */
                wave = wave_line_shifts[at];
                shift = wave * 16 / depth;
                depth--;
                if (depth < 16) {
                    shift = wave;
                    depth = 16;
                }
                if (depth > 120)
                    line_scroll_table[i].x = x;
                else
                    line_scroll_table[i].x = x + shift;
                line_scroll_table[i].y = y;
                line_scroll_table[i].step = 0x10000;
                y += 0x10000;
                at++;
                if (at == 16)
                    at = 0;
            }
        } else {
            for (i = start; i < end; i++) {
                SET_LINE(i, x);
            }
        }
    }
}

/* Height of a vertically scrolling picture. In Dream Forest it is 18 rows of tiles. The origin of 171 is unknown. */
#define PICTURE_HEIGHT_FOREST 288
#define PICTURE_HEIGHT_OTHERS 171

/* background_band_scrolls counts camera pixels, so a group wraps around at the picture height times its divisor. Only
   two worlds wrap on the way down. Their two cases differ only in form, and compile differently when written
   alike. */
#define COLUMNS_FOLLOW_UP()                                                                   \
    background_moved_y += scroll_move_y;                                                      \
    for (band = 0; band < 3; band++) {                                                        \
        background_band_scrolls[band] += scroll_move_y;                                       \
        if (scroll_world == WORLD_DREAM_FOREST) {                                             \
            if (background_band_scrolls[band] < 0)                                            \
                background_band_scrolls[band] += BAND_SLOWNESS(band) * PICTURE_HEIGHT_FOREST; \
        } else {                                                                              \
            if (background_band_scrolls[band] < 0)                                            \
                background_band_scrolls[band] += BAND_SLOWNESS(band) * PICTURE_HEIGHT_OTHERS; \
        }                                                                                     \
    }
#define COLUMNS_FOLLOW_DOWN()                                                                                 \
    background_moved_y += scroll_move_y;                                                                      \
    for (band = 0; band < 3; band++) {                                                                        \
        column_scroll = &background_band_scrolls[band];                                                       \
        *column_scroll += scroll_move_y;                                                                      \
        switch (scroll_world) {                                                                               \
        case WORLD_DREAM_FOREST:                                                                              \
            world = scroll_world;                                                                             \
            height = background_bands[world - 1][scroll_background][band][1] * PICTURE_HEIGHT_FOREST;         \
            scroll = *column_scroll;                                                                          \
            if (scroll > height)                                                                              \
                *column_scroll =                                                                              \
                    scroll - background_bands[world - 1][scroll_background][band][1] * PICTURE_HEIGHT_FOREST; \
            break;                                                                                            \
        case WORLD_BLUE_MOUNTAINS:                                                                            \
            world = scroll_world;                                                                             \
            height = background_bands[world - 1][scroll_background][band][1] * PICTURE_HEIGHT_OTHERS;         \
            scroll = *column_scroll;                                                                          \
            if (scroll > height) {                                                                            \
                scroll -= background_bands[world - 1][scroll_background][band][1] * PICTURE_HEIGHT_OTHERS;    \
                *column_scroll = scroll;                                                                      \
            }                                                                                                 \
            break;                                                                                            \
        }                                                                                                     \
    }

/* JOB_SCROLL_LEVEL (once per frame). The background is left out if slave_scroll_background has already moved it. */
void slave_scroll_level(void) {
    s16 band;
    s32 height, scroll, world;
    s32 *column_scroll;

    slave_begin_scroll_job();
    scroll_move_x = scroll_camera_x - scroll_last_camera_x;
    scroll_move_y = scroll_camera_y - scroll_last_camera_y;
    if (scroll_move_y < 0) {
        scroll_page_y += scroll_move_y;
        scroll_cell_offset_y += scroll_move_y;
        loose_sprite_scroll_y += scroll_move_y;
        if (scroll_cell_offset_y < 0) {
            if (scroll_page_y < 0)
                scroll_page_y += PAGE_PIXELS;
            scroll_cell_offset_y += 16;
            scroll_corner_cell_y--;
            if (--scroll_page_bottom_row < 0)
                scroll_page_bottom_row = PAGE_NAMES - 1;
            if (--scroll_page_top_row < 0)
                scroll_page_top_row = PAGE_NAMES - 1;
            level_scroll_copy_top_row();
        }
        scroll_unread_moved_y += scroll_move_y;
        if (background_follows_y) {
            COLUMNS_FOLLOW_UP();
        }
    }
    if (scroll_move_y > 0) {
        scroll_page_y += scroll_move_y;
        scroll_cell_offset_y += scroll_move_y;
        loose_sprite_scroll_y += scroll_move_y;
        if (scroll_cell_offset_y > 15) {
            if (scroll_page_y >= PAGE_PIXELS)
                scroll_page_y -= PAGE_PIXELS;
            scroll_cell_offset_y -= 16;
            scroll_corner_cell_y++;
            if (++scroll_page_bottom_row == PAGE_NAMES)
                scroll_page_bottom_row = 0;
            if (++scroll_page_top_row == PAGE_NAMES)
                scroll_page_top_row = 0;
            level_scroll_copy_bottom_row();
        }
        scroll_unread_moved_y += scroll_move_y;
        if (background_follows_y) {
            COLUMNS_FOLLOW_DOWN();
        }
    }
    if (scroll_move_x > 0) {
        scroll_page_x += scroll_move_x;
        scroll_cell_offset_x += scroll_move_x;
        if (scroll_cell_offset_x > 15) {
            if (scroll_page_x >= PAGE_PIXELS)
                scroll_page_x -= PAGE_PIXELS;
            scroll_cell_offset_x -= 16;
            scroll_corner_cell_x++;
            if (++scroll_page_right_column == PAGE_NAMES)
                scroll_page_right_column = 0;
            if (++scroll_page_left_column == PAGE_NAMES)
                scroll_page_left_column = 0;
            level_scroll_copy_right_column();
        }
        if (background_follows_x)
            background_scroll_x += scroll_move_x;
    }
    if (scroll_move_x < 0) {
        scroll_page_x += scroll_move_x;
        scroll_cell_offset_x += scroll_move_x;
        if (scroll_cell_offset_x < 0) {
            if (scroll_page_x < 0)
                scroll_page_x += PAGE_PIXELS;
            scroll_cell_offset_x += 16;
            scroll_corner_cell_x--;
            if (--scroll_page_right_column < 0)
                scroll_page_right_column = PAGE_NAMES - 1;
            if (--scroll_page_left_column < 0)
                scroll_page_left_column = PAGE_NAMES - 1;
            level_scroll_copy_left_column();
        }
        if (background_follows_x)
            background_scroll_x += scroll_move_x;
    }
    if (background_follows_y) {
        switch (level_background_types[scroll_world][scroll_with_level]) {
        case BACKGROUND_VERTICAL:
            if (scroll_world != WORLD_BLUE_MOUNTAINS)
                background_scroll_columns();
            break;
        case BACKGROUND_WHOLE:
        case BACKGROUND_BANDS:
            background_scroll_bands();
            break;
        }
    }
    UNDECLARED(slave_clear_busy)();
    background_follows_x = 1;
    background_follows_y = 1;
}

/* JOB_SCROLL_BACKGROUND. A move down does not clear background_follows_y, so slave_scroll_level then moves the
   background a second time. */
void slave_scroll_background(void) {
    s16 band;
    s32 height, scroll, world;
    s32 *column_scroll;

    slave_begin_scroll_job();
    scroll_move_x = scroll_camera_x - scroll_last_camera_x;
    scroll_move_y = scroll_camera_y - scroll_last_camera_y;
    if (scroll_move_y < 0) {
        background_follows_y = 0;
        COLUMNS_FOLLOW_UP();
    }
    if (scroll_move_y > 0) {
        COLUMNS_FOLLOW_DOWN();
    }
    if (scroll_move_x > 0) {
        background_follows_x = 0;
        background_scroll_x += scroll_move_x;
    }
    if (scroll_move_x < 0) {
        background_follows_x = 0;
        background_scroll_x += scroll_move_x;
    }
    switch (level_background_types[scroll_world][scroll_with_level]) {
    case BACKGROUND_VERTICAL:
        if (scroll_world != WORLD_BLUE_MOUNTAINS)
            background_scroll_columns();
        break;
    case BACKGROUND_WHOLE:
    case BACKGROUND_BANDS:
        background_scroll_bands();
        break;
    }
    UNDECLARED(slave_clear_busy)();
}
