#include "common.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "transitions.h"

#define TILE_MEMORY ((u8 *)(VDP2_MEMORY + 0x40000))
#define BACKGROUND_MEMORY ((u8 *)VDP2_MEMORY)

/* .BIT has the tiles, .PAL the palettes, .PLT the palette number of each tile. */
extern const char world1_tiles_file_name[12];
extern const char world1_tile_colors_file_name[8];
extern const char world1_tile_palettes_file_name[12];
extern const char world2_tiles_file_name[12];
extern const char world2_tile_colors_file_name[8];
extern const char world2_tile_palettes_file_name[12];
extern const char world3_tiles_file_name[12];
extern const char world3_tile_colors_file_name[8];
extern const char world3_tile_palettes_file_name[12];
extern const char world4_tiles_file_name[12];
extern const char world4_tile_colors_file_name[8];
extern const char world4_tile_palettes_file_name[12];
extern const char world5_tiles_file_name[12];
extern const char world5_tile_colors_file_name[8];
extern const char world5_tile_palettes_file_name[12];
extern const char world6_tiles_file_name[12];
extern const char world6_tile_colors_file_name[8];
extern const char world6_tile_palettes_file_name[12];

/* Only world 1 has sprites and objects for the whole world. The common files are for all worlds. */
extern const char world1_img_file_name[8];
extern const char world1_dta_file_name[8];
extern s32 world_img_file_bytes;
extern s32 world_dta_file_bytes;
extern const char common_img_file_name[8];
extern const char common_dta_file_name[8];

/* parent_directory_name is three strings in a row. */
extern const char parent_directory_name[24];
#define PICTURE_DIRECTORY_NAME (parent_directory_name + 4)
#define WORLD1_VIGNETTE_FILE_NAME (parent_directory_name + 12)
extern const char world2_vignette_file_name[12];
extern const char world3_vignette_file_name[12];
extern const char world4_vignette_file_name[12];
extern const char world5_vignette_file_name[12];
extern const char world6_vignette_file_name[12];
extern const char vignette_directory_name[20]; /* the same text as PICTURE_DIRECTORY_NAME */
extern const char sega_picture_file_name[10];

/* The parts of the file names of a level. They are declared as integers because the original copies them in longs and
   halfwords, and memcpy goes by the type. */
extern const s32 world1_file_letters[1];
extern const s32 world2_file_letters[1];
extern const s32 world3_file_letters[1];
extern const s32 world4_file_letters[1];
extern const s32 world5_file_letters[1];
extern const s32 world6_file_letters[1];
extern const s16 level01_file_digits[2];
extern const s16 level02_file_digits[2];
extern const s16 level03_file_digits[2];
extern const s16 level04_file_digits[2];
extern const s16 level05_file_digits[2];
extern const s16 level06_file_digits[2];
extern const s16 level07_file_digits[2];
extern const s16 level08_file_digits[2];
extern const s16 level09_file_digits[2];
extern const s16 level10_file_digits[2];
extern const s16 level11_file_digits[2];
extern const s16 level12_file_digits[2];
extern const s16 level13_file_digits[2];
extern const s16 level14_file_digits[2];
extern const s16 level15_file_digits[2];
extern const s16 level16_file_digits[2];
extern const s16 level17_file_digits[2];
extern const s16 level18_file_digits[2];
extern const s16 level19_file_digits[2];
extern const s16 level20_file_digits[2];
extern const s16 level21_file_digits[2];
extern const char xmp_name_one_zero[4];
extern const char xmp_name_two_zeros[4];
extern const char dta_name_ending[8];
extern const char img_name_ending[8];
extern const char xmp_name_ending[8];
extern const char explosion_file_name[12];

/* The transitions that can follow the picture of a world */
extern u8 world_picture_transitions[7];
extern u8 vignette_transition_drawn;

/* [world][page]. A page consists of up to two files. The name of a missing one is empty or equal to no_file_name. */
extern const char background_first_file_names[][10][12];
extern const char background_second_file_names[][5][12];
extern u8 *background_second_targets[][8];
extern const char no_file_name[12];
extern const char empty_file_name[2];

extern u8 world5_level_toggle; /* has no effect */

INCLUDE_ASM(main, world1_tiles_file_name);

/* Expects the world's directory to be the current one. */
void world_load_tiles(s16 world) {
    switch (world) {
    case WORLD_DREAM_FOREST:
        file_load(world1_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world1_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world1_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    case WORLD_BAND_LAND:
        file_load(world2_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world2_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world2_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    case WORLD_BLUE_MOUNTAINS:
        file_load(world3_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world3_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world3_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    case WORLD_PICTURE_CITY:
        file_load(world4_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world4_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world4_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    case WORLD_CAVES:
        file_load(world5_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world5_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world5_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    case WORLD_CANDY_CHATEAU:
        file_load(world6_tiles_file_name, TILE_MEMORY, 260096);
        file_load(world6_tile_colors_file_name, tile_palette_colors, 4096);
        file_load(world6_tile_palettes_file_name, tile_palette_numbers, 2000);
        break;
    }
    world5_level_toggle = 0;
}

void world5_level_toggle_update(s16 world, s16 level) {
    switch (world) {
    case WORLD_DREAM_FOREST:
    case WORLD_BAND_LAND:
    case WORLD_BLUE_MOUNTAINS:
    case WORLD_PICTURE_CITY:
    case WORLD_CANDY_CHATEAU:
        break;
    case WORLD_CAVES:
        if ((level == 3 || level == 8) && world5_level_toggle != 1)
            world5_level_toggle = 1;
        else if (world5_level_toggle)
            world5_level_toggle = 0;
        break;
    }
}

INCLUDE_ASM(main, world1_img_file_name);

void world_load_common_files(s16 world) {
    switch (world) {
    case WORLD_DREAM_FOREST:
        world_img_file_bytes = 0x11980;
        world_dta_file_bytes = WORLD1_OBJECTS_BYTES;
        file_load(world1_img_file_name, (u8 *)(vdp1_memory_address + WORLD_SPRITES), world_img_file_bytes);
        file_load(world1_dta_file_name, WORLD1_OBJECTS_FILE, world_dta_file_bytes);
        break;
    case WORLD_BAND_LAND:
        break;
    case WORLD_BLUE_MOUNTAINS:
        break;
    case WORLD_PICTURE_CITY:
        break;
    case WORLD_CAVES:
        break;
    case WORLD_CANDY_CHATEAU:
        break;
    }
}

INCLUDE_ASM(main, parent_directory_name);

/* The picture shown while a world is loaded. The root is the current directory afterwards. */
void vignette_load(s16 world) {
    if (in_subdirectory)
        file_enter_directory(parent_directory_name);
    file_enter_directory(PICTURE_DIRECTORY_NAME);
    switch (world) {
    case WORLD_DREAM_FOREST:
        file_load(WORLD1_VIGNETTE_FILE_NAME, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 219;
        picture_height = 180;
        break;
    case WORLD_BAND_LAND:
        file_load(world2_vignette_file_name, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 231;
        picture_height = 214;
        break;
    case WORLD_BLUE_MOUNTAINS:
        file_load(world3_vignette_file_name, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 257;
        picture_height = 180;
        break;
    case WORLD_PICTURE_CITY:
        file_load(world4_vignette_file_name, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 200;
        picture_height = 180;
        break;
    case WORLD_CAVES:
        file_load(world5_vignette_file_name, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 146;
        picture_height = 180;
        break;
    case WORLD_CANDY_CHATEAU:
        file_load(world6_vignette_file_name, work_buffer, PICTURE_BYTES_MAX);
        picture_width = 203;
        picture_height = 180;
        break;
    }
    in_subdirectory = 0;
    file_enter_directory(parent_directory_name);
}

INCLUDE_ASM(main, world1_file_letters);

/* A file name consists of the letters of the world, the two digits of the level and an extension. The name of the map
   has one more zero in front of the digits, or two from level 10 on.

   Transitions are drawn at random from two lists, one for after the picture of a world and one for between levels. None
   is repeated until its list is used up. */
void level_load(s16 world, s16 level) {
    char digits[12];
    char name[12];
    char dta_name[12];
    char img_name[12];
    char xmp_name[12];
    char letters[12];
    u8 drawn;

    switch (world) {
    case WORLD_DREAM_FOREST: memcpy(name, world1_file_letters, 4); break;
    case WORLD_BAND_LAND: memcpy(name, world2_file_letters, 4); break;
    case WORLD_BLUE_MOUNTAINS: memcpy(name, world3_file_letters, 4); break;
    case WORLD_PICTURE_CITY: memcpy(name, world4_file_letters, 4); break;
    case WORLD_CAVES: memcpy(name, world5_file_letters, 4); break;
    case WORLD_CANDY_CHATEAU: memcpy(name, world6_file_letters, 4); break;
    }
    switch (level) {
    case 1: memcpy(digits, level01_file_digits, 3); break;
    case 2: memcpy(digits, level02_file_digits, 3); break;
    case 3: memcpy(digits, level03_file_digits, 3); break;
    case 4: memcpy(digits, level04_file_digits, 3); break;
    case 5: memcpy(digits, level05_file_digits, 3); break;
    case 6: memcpy(digits, level06_file_digits, 3); break;
    case 7: memcpy(digits, level07_file_digits, 3); break;
    case 8: memcpy(digits, level08_file_digits, 3); break;
    case 9: memcpy(digits, level09_file_digits, 3); break;
    case 10: memcpy(digits, level10_file_digits, 3); break;
    case 11: memcpy(digits, level11_file_digits, 3); break;
    case 12: memcpy(digits, level12_file_digits, 3); break;
    case 13: memcpy(digits, level13_file_digits, 3); break;
    case 14: memcpy(digits, level14_file_digits, 3); break;
    case 15: memcpy(digits, level15_file_digits, 3); break;
    case 16: memcpy(digits, level16_file_digits, 3); break;
    case 17: memcpy(digits, level17_file_digits, 3); break;
    case 18: memcpy(digits, level18_file_digits, 3); break;
    case 19: memcpy(digits, level19_file_digits, 3); break;
    case 20: memcpy(digits, level20_file_digits, 3); break;
    case 21: memcpy(digits, level21_file_digits, 3); break;
    }
    strcpy(letters, name);
    libc_strcat(name, digits);
    strcpy(dta_name, name);
    libc_strcat(dta_name, dta_name_ending);
    strcpy(img_name, name);
    libc_strcat(img_name, img_name_ending);

    strcpy(name, letters);
    if (level <= 9)
        libc_strcat(name, xmp_name_one_zero);
    else
        libc_strcat(name, xmp_name_two_zeros);
    libc_strcat(name, digits);
    strcpy(xmp_name, name);
    libc_strcat(xmp_name, xmp_name_ending);

    level_files_open(dta_name, img_name, xmp_name);

    if ((u16)transition_requested == 1) {
        if (transition_picture_type == TRANSITION_FROM_VIGNETTE) {
            if (vignette_transitions_left == 1) {
                /* Only one is left. Refill the list. */
                vignette_transitions_left = vignette_transitions_full_count;
                UNDECLARED(transition_show)(world_picture_transitions[0]);
            } else {
                vignette_transition_drawn = libc_rand() % vignette_transitions_left;
                UNDECLARED(transition_show)(world_picture_transitions[vignette_transition_drawn]);
                vignette_transitions_left--;
                drawn = world_picture_transitions[vignette_transition_drawn];
                world_picture_transitions[vignette_transition_drawn] =
                    world_picture_transitions[vignette_transitions_left];
                world_picture_transitions[vignette_transitions_left] = drawn;
            }
        } else {
            if (level_transitions_left == 1) {
                level_transitions_left = level_transition_count;
                UNDECLARED(transition_show)(level_transition_numbers[0]);
            } else {
                level_transition_drawn = libc_rand() % level_transitions_left;
                UNDECLARED(transition_show)(level_transition_numbers[level_transition_drawn]);
                level_transitions_left--;
                drawn = level_transition_numbers[level_transition_drawn];
                level_transition_numbers[level_transition_drawn] = level_transition_numbers[level_transitions_left];
                level_transition_numbers[level_transitions_left] = drawn;
            }
        }
        transition_requested = 0;
    }

    level_files_read(world);
    if (world == WORLD_CANDY_CHATEAU && level == 4)
        file_load(explosion_file_name, explosion_picture, sizeof(explosion_picture));
}

INCLUDE_ASM(main, no_file_name);

/* Page 5 has only one file, and background_page_loaded is not updated for it. level is ignored. */
void background_load_page(s16 world, s16 level, s16 page) {
    u8 unused[36]; /* part of the original's stack frame */

    if (background_page_loaded == page)
        return;
    if (world <= 0)
        return;
    if (page < 0)
        return;
    if (libc_strcmp(background_first_file_names[world][page], no_file_name)
        && libc_strcmp(background_first_file_names[world][page], empty_file_name))
        file_load(background_first_file_names[world][page], BACKGROUND_MEMORY, 230000);
    if (page == 5)
        return;
    if (libc_strcmp(background_second_file_names[world][page], no_file_name)
        && libc_strcmp(background_second_file_names[world][page], empty_file_name))
        file_load(background_second_file_names[world][page], background_second_targets[world][page], 128000);
    background_page_loaded = page;
}

INCLUDE_ASM(main, common_img_file_name);

void common_files_load(void) {
    file_load(common_img_file_name, (u8 *)(vdp1_memory_address + COMMON_SPRITES), 220480);
    file_load(common_dta_file_name, common_load_buffer, 307200);
    common_objects_unpack();
}

/* Never called. */
void file_load_from_root(const char *name, void *target) {
    if (in_subdirectory) {
        file_enter_directory(parent_directory_name);
        in_subdirectory = 0;
    }
    file_load(name, target, 4600);
}

INCLUDE_ASM(main, sega_picture_file_name);

void sega_picture_load(void) {
    file_system_start();
    file_enter_directory(vignette_directory_name);
    file_load(sega_picture_file_name, (u8 *)(VDP1_MEMORY + SEGA_PICTURE), 4000);
    file_enter_directory(parent_directory_name);
}
