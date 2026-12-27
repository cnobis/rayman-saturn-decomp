/* Setup of NBG0 and NBG1. Both show tiles of 16 by 16 pixels.

   The title, the pictures and the backgrounds have 15-bit pixels (512 bytes to a tile). Their maps are one page of 32
   by 32 halfwords or two such pages side by side. An entry gives the address of the tile in units of 128 bytes, which
   is four times its number.

   level_scroll_set_up_layer prepares NBG0 for a level instead, with 256 colors and two halfwords per map entry, and
   loads the palettes of the tiles. */
#include "common.h"
#include "graphics.h"
#include "lib/sega_vdp.h"

/* With ONE_PAGE, NBG1 uses NBG1_SECOND_PAGE. */
#define NBG0_MAP (VDP2_MEMORY + 0x7F000)
#define NBG1_MAP (VDP2_MEMORY + 0x3F000)
#define NBG1_SECOND_PAGE (VDP2_MEMORY + 0x3F800)

#define MAP_CELL(PAGE, ROW, COLUMN) ((u16 (*)[32])(PAGE))[ROW][COLUMN]

#define TILE_NAME(TILE) ((TILE) << 2)

/* plane_size */
enum {
    ONE_PAGE,
    TWO_PAGES
};

#define SET_UP_LAYER(LAYER, SIZE, MAP) \
    layer_setup_clear(&vdp2_layer_settings); \
    vdp2_layer_settings.shown = 1; \
    vdp2_layer_settings.big_tiles = 1; \
    vdp2_layer_settings.one_word_names = 1; \
    vdp2_layer_settings.character_only = 1; \
    vdp2_layer_settings.plane_size = SIZE; \
    vdp2_layer_settings.color_mode = 3; \
    vdp2_layer_settings.bitmap = 0; \
    vdp2_layer_settings.over_mode = 1; \
    vdp2_layer_settings.maps[0] = MAP; \
    vdp2_layer_settings.maps[1] = MAP; \
    vdp2_layer_settings.maps[2] = MAP; \
    vdp2_layer_settings.maps[3] = MAP; \
    layer_setup_apply(LAYER, &vdp2_layer_settings);

/* Positions are 16.16 fixed point. The conversion goes through a double here. */
void vdp2_nbg0_scroll_y(s16 scroll) {
    layer_select(LAYER_NBG0);
    layer_set_position(0, -scroll * 65536.0, 0);
    layer_finish();
}

/* The strip of the title. The rows below it show a single cleared tile, and the columns right of it keep their old
   entries. */
#define STRIP_COLUMNS 20
#define STRIP_ROWS 7
#define STRIP_FIRST_TILE 512
#define EMPTY_TILE 652
#define EMPTY_TILE_ADDRESS (VDP2_MEMORY + EMPTY_TILE * TILE_BYTES)

void vdp2_nbg0_map_title_strip(void) {
    s16 x, y;
    s16 cell;
    u16 *map_entry;

    for (y = 0; y < TILE_BYTES; y++)
        ((u8 *)EMPTY_TILE_ADDRESS)[y] = 0;
    cell = 0;
    for (y = 0; y < 32; y++)
        for (x = 0; x < STRIP_COLUMNS; x++) {
            map_entry = &MAP_CELL(NBG0_MAP, y, x);
            if (y >= STRIP_ROWS)
                *map_entry = TILE_NAME(EMPTY_TILE);
            else {
                *map_entry = TILE_NAME(cell + STRIP_FIRST_TILE);
                cell++;
            }
        }
    layer_select(LAYER_NBG0);
    SET_UP_LAYER(LAYER_NBG0, TWO_PAGES, NBG0_MAP)
    layer_set_position(0, 112 << 16, 0);
    layer_finish();
    frame_change_wait();
}

/* Not decompiled (see the top of the file). */
INCLUDE_ASM(main, level_scroll_set_up_layer);

/* The columns are written later when the level scrolls. */
void vdp2_nbg1_map_for_columns(void) {
    layer_select(LAYER_NBG1);
    SET_UP_LAYER(LAYER_NBG1, ONE_PAGE, NBG1_SECOND_PAGE)
    layer_finish();
}

void vdp2_nbg1_map_for_pictures(void) {
    layer_select(LAYER_NBG1);
    SET_UP_LAYER(LAYER_NBG1, ONE_PAGE, NBG1_SECOND_PAGE)
    layer_finish();
}

void vdp2_nbg1_map_for_bands(void) {
    layer_select(LAYER_NBG1);
    SET_UP_LAYER(LAYER_NBG1, TWO_PAGES, NBG1_MAP)
    layer_finish();
}

/* The picture is w pixels wide, stored as consecutive tiles, and repeats to the right. Each of the two pages starts
   with its left edge. h is never read. */
void vdp2_nbg1_show_picture(s32 w, s32 h) {
    LineTable line_table;
    s16 x;
    s16 y;
    s16 columns;
    u16 *map_entry;

    layer_select(LAYER_NBG1);
    layer_lines_clear(&line_table);
    line_table.use_step = 0;
    line_table.use_x = 0;
    line_table.use_y = 0;
    line_table.use_columns = 0;
    layer_lines_apply(&line_table);
    SET_UP_LAYER(LAYER_NBG1, TWO_PAGES, NBG1_MAP)
    layer_finish();
    columns = (s16)w >> 4;
    for (y = 0; y < 32; y++) {
        for (x = 0; x < 32; x++) {
            map_entry = &MAP_CELL(NBG1_MAP, y, x);
            *map_entry = TILE_NAME(x % columns + y * columns);
            map_entry = &MAP_CELL(NBG1_SECOND_PAGE, y, x);
            *map_entry = TILE_NAME((x + columns) % columns + y * columns);
        }
    }
    layer_select(LAYER_NBG1);
    layer_set_position(0, 0, 0);
    layer_finish();
}
