/* Palettes and tile copying for the transition image.

   A tile of 16 by 16 pixels is stored as four quarters of 8 by 8 (the upper two first). The position n counts tiles in
   reading order. A row has 21 tiles (one more than the screen is wide). Backgrounds that are shifted afterwards need
   rows of 24. Pixels with the value 0 leave the image untouched. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "transitions.h"

#define DARKEST -255

#define QUARTER_SIZE 8
#define CELLS_IN_ROW 21
#define CELLS_IN_WIDE_ROW 24

extern u16 transition_fixed_colors[256]; /* palette 3 of worlds 1 to 5 */

void transition_darken(void) {
    color_offset_red += transition_fade_step;
    color_offset_green += transition_fade_step;
    color_offset_blue += transition_fade_step;
    if (color_offset_red < DARKEST)
        color_offset_red = DARKEST;
    if (color_offset_green < DARKEST)
        color_offset_green = DARKEST;
    if (color_offset_blue < DARKEST)
        color_offset_blue = DARKEST;
    vdp2_set_color_offset(0, LAYER_SPRITES, color_offset_red, color_offset_green,
                                                 color_offset_blue);
}

/* Has to match what sprite_palettes_load does for the level. A pixel only has two bits for the palette number, so
   palettes 4 and 7 are never used. */
void transition_choose_colors(void) {
    transition_colors_1 = world1_sprite_colors_2;
    transition_colors_2 = world1_sprite_colors_3;
    transition_colors_3 = transition_fixed_colors;
    transition_colors_4 = world1_level16_sprite_colors;
    transition_colors_7 = transition_fixed_colors;
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        transition_colors_0 = world1_sprite_colors;
        if (current_level == 16)
            transition_colors_0 = world1_level16_sprite_colors;
        if (current_level == 9 || current_level == 6)
            transition_colors_1 = world1_level6_9_colors_2;
        else
            transition_colors_1 = world1_sprite_colors_2;
        transition_colors_2 = world1_sprite_colors_3;
        break;
    case WORLD_BAND_LAND:
        transition_colors_0 = world2_sprite_colors;
        transition_colors_1 = world2_sprite_colors_2;
        break;
    case WORLD_BLUE_MOUNTAINS:
        transition_colors_0 = world3_sprite_colors;
        break;
    case WORLD_PICTURE_CITY:
        transition_colors_0 = world4_sprite_colors;
        transition_colors_1 = world4_sprite_colors_2;
        if (current_level == 4 || current_level == 11)
            transition_colors_0 = world4_level4_11_sprite_colors;
        break;
    case WORLD_CAVES:
        transition_colors_0 = world5_sprite_colors;
        transition_colors_1 = world5_sprite_colors_2;
        break;
    case WORLD_CANDY_CHATEAU:
        transition_colors_0 = world6_sprite_colors;
        transition_colors_1 = world6_sprite_colors_2;
        transition_colors_2 = world6_sprite_colors_3;
        transition_colors_3 = world6_sprite_colors_4;
        break;
    }
}

void transition_copy_cell(u16 *cell, u16 *image, u16 n) {
    u16 *base;
    u32 half, side, row, column;
    u32 offset;
    u16 pixel;
    s32 x, y;

    y = n / CELLS_IN_ROW;
    x = n % CELLS_IN_ROW;
    base = image + (y * (CELL_SIZE * IMAGE_WIDTH) + x * CELL_SIZE);
    for (half = 0, offset = 0; half <= 1; half++, offset += QUARTER_SIZE * IMAGE_WIDTH)
        for (side = 0; side <= 1; side++) {
            image = base + side * QUARTER_SIZE + offset;
            for (row = 0; row < QUARTER_SIZE; row++) {
                for (column = 0; column < QUARTER_SIZE; column++) {
                    pixel = *cell++;
                    if (pixel != 0)
                        *image = pixel;
                    image++;
                }
                image += IMAGE_WIDTH - QUARTER_SIZE;
            }
        }
}

void transition_copy_indexed_cell(u8 *cell, u16 *image, u16 n) {
    u8 *src;
    u16 *base;
    u32 half, side, row, column;
    u32 offset;
    u16 color;
    s32 x, y;

    y = n / CELLS_IN_ROW;
    x = n % CELLS_IN_ROW;
    base = image + (y * (CELL_SIZE * IMAGE_WIDTH) + x * CELL_SIZE);
    src = cell;
    for (half = 0, offset = 0; half <= 1; offset += QUARTER_SIZE * IMAGE_WIDTH, half++)
        for (side = 0; side <= 1; side++) {
            image = base + side * QUARTER_SIZE + offset;
            for (row = 0; row < QUARTER_SIZE; row++) {
                for (column = 0; column < QUARTER_SIZE; column++) {
                    color = transition_tile_colors[*src];
                    if (color != 0)
                        *image = color | DIRECT_COLOR;
                    src++;
                    image++;
                }
                image += IMAGE_WIDTH - QUARTER_SIZE;
            }
        }
}

void transition_blend_cell(u16 *cell, u16 *image, u16 n) {
    u16 *base;
    u32 half, side, row, column;
    s32 offset;
    u16 *quarter;
    u16 pixel;
    u16 *src;
    u32 x, y;

    y = n / CELLS_IN_ROW;
    src = cell;
    x = n % CELLS_IN_ROW;
    image += y * (CELL_SIZE * IMAGE_WIDTH) + x * CELL_SIZE;
    base = image;
    for (half = 0, offset = 0; half <= 1; offset += QUARTER_SIZE * IMAGE_WIDTH, half++) {
        side = 0;
        quarter = base;
        do {
            image = quarter + offset;
            for (row = 0; row < QUARTER_SIZE; row++) {
                for (column = 0; column < QUARTER_SIZE; column++) {
                    pixel = *src++;
                    if (pixel != 0) {
                        BLEND_PIXEL(*image, pixel)
                    }
                    image++;
                }
                image += IMAGE_WIDTH - QUARTER_SIZE;
            }
            quarter += QUARTER_SIZE;
            side++;
        } while (side <= 1);
    }
}

void transition_copy_cell_wide_row(u16 *cell, u16 *image, u16 n) {
    u16 *base;
    u32 half, side, row, column;
    u32 offset;
    u16 pixel;
    s32 x, y;

    y = n / CELLS_IN_WIDE_ROW;
    x = n % CELLS_IN_WIDE_ROW;
    base = image + (y * (CELL_SIZE * IMAGE_WIDTH) + x * CELL_SIZE);
    for (half = 0, offset = 0; half <= 1; half++, offset += QUARTER_SIZE * IMAGE_WIDTH)
        for (side = 0; side <= 1; side++) {
            image = base + side * QUARTER_SIZE + offset;
            for (row = 0; row < QUARTER_SIZE; row++) {
                for (column = 0; column < QUARTER_SIZE; column++) {
                    pixel = *cell++;
                    if (pixel != 0)
                        *image = pixel;
                    image++;
                }
                image += IMAGE_WIDTH - QUARTER_SIZE;
            }
        }
}
