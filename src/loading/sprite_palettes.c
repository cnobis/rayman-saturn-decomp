#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "world_map.h"

#define NO_COLOR_CALC 32 /* ratios end at 31, and more turns the blending off */

#define LOAD_SPRITE_COLORS(TABLE, COLORS) color_bank_write(LAYER_SPRITES, (TABLE) * 256, 256, COLORS)

/* Sprites have up to four palettes of 256 colors. All of them are part of the program.

   In Band Land the priorities depend on the background: NBG1 covers the sprites on backgrounds 1 and 2. On background 0
   of Picture City the sprites are half transparent. */
void sprite_palettes_load(void) {
    u8 background;

    vdp2_set_sprite_color_calc(0, 0);
    vdp2_set_color_calc_ratio(LAYER_SPRITES, NO_COLOR_CALC);
    vdp2_set_color_calc_ratio(LAYER_NBG1, NO_COLOR_CALC);
    switch (map_place) {
    case WORLD_DREAM_FOREST:
        LOAD_SPRITE_COLORS(0, world1_sprite_colors);
        if (requested_level == 16)
            LOAD_SPRITE_COLORS(0, world1_level16_sprite_colors);
        if (requested_level == 9 || requested_level == 6)
            LOAD_SPRITE_COLORS(1, world1_level6_9_colors_2);
        else
            LOAD_SPRITE_COLORS(1, world1_sprite_colors_2);
        LOAD_SPRITE_COLORS(2, world1_sprite_colors_3);
        break;
    case WORLD_BAND_LAND:
        background = level_background_pages[map_place][requested_level - 1];
        if (background == 1 || background == 2) {
            vdp2_set_priority(LAYER_SPRITES, 2);
            vdp2_set_priority(LAYER_NBG1, 3);
        } else {
            vdp2_set_priority(LAYER_SPRITES, 3);
            vdp2_set_priority(LAYER_NBG1, 2);
        }
        LOAD_SPRITE_COLORS(0, world2_sprite_colors);
        LOAD_SPRITE_COLORS(1, world2_sprite_colors_2);
        break;
    case WORLD_BLUE_MOUNTAINS:
        LOAD_SPRITE_COLORS(0, world3_sprite_colors);
        break;
    case WORLD_PICTURE_CITY:
        LOAD_SPRITE_COLORS(0, world4_sprite_colors);
        LOAD_SPRITE_COLORS(1, world4_sprite_colors_2);
        if (level_background_pages[map_place][requested_level - 1] == 0) {
            vdp2_set_color_calc_ratio(LAYER_SPRITES, 15);
            vdp2_set_sprite_color_calc(0, 2);
        }
        if (requested_level == 4 || requested_level == 11)
            LOAD_SPRITE_COLORS(0, world4_level4_11_sprite_colors);
        break;
    case WORLD_CAVES:
        LOAD_SPRITE_COLORS(0, world5_sprite_colors);
        LOAD_SPRITE_COLORS(1, world5_sprite_colors_2);
        break;
    case WORLD_CANDY_CHATEAU:
        LOAD_SPRITE_COLORS(0, world6_sprite_colors);
        LOAD_SPRITE_COLORS(1, world6_sprite_colors_2);
        LOAD_SPRITE_COLORS(2, world6_sprite_colors_3);
        LOAD_SPRITE_COLORS(3, world6_sprite_colors_4);
        break;
    }
}
