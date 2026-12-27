/* Pictures on the scroll layers: the light of the firefly on NBG3, and large stills such as those of the ending in
   the middle of NBG0 or NBG1. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "loading.h"

/* 16.16 fixed point */
#define PIXELS(N) ((N) << 16)

#define NBG3_TILES (VDP2_MEMORY + 0)
#define NBG3_PAGE (VDP2_MEMORY + 0x2000)
/* The picture takes 8 by 8 cells in the middle of the page, surrounded by an empty tile. */
#define NBG3_FIRST_CELL 13
#define NBG3_EMPTY_NAME 32

typedef struct {
    s16 words[8];
} CyclePatterns;

extern CyclePatterns nbg3_picture_cycle_patterns;
extern u8 nbg3_picture_characters[4352];
extern s16 nbg3_picture_names[64];
extern u16 nbg3_picture_colors[239];

/* by layer_picture_number */
extern u16 layer_picture_first_tiles[6];

/* The VDP1 erases the frame buffer before it draws. Shrinking the erased area to a corner preserves the last
   frame. */
void vdp1_shrink_erase_area(void) {
    vdp1_set_clear(0, 0, 0, 1, 1);
}

void vdp1_restore_erase_area(void) {
    vdp1_set_clear(0, 0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
}

INCLUDE_ASM(main, nbg3_picture_cycle_patterns);

/* Shows the light and blends it with the level behind it. NBG3 needs the VRAM cycles of NBG1, so the background is
   switched off. The color offset starts at black. */
void vdp2_nbg3_picture_setup(void) {
    CyclePatterns patterns;
    u8 *tiles;
    u32 row;
    u32 column;
    u8 next;
    u16 *name;

    patterns = nbg3_picture_cycle_patterns;
    vdp2_set_cycle_patterns(patterns.words);
    color_bank_allocate(LAYER_NBG3, 256, 1);
    color_bank_write(LAYER_NBG3, 0, 256, nbg3_picture_colors);
    tiles = (u8 *)NBG3_TILES;
    for (row = 0; row < sizeof nbg3_picture_characters; row++)
        *tiles++ = nbg3_picture_characters[row];
    /* Both are unsigned, so one comparison finds the cells on either side of the picture. */
    next = 0;
    for (row = 0; row < 32; row++) {
        for (column = 0; column < 32; column++) {
            name = &((u16 (*)[32])NBG3_PAGE)[row][column];
            if (row - NBG3_FIRST_CELL > 7)
                *name = NBG3_EMPTY_NAME;
            else if (column - NBG3_FIRST_CELL > 7)
                *name = NBG3_EMPTY_NAME;
            else
                *name = nbg3_picture_names[next++];
        }
    }
    layer_select(LAYER_NBG3);
    layer_setup_clear(&nbg3_settings);
    nbg3_settings.shown = 1;
    nbg3_settings.big_tiles = 1;
    nbg3_settings.one_word_names = 1;
    nbg3_settings.character_only = 0;
    nbg3_settings.plane_size = 0;
    nbg3_settings.color_mode = 1;
    nbg3_settings.bitmap = 0;
    nbg3_settings.maps[0] = NBG3_PAGE;
    nbg3_settings.maps[1] = NBG3_PAGE;
    nbg3_settings.maps[2] = NBG3_PAGE;
    nbg3_settings.maps[3] = NBG3_PAGE;
    layer_setup_apply(LAYER_NBG3, &nbg3_settings);
    layer_set_position(0, 0, 0);
    layer_move(PIXELS(96), PIXELS(144), 0);
    layer_finish();
    vdp2_hide_nbg1();
    vdp2_set_color_calc_ratio(LAYER_NBG3, 7);
    vdp2_set_color_offset(1, LAYER_NBG3, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
}

/* The light overwrote the tiles of the background, which have to be loaded again. background_load_page skips a page
   that is marked as loaded. That is why it is reset before the call. The one after it makes the next level load its
   page in any case. */
void vdp2_nbg3_picture_remove(void) {
    vdp2_set_cycle_patterns(usual_cycle_patterns);
    layer_setup_clear(&nbg3_settings);
    nbg3_settings.shown = 0;
    layer_setup_apply(LAYER_NBG3, &nbg3_settings);
    vdp2_show_nbg1();
    background_page_loaded = -1;
    CALLED_AS(int (*)(), background_load_page)(current_world, current_level, level_background);
    background_page_loaded = -1;
}

/* No value is returned, although some callers expect one. */
s32 vdp1_wait_draw_end(void) {
    while (!(VDP1_EDSR & EDSR_DRAWING_ENDED))
        ;
}

/* The next two functions center a picture of w by h tiles in a map of 32 by 32 cells. The tiles are numbered in reading
   order from "tile". The scroll position then centers the picture on the screen. An odd number of tiles takes 8 pixels
   less. */

#define MAP_CELLS 32
#define NAME(TILE) ((TILE) << 2)
#define EMPTY_TILE 507

/* The tiles of NBG0 start at 512, those of NBG1 at 0. */
#define NBG0_MAP (VDP2_MEMORY + 0x7F800)
#define NBG0_TILES 512

void vdp2_nbg0_map_picture(u8 w, u8 h, u16 tile) {
    u8 x, y, k;
    u8 columns, rows;
    u8 top, bottom, left, right;
    u16 *cell;

    columns = rows = MAP_CELLS;
    cell = (u16 *)NBG0_MAP;
    top = (rows - h) / 2;
    bottom = rows - h - top;
    left = (columns - w) / 2;
    right = w + left;
    for (y = 0; y < top; y++)
        for (x = 0; x < columns; x++)
            *cell++ = NAME(NBG0_TILES + EMPTY_TILE);
    for (y = 0; y < h; y++) {
        for (x = 0, k = 0; x < columns; x++) {
            if (x < left || x >= right)
                *cell++ = NAME(NBG0_TILES + EMPTY_TILE);
            else {
                *cell++ = NAME(tile + NBG0_TILES + k + y * w);
                k++;
            }
        }
    }
    for (y = 0; y < bottom; y++)
        for (x = 0; x < columns; x++)
            *cell++ = NAME(NBG0_TILES + EMPTY_TILE);
    /* From here on: 1 if the picture is an odd number of tiles wide or high */
    columns = w & 1;
    rows = h & 1;
    layer_select(LAYER_NBG0);
    layer_set_position(0, 0, 0);
    if (rows && columns)
        layer_move(PIXELS(88), PIXELS(136), 0);
    else if (columns)
        layer_move(PIXELS(88), PIXELS(144), 0);
    else if (rows)
        layer_move(PIXELS(96), PIXELS(136), 0);
    else
        layer_move(PIXELS(96), PIXELS(144), 0);
    layer_finish();
}

#define NBG1_MAP (VDP2_MEMORY + 0x3F800)

void vdp2_nbg1_map_picture(u8 w, u8 h, u16 tile) {
    u8 x, y, k;
    u8 columns, rows;
    u8 top, bottom, left, right;
    u16 *cell;

    columns = rows = MAP_CELLS;
    cell = (u16 *)NBG1_MAP;
    top = (rows - h) / 2;
    bottom = rows - h - top;
    left = (columns - w) / 2;
    right = w + left;
    for (y = 0; y < top; y++)
        for (x = 0; x < columns; x++)
            *cell++ = NAME(EMPTY_TILE);
    for (y = 0; y < h; y++) {
        for (x = 0, k = 0; x < columns; x++) {
            if (x < left || x >= right)
                *cell++ = NAME(EMPTY_TILE);
            else {
                *cell++ = NAME(tile + k + y * w);
                k++;
            }
        }
    }
    for (y = 0; y < bottom; y++)
        for (x = 0; x < columns; x++)
            *cell++ = NAME(EMPTY_TILE);
    columns = w & 1;
    rows = h & 1;
    layer_select(LAYER_NBG1);
    layer_set_position(0, 0, 0);
    if (rows && columns)
        layer_move(PIXELS(88), PIXELS(136), 0);
    else if (columns)
        layer_move(PIXELS(88), PIXELS(144), 0);
    else if (rows)
        layer_move(PIXELS(96), PIXELS(136), 0);
    else
        layer_move(PIXELS(96), PIXELS(144), 0);
    layer_finish();
}

void vdp2_map_picture(u8 w, u8 h, const char *unused, s16 layer) {
    if (layer == 0)
        vdp2_nbg0_map_picture(w, h, layer_picture_first_tiles[layer_picture_number]);
    else
        vdp2_nbg1_map_picture(w, h, layer_picture_first_tiles[layer_picture_number]);
}
