/* Rebuilds the current screen as an image for a transition.

   The console only combines its layers while it outputs the picture, so there is no complete frame in memory to copy.
   The background and the tiles are read from VDP2 memory at their current scroll positions, and the sprites from the
   VDP1's frame buffer. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "transitions.h"

#define SPRITE_FRAME 0x05C80000 /* the frame buffer that is not displayed */
#define SPRITE_FRAME_WIDTH 512
#define BACKGROUND_CELLS VDP2_MEMORY
#define TILE_CELLS (VDP2_MEMORY + 0x40000)

#define CELL_PIXELS (CELL_SIZE * CELL_SIZE)
#define CELL_ROWS 15    /* enough for any scroll position */
#define CELL_COLUMNS 21
#define WIDE_COLUMNS 24 /* the width of the image */

/* A pixel in the frame buffer is either a 15-bit color with DIRECT_COLOR, or a color index in bits 0 to 7 with the
   palette in bits 8 and 9 and the priority in bits 13 and 14. 0 is empty. */
#define BLACK DIRECT_COLOR

/* Sprite palettes for TRANSITION_BACKGROUND_ALONE */
enum {
    COLORS_WORLD1 = 0,
    COLORS_WORLD1_LEVEL16 = 1,
    COLORS_WORLD2 = 2,
    COLORS_WORLD4_LEVEL4_11 = 3,
    COLORS_WORLD4 = 4,
    COLORS_WORLD5 = 5,
    COLORS_WORLD6 = 6,
    COLORS_WORLD3 = 7
};

/* Never set (see PUT_SPRITE_PIXEL) */
extern u16 *transition_colors_5;
extern u16 *transition_colors_6;

/* The macros below are parts of transition_draw_picture and share its variables: x is a column of tiles or a sprite
   pixel, y a line or a row of tiles, n a counter, and k an index into the image. */

#define FOR_EACH_PIXEL \
    for (y = 0, k = IMAGE_SCREEN_START; y < SCREEN_HEIGHT; k += IMAGE_WIDTH - SCREEN_WIDTH, y++) \
        for (n = 0; n < SCREEN_WIDTH; k++, n++)

/* Swaps the frame buffers once more to get at the sprites, then only on request. */
#define WAIT_FOR_SPRITES() \
    frame_change_set_interval(0xFFFF); \
    frame_change_wait(); \
    src = (u16 *)SPRITE_FRAME;

/* In tiles. The last band ends where the background does. */
#define MEASURE_BACKGROUND() \
    width = background_widths_by_world[current_world][level_background]; \
    height = background_bands[current_world - 1][level_background] \
        [background_band_counts_by_world[current_world][level_background]][0] / CELL_SIZE;

/* COLUMN and ROW are the tile at the upper left corner of the screen. dst is its position in the image (up to 16 pixels
   outside the screen). */
#define BEGIN_CELLS(LEFT, TOP, COLUMN, ROW) \
    COLUMN = LEFT / CELL_SIZE; \
    ROW = TOP / CELL_SIZE; \
    dst = transition_image_buffer; \
    dst += (IMAGE_BORDER - (TOP - ROW * CELL_SIZE)) * IMAGE_WIDTH + (IMAGE_BORDER - (LEFT - COLUMN * CELL_SIZE));

/* The background repeats horizontally. */
#define COPY_REPEATED_BACKGROUND(FIRST_COLUMN, COLUMNS, COPY) \
    for (y = row, n = 0; y < row + CELL_ROWS; y++) \
        for (x = FIRST_COLUMN; x < FIRST_COLUMN + COLUMNS; x++, n++) { \
            src = (u16 *)BACKGROUND_CELLS; \
            src += (y * width + x % width) * CELL_PIXELS; \
            COPY(src, dst, n); \
        }

/* Copies the tiles unscrolled. After that each line is rotated left within the image by the scroll of its band. */
#define COPY_BACKGROUND_IN_BANDS() \
    top = background_shown_y % (height * CELL_SIZE); \
    row = top / CELL_SIZE; \
    dst = transition_image_buffer; \
    dst += (IMAGE_BORDER - (top - row * CELL_SIZE)) * IMAGE_WIDTH; \
    COPY_REPEATED_BACKGROUND(0, WIDE_COLUMNS, transition_copy_cell_wide_row) \
    for (from = 0, y = 0; y < background_band_counts_by_world[current_world][level_background]; y++) { \
        for (x = from; x < background_bands[current_world - 1][level_background][y][0]; x++) \
            if (x >= row * CELL_SIZE && x < row * CELL_SIZE + CELL_ROWS * CELL_SIZE) { \
                dst = transition_image_buffer; \
                dst += (x - row * CELL_SIZE + (IMAGE_BORDER - (top - row * CELL_SIZE))) * IMAGE_WIDTH; \
                k = band_scroll_x[y]; \
                line_source = dst + k; \
                for (n = 0; n < SCREEN_WIDTH; n++) { \
                    if (k == IMAGE_WIDTH) { \
                        line_source = dst; \
                        k = 0; \
                    } \
                    color = *line_source++; \
                    line[n] = color; \
                    k++; \
                } \
                dst += IMAGE_BORDER; \
                for (n = 0; n < SCREEN_WIDTH; n++) { \
                    color = line[n]; \
                    *dst++ = color; \
                } \
            } \
        from = background_bands[current_world - 1][level_background][y][0]; \
    }

#define COPY_LEVEL_TILES() \
    left2 = camera_x; \
    top2 = camera_y; \
    BEGIN_CELLS(left2, top2, column2, row2) \
    for (y = row2, n = 0; y < row2 + CELL_ROWS; y++) \
        for (x = column2; x < column2 + CELL_COLUMNS; x++, n++) { \
            cells = (u8 *)TILE_CELLS; \
            tile = ((MapCell *)level_map.map)[y * level_map.w + x].tile; \
            cells += tile * CELL_PIXELS; \
            transition_tile_colors = tile_palette_colors[tile_palette_numbers[tile]]; \
            transition_copy_indexed_cell(cells, dst, n); \
        }

/* The mask leaves only palettes 0 to 3, the other cases are dead. */
#define PUT_FROM_TABLE(COLORS) \
    transition_image_pointer[k] = COLORS[x & 255] | DIRECT_COLOR; \
    break;
#define PUT_SPRITE_PIXEL() \
    switch ((x >> 8) & 3) { \
    case 0: PUT_FROM_TABLE(transition_colors_0) \
    case 1: PUT_FROM_TABLE(transition_colors_1) \
    case 2: PUT_FROM_TABLE(transition_colors_2) \
    case 3: PUT_FROM_TABLE(transition_colors_3) \
    case 4: PUT_FROM_TABLE(transition_colors_4) \
    case 5: PUT_FROM_TABLE(transition_colors_5) \
    case 6: PUT_FROM_TABLE(transition_colors_6) \
    case 7: PUT_FROM_TABLE(transition_colors_7) \
    }

/* RGB sprites are always behind the tiles and are blended with the background. */
#define COPY_SPRITES_BEHIND_TILES() \
    FOR_EACH_PIXEL { \
        x = src[y * SPRITE_FRAME_WIDTH + n]; \
        if (x != 0) { \
            if (x & DIRECT_COLOR) { \
                BLEND_PIXEL(transition_image_pointer[k], x) \
            } else if (order[(x >> 13) & 3] < level) \
                PUT_SPRITE_PIXEL() \
        } \
    }

#define COPY_SPRITES_BEFORE_TILES() \
    src = (u16 *)SPRITE_FRAME; \
    FOR_EACH_PIXEL { \
        x = src[y * SPRITE_FRAME_WIDTH + n]; \
        if (x != 0 && !(x & DIRECT_COLOR) && order[(x >> 13) & 3] > level) \
            PUT_SPRITE_PIXEL() \
    }

/* transition_picture_type has to be set before. mode is one of the COLORS_ constants and only matters for
   TRANSITION_BACKGROUND_ALONE. */
void transition_draw_picture(u16 mode) {
    u16 order[4];  /* VDP2 priorities of the sprites. The fourth is never set because no sprite uses it. */
    u16 line[385]; /* a line of the background while it is shifted */
    u16 *src;
    u8 *cells;
    u16 *dst;
    u16 *line_source;
    s32 x, y;
    u16 n;
    s32 left, row, top, column;
    s32 left2, top2, column2, row2;
    u16 width, height;
    u16 x0, x1, y0, y1;
    s32 tile, color;
    s32 k;
    u16 from;
    u16 level;     /* priority of the tiles */

    transition_image_pointer = transition_image_buffer;
    order[0] = 3;
    order[1] = 7;
    order[2] = 5;
    level = 4;
    switch (transition_picture_type) {
    case TRANSITION_FROM_VIGNETTE:
        /* The comparisons also blacken the first row and the first column of the vignette. */
        x0 = (SCREEN_WIDTH - picture_width) / 2;
        x1 = x0 + picture_width;
        y0 = (SCREEN_HEIGHT - picture_height) / 2;
        y1 = y0 + picture_height;
        src = (u16 *)SPRITE_FRAME;
        FOR_EACH_PIXEL {
            if (y <= y0 || y >= y1 || n <= x0 || n >= x1)
                transition_image_pointer[k] = BLACK;
            else
                transition_image_pointer[k] = src[y * SPRITE_FRAME_WIDTH + n];
        }
        break;

    case TRANSITION_BACKGROUND_ALONE:
        MEASURE_BACKGROUND()
        left = background_scroll_x % (width * CELL_SIZE);
        top = background_scroll_y % (height * CELL_SIZE);
        BEGIN_CELLS(left, top, column, row)
        for (y = row, n = 0; y < row + CELL_ROWS; y++)
            for (x = column; x < column + CELL_COLUMNS; x++, n++) {
                src = (u16 *)BACKGROUND_CELLS;
                src += (y * width + x) * CELL_PIXELS;
                transition_copy_cell(src, dst, n);
            }
        WAIT_FOR_SPRITES()
        switch (mode) {
        case COLORS_WORLD1:
            transition_colors_0 = world1_sprite_colors;
            break;
        case COLORS_WORLD1_LEVEL16:
            transition_colors_0 = world1_level16_sprite_colors;
            break;
        case COLORS_WORLD2:
            transition_colors_0 = world2_sprite_colors;
            break;
        case COLORS_WORLD4_LEVEL4_11:
            transition_colors_0 = world4_level4_11_sprite_colors;
            break;
        case COLORS_WORLD4:
            transition_colors_0 = world4_sprite_colors;
            break;
        case COLORS_WORLD5:
            transition_colors_0 = world5_sprite_colors;
            break;
        case COLORS_WORLD6:
            transition_colors_0 = world6_sprite_colors;
            break;
        case COLORS_WORLD3:
            transition_colors_0 = world3_sprite_colors;
            break;
        }
        FOR_EACH_PIXEL {
            x = src[y * SPRITE_FRAME_WIDTH + n];
            if (x != 0) {
                if (x & DIRECT_COLOR)
                    transition_image_pointer[k] = x;
                else
                    transition_image_pointer[k] = transition_colors_0[x & 255] | DIRECT_COLOR;
            }
        }
        break;

    case TRANSITION_BACKGROUND_WHOLE:
        transition_choose_colors();
        if (current_world == WORLD_BAND_LAND) {
            if (level_background_pages[current_world][current_level - 1] == 1)
                blend_old_share = 22;
            else if (level_background_pages[current_world][current_level - 1] == 2)
                blend_old_share = 27;
        } else
            blend_old_share = 0;
        MEASURE_BACKGROUND()
        left = band_scroll_x[0] % (width * CELL_SIZE);
        top = background_shown_y % (height * CELL_SIZE);
        BEGIN_CELLS(left, top, column, row)
        COPY_REPEATED_BACKGROUND(column, CELL_COLUMNS, transition_copy_cell)
        WAIT_FOR_SPRITES()
        COPY_SPRITES_BEHIND_TILES()
        COPY_LEVEL_TILES()
        COPY_SPRITES_BEFORE_TILES()
        break;

    case TRANSITION_BACKGROUND_BANDS:
        transition_choose_colors();
        if (current_world == WORLD_PICTURE_CITY && level_background_pages[current_world][current_level - 1] == 0)
            blend_old_share = 16;
        else
            blend_old_share = 0;
        MEASURE_BACKGROUND()
        COPY_BACKGROUND_IN_BANDS()
        WAIT_FOR_SPRITES()
        COPY_SPRITES_BEHIND_TILES()
        COPY_LEVEL_TILES()
        COPY_SPRITES_BEFORE_TILES()
        break;

    case TRANSITION_BACKGROUND_MIXED:
        transition_choose_colors();
        if (level_background_pages[current_world][current_level - 1] == 1)
            blend_old_share = 11;
        else if (level_background_pages[current_world][current_level - 1] == 2)
            blend_old_share = 6;
        WAIT_FOR_SPRITES()
        FOR_EACH_PIXEL {
            x = src[y * SPRITE_FRAME_WIDTH + n];
            if (x == 0)
                transition_image_pointer[k] = BLACK;
            else if (x & DIRECT_COLOR)
                transition_image_pointer[k] = x;
        }
        MEASURE_BACKGROUND()
        left = band_scroll_x[0] % (width * CELL_SIZE);
        top = background_shown_y % (height * CELL_SIZE);
        BEGIN_CELLS(left, top, column, row)
        COPY_REPEATED_BACKGROUND(column, CELL_COLUMNS, transition_blend_cell)
        COPY_LEVEL_TILES()
        COPY_SPRITES_BEFORE_TILES()
        break;

    case TRANSITION_BANDS_ALONE:
        transition_choose_colors();
        MEASURE_BACKGROUND()
        COPY_BACKGROUND_IN_BANDS()
        WAIT_FOR_SPRITES()
        FOR_EACH_PIXEL {
            x = src[y * SPRITE_FRAME_WIDTH + n];
            if (x != 0) {
                if (x & DIRECT_COLOR)
                    transition_image_pointer[k] = x;
                else
                    PUT_SPRITE_PIXEL()
            }
        }
        break;
    }
}

/* Called by world_run when level_ending is set. Only six levels have a transition here. */
void transition_prepare_world_end(void) {
    if (transition_forbidden != 0)
        goto none;
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        if (current_level != 16)
            goto none;
        transition_picture_type = TRANSITION_BACKGROUND_ALONE;
        transition_requested = 1;
        transition_draw_picture(COLORS_WORLD1_LEVEL16);
        return;
    case WORLD_BAND_LAND:
        if (current_level != 16)
            goto none;
        transition_picture_type = TRANSITION_BACKGROUND_ALONE;
        transition_requested = 1;
        transition_draw_picture(COLORS_WORLD2);
        return;
    case WORLD_BLUE_MOUNTAINS:
        if (current_level != 10)
            goto none;
        transition_picture_type = TRANSITION_BACKGROUND_ALONE;
        transition_requested = 1;
        transition_draw_picture(COLORS_WORLD3);
        return;
    case WORLD_PICTURE_CITY:
        if (current_level == 4) {
            transition_picture_type = TRANSITION_BACKGROUND_ALONE;
            transition_requested = 1;
        } else if (current_level == 11) {
            transition_picture_type = TRANSITION_BANDS_ALONE;
            transition_requested = 1;
        } else
            goto none;
        transition_draw_picture(COLORS_WORLD4_LEVEL4_11);
        return;
    case WORLD_CAVES:
        if (current_level != 11)
            goto none;
        transition_picture_type = TRANSITION_BACKGROUND_ALONE;
        transition_requested = 1;
        transition_draw_picture(COLORS_WORLD5);
        return;
    case WORLD_CANDY_CHATEAU:
    none:
        transition_requested = 0;
        return;
    }
}

/* The timed levels behind a magician. They are numbered after the regular levels of a world. */
#define IS_MAGICIANS_LEVEL(LEVEL) \
    ((current_world == WORLD_DREAM_FOREST && (LEVEL == 18 || LEVEL == 19 || LEVEL == 20 || LEVEL == 21)) \
     || (current_world == WORLD_BAND_LAND && (LEVEL == 17 || LEVEL == 18)) \
     || ((current_world == WORLD_BLUE_MOUNTAINS || current_world == WORLD_PICTURE_CITY) \
         && (LEVEL == 12 || LEVEL == 13)) \
     || (current_world == WORLD_CAVES && LEVEL == 12))

/* Called by world_run if another level of the world follows. */
void transition_prepare_next_level(void) {
    s32 world;
    s8 *types;

    if (IS_MAGICIANS_LEVEL(current_level)) {
        transition_requested = 0;
        return;
    }
    if (IS_MAGICIANS_LEVEL(requested_level)) {
        transition_requested = 0;
        return;
    }
    if (current_world == WORLD_BAND_LAND && current_level == 15) {
        transition_requested = 0;
        return;
    }
    world = current_world;
    types = (s8 *)level_background_types + world * 25;
    switch (types[current_level]) {
    case BACKGROUND_WHOLE:
        if (world == WORLD_BAND_LAND
            && (level_background_pages[world][current_level - 1] == 1
                || level_background_pages[world][current_level - 1] == 2))
            transition_picture_type = TRANSITION_BACKGROUND_MIXED;
        else
            transition_picture_type = TRANSITION_BACKGROUND_WHOLE;
        transition_requested = 1;
        break;
    case BACKGROUND_BANDS:
        transition_picture_type = TRANSITION_BACKGROUND_BANDS;
        transition_requested = 1;
        break;
    case BACKGROUND_STILL:
        transition_picture_type = TRANSITION_BACKGROUND_ALONE;
        transition_requested = 1;
        break;
    default:
        transition_requested = 0;
    }
    if (transition_requested)
        transition_draw_picture(0);
}
