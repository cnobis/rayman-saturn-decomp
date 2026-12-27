/* Sprites that belong to the background of a level.

   background_pieces stand behind the level and scroll with one of the background's bands. In a level with
   BACKGROUND_VERTICAL the pieces are repeated further down. In all others a piece is called a panel, and up to three
   copies stand side by side, one background width apart.

   loose_sprites stand in front of the level. Their scroll position is the camera's times a factor, and one that has
   left the screen moves on by its period and comes back in at the opposite edge.

   Neither table says where the pixels are. They are packed downward in VDP1 memory, from its end for the pieces and
   from loose_sprite_addresses for the loose sprites. Every loop below therefore subtracts the size of each sprite to
   find the next one. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"

typedef struct {
    s16 sprite_number; /* consecutive panels with the same number share their pixels */
    u16 w;
    u16 h;
    u16 x;             /* before scrolling */
    u16 y;
    u16 band;          /* counted from 1 */
} BackgroundPiece;

extern BackgroundPiece background_pieces[6][8][15]; /* [world - 1][page] */
extern s16 background_piece_counts[7][8];           /* [world][page] */
extern s16 background_widths[6][8];                 /* in tiles, [world - 1][page] */
extern s32 band_scroll_x_by_number[6];              /* band_scroll_x for bands counted from 1 */
extern s16 background_panel_scroll_y;
extern u16 last_panel_sprite;                       /* sprite_number of the previous panel */

/* Column of background_bands */
#define BAND_DIVISOR 1

/* Band.type. Panels of any other type are drawn in 15-bit color. */
enum {
    PANEL_PALETTE = 2, /* 256 colors */
    PANEL_GOURAUD,     /* one gouraud table per panel */
    PANEL_ONE_GOURAUD  /* all panels share a table */
};

#define VDP1_MEMORY_SIZE 0x80000

/* Band Land animates the gouraud tables of its panels, so they pulse. The background page of the level selects
   how. */
#define SHADING level_background_pages[current_world][current_level - 1]
enum {
    GOURAUD_ONE_SET = 1, /* a single table steps through gouraud_grays (PANEL_ONE_GOURAUD) */
    SHADING_ALL_SETS     /* 13 tables brighten and dim independently (PANEL_GOURAUD) */
};
#define SET_COUNT 13
#define DIMMEST 8 /* range of the 13 tables */
#define BRIGHTEST 19
#define GRAY(LEVEL) ((LEVEL) + ((LEVEL) << 5) + ((LEVEL) << 10))

/* Offsets in VDP1 memory. The 13 tables follow each other downward. */
#define GOURAUD_ONE_SET_ADDRESS 0x7AEB8
#define GOURAUD_FIRST_SET_ADDRESS 0x7BEF8

extern s16 panel_gouraud_one_set[4];
extern s16 gouraud_grays[6];
extern s16 gouraud_sets[SET_COUNT][4];
extern s16 gouraud_set_grays[SET_COUNT];
extern s16 gouraud_set_steps[SET_COUNT]; /* per frame */
extern u32 gouraud_address;              /* for the next panel (offset in VDP1 memory) */
extern s32 gouraud_write_address;

/* Halfwords of an entry in loose_sprites */
enum {
    LOOSE_W = 1,
    LOOSE_H,
    LOOSE_X,
    LOOSE_Y,
    LOOSE_PERIOD,      /* distance between repetitions */
    LOOSE_COLORS,      /* 256-color bank, 0 is the second bank of color RAM */
    LOOSE_ABOVE_BOTTOM /* see loose_sprites_set_y */
};
extern s16 loose_sprites[6][8][8][8];         /* [world - 1][page][sprite] */
extern s16 loose_sprite_counts[7][8];         /* [world][page] (like the next two) */
extern s16 loose_sprite_camera_factors[7][8]; /* scroll speed relative to the camera */
extern u32 loose_sprite_addresses[8][8];      /* end of the pixels in VDP1 memory */

#define OF_PAGE(TABLE) (TABLE)[current_world][level_background]
#define LOOSE_SPRITE loose_sprites[current_world - 1][level_background][i]

/* Used in this order to fill in the next command. WIDTH is in units of 8 pixels. */
#define START_SPRITE(CONTROL, MODE) \
    COMMAND->control = CONTROL; \
    COMMAND->mode = MODE;
#define SET_CHARACTER(ADDRESS, WIDTH, HEIGHT, COLOR) \
    COMMAND->character = IN_COMMAND(ADDRESS); \
    COMMAND->size = ((WIDTH) << 8) + (HEIGHT); \
    COMMAND->color = COLOR;
#define NEXT_COMMAND vdp1_command_cursor += CMD_BYTES;

#define DRAW_PIECE(X, Y) \
    START_SPRITE(DRAW_SPRITE, MODE_RGB) \
    SET_CHARACTER(address, piece->w / 8, piece->h, 0) \
    COMMAND->x = X; \
    COMMAND->y = Y; \
    NEXT_COMMAND

/* For vertical levels outside the Blue Mountains. */
void background_pieces_draw(void) {
    s32 i;
    u32 address;
    u16 x;
    u16 y;
    BackgroundPiece *piece;

    address = VDP1_MEMORY_SIZE;
    for (i = 0; i < background_piece_counts[current_world][level_background]; i++) {
        /* Indexing background_pieces compiles differently. */
        piece = (BackgroundPiece *)(i * sizeof(BackgroundPiece) + level_background * sizeof background_pieces[0][0]
                                    + (current_world - 1) * sizeof background_pieces[0] + (u8 *)background_pieces);
        x = piece->x - 24;
        y = piece->y
            - background_band_scrolls[piece->band - 1]
                  / background_bands[current_world - 1][level_background][0][BAND_DIVISOR];
        address -= piece->w * piece->h * 2;
        DRAW_PIECE(x, y)
        DRAW_PIECE(x, y + 288)
    }
}

/* Three copies below each other. */
#define PIECE_PERIOD 171
#define DRAW_COLUMN(CONTROL, LACKING, X) \
    START_SPRITE(CONTROL, MODE_RGB) \
    SET_CHARACTER(address, (piece->w - (LACKING = rest - 8)) / 8, piece->h, 0) \
    COMMAND->x = X; \
    COMMAND->y = y; \
    NEXT_COMMAND \
    START_SPRITE(CONTROL, MODE_RGB) \
    SET_CHARACTER(address, (piece->w - LACKING) / 8, piece->h, 0) \
    COMMAND->x = X; \
    COMMAND->y = y + 2 * PIECE_PERIOD; \
    NEXT_COMMAND \
    START_SPRITE(CONTROL, MODE_RGB) \
    SET_CHARACTER(address, (piece->w - LACKING) / 8, piece->h, 0) \
    COMMAND->y = y + PIECE_PERIOD; \
    COMMAND->x = X; \
    NEXT_COMMAND

/* The Blue Mountains repeat every piece three times across as well as down. The copy in the middle is flipped, and
   the distances are hard-coded for pieces 0 to 2. The pieces also scroll left at half the speed of the background.

   The pixels are stored with the width rounded up to a multiple of 8 and the size padded to 32 bytes. "lacking" is
   the rounding as a negative number. */
void background_pieces_draw_world3(void) {
    s32 rest;
    s16 x;
    s16 distance;
    s16 y;
    s32 i;
    s32 fill;
    u32 address;
    BackgroundPiece *piece;
    s32 lacking;
    s32 lacking_first;
    s32 lacking_second;
    s32 lacking_third;

    address = VDP1_MEMORY_SIZE;
    for (i = 0; i < background_piece_counts[current_world][level_background]; i++) {
        piece = &background_pieces[current_world - 1][level_background][i];
        rest = piece->w % 8;
        if (rest == 0)
            fill = (piece->w * piece->h << 1) % 32;
        else
            fill = (piece->w - (lacking = rest - 8)) * (piece->h << 1) % 32;
        if (fill)
            fill = 32 - fill;
        if (rest == 0)
            rest = 8;
        address -= ((piece->w - (lacking_first = rest - 8)) * piece->h << 1) + fill;
        x = piece->x - background_scroll_x / 2 + 24;
        y = piece->y
            - background_band_scrolls[piece->band - 1]
                  / background_bands[current_world - 1][level_background][i][BAND_DIVISOR];
        DRAW_COLUMN(DRAW_SPRITE, lacking_first, x)
        switch (i) {
        case 0:
            distance = 196;
            break;
        case 1:
            distance = 112;
            break;
        case 2:
            distance = 48;
            break;
        }
        DRAW_COLUMN(DRAW_FLIP_X, lacking_second, x + distance)
        switch (i) {
        case 0:
            distance += 62;
            break;
        case 1:
            distance += 144;
            break;
        case 2:
            distance += 208;
            break;
        }
        DRAW_COLUMN(DRAW_SPRITE, lacking_third, x + distance)
    }
}

void loose_sprites_draw_vertical(void) {
    s32 i;
    u32 address;

    address = OF_PAGE(loose_sprite_addresses);
    for (i = 0; i < OF_PAGE(loose_sprite_counts); i++) {
        address -= LOOSE_SPRITE[LOOSE_W] * LOOSE_SPRITE[LOOSE_H];
        START_SPRITE(DRAW_SPRITE, MODE_256_COLORS)
        SET_CHARACTER(address, LOOSE_SPRITE[LOOSE_W] / 8, LOOSE_SPRITE[LOOSE_H],
                      ((LOOSE_SPRITE[LOOSE_COLORS] + 1) << 8) + COLOR_PRIORITY_THIRD)
        if (OF_PAGE(loose_sprite_camera_factors) * loose_sprite_scroll_y
            > LOOSE_SPRITE[LOOSE_Y] + LOOSE_SPRITE[LOOSE_H])
            LOOSE_SPRITE[LOOSE_Y] += LOOSE_SPRITE[LOOSE_PERIOD];
        if (OF_PAGE(loose_sprite_camera_factors) * loose_sprite_scroll_y + SCREEN_HEIGHT < LOOSE_SPRITE[LOOSE_Y])
            LOOSE_SPRITE[LOOSE_Y] -= LOOSE_SPRITE[LOOSE_PERIOD];
        COMMAND->y = LOOSE_SPRITE[LOOSE_Y] - OF_PAGE(loose_sprite_camera_factors) * loose_sprite_scroll_y;
        COMMAND->x = LOOSE_SPRITE[LOOSE_X];
        NEXT_COMMAND
    }
}

/* Called when a level that does not scroll vertically begins. LOOSE_ABOVE_BOTTOM is the gap that remains below the
   sprite once the camera has reached the bottom of the level. */
void loose_sprites_set_y(void) {
    s32 i;
    s32 above;

    for (i = 0; i < OF_PAGE(loose_sprite_counts); i++) {
        above = LOOSE_SPRITE[LOOSE_ABOVE_BOTTOM];
        LOOSE_SPRITE[LOOSE_Y] = SCREEN_HEIGHT
                         - OF_PAGE(loose_sprite_camera_factors) * (SCREEN_HEIGHT - level_map_height * 16)
                         - LOOSE_SPRITE[LOOSE_H] - above;
    }
}

/* DISTANCE is the offset of a copy from the first one. NEXT_IF_ON_SCREEN drops a copy that starts beyond the right
   edge. */
#define FINISH_PANEL(ADDRESS, WIDTH, COLOR, DISTANCE) \
    SET_CHARACTER(ADDRESS, (WIDTH) >> 3, panel->h, COLOR) \
    COMMAND->x = (DISTANCE) + panel->x - scroll; \
    COMMAND->y = panel->y - background_panel_scroll_y;
#define NEXT_IF_ON_SCREEN(OTHERWISE) \
    if (COMMAND->x > SCREEN_WIDTH) \
        OTHERWISE; \
    NEXT_COMMAND

#define PALETTE_PANEL(DISTANCE) \
    START_SPRITE(DRAW_SPRITE, MODE_256_COLORS) \
    FINISH_PANEL(*address, panel->w - lacking, COLOR_RATIO_SECOND + 256, DISTANCE)

/* *address is moved from the pixels of the previous panel to those of this one. */
void background_panel_draw_palette(u32 *address, BackgroundPiece *panel) {
    s32 rest;
    s32 lacking;
    s32 fill;
    s32 scroll;

    rest = panel->w & 7;
    if (rest == 0)
        rest = 8;
    fill = (panel->w - (lacking = rest - 8)) * panel->h & 31;
    if (fill != 0)
        fill = 32 - fill;
    *address -= (panel->w - lacking) * panel->h + fill;
    scroll = band_scroll_x_by_number[panel->band];
    PALETTE_PANEL(0)
    NEXT_COMMAND
    PALETTE_PANEL(background_widths_by_world[current_world][level_background] * 16)
    NEXT_IF_ON_SCREEN(return)
    PALETTE_PANEL(background_widths_by_world[current_world][level_background] * 32)
    NEXT_IF_ON_SCREEN(return)
}

#define SHADED_PANEL(DISTANCE) \
    START_SPRITE(DRAW_SPRITE, MODE_RGB_GOURAUD) \
    COMMAND->gouraud = IN_COMMAND(gouraud_address); \
    FINISH_PANEL(*address, panel->w - lacking, 0, DISTANCE)

/* Makes NBG1 translucent. In these levels it has been put in front of the panels by sprite_palettes_load, and the
   pulsing panels shine through it. */
void background_panel_draw_shaded(u32 *address, BackgroundPiece *panel) {
    s32 rest;
    s32 lacking;
    s32 fill;
    s32 scroll;

    vdp2_set_sprite_color_calc(0, 2);
    vdp2_set_color_calc_ratio(LAYER_NBG1, 5);
    rest = panel->w & 7;
    if (rest == 0)
        rest = 8;
    lacking = rest - 8;
    fill = (panel->w - lacking) * panel->h * 2 & 31;
    if (fill != 0)
        fill = 32 - fill;
    if ((u16)panel->sprite_number != last_panel_sprite)
        *address -= (panel->w - lacking) * panel->h * 2 + fill;
    last_panel_sprite = panel->sprite_number;
    scroll = band_scroll_x_by_number[panel->band];
    SHADED_PANEL(0)
    NEXT_COMMAND
    SHADED_PANEL(background_widths_by_world[current_world][level_background] * 16)
    NEXT_IF_ON_SCREEN(return)
    SHADED_PANEL(background_widths_by_world[current_world][level_background] * 32)
    NEXT_IF_ON_SCREEN(return)
}

/* Draws no copies. rest is uninitialized if the panel shares its pixels with the previous one, and the width is still
   computed from it. */
void background_panel_draw_one_shaded(u32 *address, BackgroundPiece *panel) {
    s32 rest;
    s32 lacking;
    s32 lacking_drawn;
    s32 fill;
    s32 size;
    s32 scroll;

    vdp2_set_sprite_color_calc(0, 2);
    vdp2_set_color_calc_ratio(LAYER_NBG1, 10);
    if ((u16)panel->sprite_number != last_panel_sprite) {
        rest = panel->w & 7;
        if (rest == 0)
            rest = 8;
        size = (panel->w - (lacking = rest - 8)) * panel->h;
        fill = size * 2 & 31;
        if (fill)
            fill = 32 - fill;
        size += size;
        *address -= size + fill;
    }
    last_panel_sprite = panel->sprite_number;
    scroll = band_scroll_x[panel->band - 1];
    START_SPRITE(DRAW_SPRITE, MODE_RGB_GOURAUD)
    COMMAND->gouraud = IN_COMMAND(GOURAUD_ONE_SET_ADDRESS);
    FINISH_PANEL(*address, panel->w - (lacking_drawn = rest - 8), 0, 0)
    NEXT_COMMAND
}

#define DIRECT_PANEL(LACKING, DISTANCE) \
    START_SPRITE(DRAW_SPRITE, MODE_RGB) \
    FINISH_PANEL(address, panel->w - (LACKING), 0, DISTANCE)

/* Byte offset of the row of the panel's band in background_bands. Without the small steps, ROW_COPY or a separate
   variable for each use this compiles differently. */
typedef struct {
    u16 last_line;
    u16 divisor;
    u16 type;
} Band;
#define FIND_BAND(PART, ROW, ROW_COPY, OFFSET) \
    PART = panel->band - 1; \
    ROW = PART * 3; \
    PART = level_background * sizeof background_bands[0][0]; \
    ROW_COPY = ROW; \
    OFFSET = ROW_COPY * sizeof(u16) + PART; \
    PART = (current_world - 1) * sizeof background_bands[0];
#define BAND(OFFSET) ((Band *)((u8 *)background_bands + (OFFSET)))

/* For levels that do not scroll vertically. Also advances the gouraud tables. */
void background_panels_draw(void) {
    u32 address;
    s32 i;
    s32 j;
    s32 rest;
    s32 fill;
    s32 lacking;
    s32 lacking_drawn;
    s32 size;
    s32 scroll;
    BackgroundPiece *panel;
    s32 row_copy = 0;
    s32 row_copy_again = 0;
    s32 part, row, offset;
    s32 part_again, row_again, offset_again;

    address = VDP1_MEMORY_SIZE;
    if (current_world == WORLD_BAND_LAND && SHADING == SHADING_ALL_SETS) {
        gouraud_write_address = vdp1_memory_address + GOURAUD_FIRST_SET_ADDRESS;
        for (i = 0; i < SET_COUNT; i++) {
            memcpy((void *)gouraud_write_address, gouraud_sets[i], sizeof gouraud_sets[i]);
            gouraud_write_address -= sizeof gouraud_sets[i];
        }
        gouraud_address = GOURAUD_FIRST_SET_ADDRESS;
    }
    if (current_world == WORLD_BAND_LAND && SHADING == GOURAUD_ONE_SET)
        memcpy((void *)(vdp1_memory_address + GOURAUD_ONE_SET_ADDRESS), panel_gouraud_one_set,
               sizeof panel_gouraud_one_set);
    last_panel_sprite = 255;
    for (i = 0; i < background_piece_counts[current_world][level_background]; i++) {
        panel = &background_pieces[current_world - 1][level_background][i];
        FIND_BAND(part, row, row_copy, offset)
        if (BAND(part + offset)->type == PANEL_PALETTE)
            background_panel_draw_palette(&address, panel);
        else if (BAND(part + offset)->type == PANEL_GOURAUD && (u16)panel->sprite_number != 4) {
            background_panel_draw_shaded(&address, panel);
            gouraud_address -= sizeof gouraud_sets[0];
        } else {
            FIND_BAND(part_again, row_again, row_copy_again, offset_again)
            if (BAND(part_again + offset_again)->type == PANEL_ONE_GOURAUD) {
                background_panel_draw_one_shaded(&address, panel);
                continue;
            }
            gouraud_address -= sizeof gouraud_sets[0];
            /* For i = 0 this compares with the entry before the page's list. */
            if ((u16)panel->sprite_number
                != (u16)background_pieces[current_world - 1][level_background][i - 1].sprite_number) {
                rest = panel->w & 7;
                if (rest == 0)
                    rest = 8;
                size = (panel->w - (lacking = rest - 8)) * panel->h;
                fill = size * 2 & 31;
                if (fill)
                    fill = 32 - fill;
                size += size;
                address -= size + fill;
            }
            scroll = band_scroll_x[panel->band - 1];
            DIRECT_PANEL(lacking_drawn = rest - 8, 0)
            NEXT_COMMAND
            DIRECT_PANEL(lacking_drawn, background_widths[current_world - 1][level_background] * 16)
            NEXT_IF_ON_SCREEN(continue)
            DIRECT_PANEL(lacking_drawn, background_widths[current_world - 1][level_background] * 32)
            NEXT_IF_ON_SCREEN(continue)
        }
    }
    /* Back and forth through gouraud_grays (one step every five frames) */
    if (current_world == WORLD_BAND_LAND && SHADING == GOURAUD_ONE_SET && (u16)++gouraud_gray_frames == 5) {
        gouraud_gray_index += gouraud_gray_change;
        if ((u16)gouraud_gray_index > 5 || gouraud_gray_index < 0) {
            gouraud_gray_index -= gouraud_gray_change;
            gouraud_gray_change = -gouraud_gray_change;
        }
        for (i = 0; i < 4; i++)
            panel_gouraud_one_set[i] = GRAY(gouraud_grays[(u16)gouraud_gray_index]);
        gouraud_gray_frames = 0;
    }
    if (current_world == WORLD_BAND_LAND && SHADING == SHADING_ALL_SETS) {
        for (i = 0; i < SET_COUNT; i++) {
            gouraud_set_grays[i] += gouraud_set_steps[i];
            if (gouraud_set_grays[i] < DIMMEST || gouraud_set_grays[i] > BRIGHTEST) {
                gouraud_set_grays[i] -= gouraud_set_steps[i];
                gouraud_set_steps[i] = -gouraud_set_steps[i];
            }
            for (j = 0; j < 4; j++)
                gouraud_sets[i][j] = GRAY(gouraud_set_grays[i]);
        }
    }
}

/* The command of a sprite outside the screen is written, but the cursor stays and the next command overwrites it. */
void loose_sprites_draw_horizontal(void) {
    s32 i;
    u32 address;
    s32 bytes, fill;

    address = OF_PAGE(loose_sprite_addresses);
    for (i = 0; i < OF_PAGE(loose_sprite_counts); i++) {
        bytes = LOOSE_SPRITE[LOOSE_W] * LOOSE_SPRITE[LOOSE_H];
        fill = bytes % 32;
        if (fill != 0)
            fill = 32 - fill;
        address -= bytes + fill;
        START_SPRITE(DRAW_SPRITE, MODE_256_COLORS)
        SET_CHARACTER(address, LOOSE_SPRITE[LOOSE_W] / 8, LOOSE_SPRITE[LOOSE_H],
                      ((LOOSE_SPRITE[LOOSE_COLORS] + 1) << 8) + COLOR_PRIORITY_THIRD)
        if (camera_x * OF_PAGE(loose_sprite_camera_factors) > LOOSE_SPRITE[LOOSE_X] + LOOSE_SPRITE[LOOSE_W])
            LOOSE_SPRITE[LOOSE_X] += LOOSE_SPRITE[LOOSE_PERIOD];
        if (camera_x * OF_PAGE(loose_sprite_camera_factors) + SCREEN_WIDTH < LOOSE_SPRITE[LOOSE_X])
            LOOSE_SPRITE[LOOSE_X] -= LOOSE_SPRITE[LOOSE_PERIOD];
        COMMAND->x = LOOSE_SPRITE[LOOSE_X] - camera_x * OF_PAGE(loose_sprite_camera_factors);
        if (camera_x < 0)
            COMMAND->x += LOOSE_SPRITE[LOOSE_PERIOD];
        if (camera_x >= level_map.w * 16 - SCREEN_WIDTH)
            COMMAND->x -= LOOSE_SPRITE[LOOSE_PERIOD];
        COMMAND->y = LOOSE_SPRITE[LOOSE_Y] - OF_PAGE(loose_sprite_camera_factors) * camera_y;
        if (COMMAND->x + LOOSE_SPRITE[LOOSE_W] >= 0 && COMMAND->x <= SCREEN_WIDTH
            && COMMAND->y + LOOSE_SPRITE[LOOSE_H] >= 0 && COMMAND->y <= SCREEN_HEIGHT)
            NEXT_COMMAND
    }
}
