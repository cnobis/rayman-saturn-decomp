/* Full-screen pictures are in a directory next to those of the worlds. Code that runs inside a world has to change to
   it through the parent directory, and back in the same way. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "text.h"

#define PICTURE_MEMORY ((u8 *)VDP2_MEMORY)

/* Five pictures for the unused pages in text/screens.c. They are packed into work RAM low (the fourth comes before the
   third). */
#define PICTURE_BYTES(WIDTH, HEIGHT) ((WIDTH) * (HEIGHT) * 2)
#define FIRST_PICTURE_BYTES PICTURE_BYTES(254, 180)
#define SECOND_PICTURE_BYTES PICTURE_BYTES(208, 180)
#define THIRD_PICTURE_BYTES PICTURE_BYTES(200, 180)
#define FOURTH_PICTURE_BYTES 0x12A84 /* 200 by 180 pixels need less */
#define FIFTH_PICTURE_BYTES PICTURE_BYTES(146, 150)
#define FIRST_PICTURE LOW_RAM_AT(0x0024B000)
#define SECOND_PICTURE (FIRST_PICTURE + FIRST_PICTURE_BYTES)
#define FOURTH_PICTURE (SECOND_PICTURE + SECOND_PICTURE_BYTES)
#define THIRD_PICTURE (FOURTH_PICTURE + FOURTH_PICTURE_BYTES)
#define FIFTH_PICTURE (THIRD_PICTURE + THIRD_PICTURE_BYTES)

extern const char picture_file_first[12];
extern const char picture_file_second[12];
extern const char picture_file_third[12];
extern const char picture_file_fourth[12];
extern const char picture_file_fifth[12];
extern const char title_picture_file[12];
extern const char title_second_picture_file[12];
extern const char game_over_picture_name[13];
extern const char world1_level9_picture_name[12];
extern const char world3_level6_picture_name[12];
extern const char world4_level11_picture_name[12];
extern const char world5_level3_picture_name[12];
extern const char world5_level11_picture_name[12];
extern const char world6_level4_picture_name[12];

extern u8 level_picture_loaded; /* the picture is in work_buffer */

extern const char *ending_picture_names[6];
extern u8 ending_picture_sizes[6][4]; /* [1] is the width and [3] the height, in tiles of 16 by 16 pixels */

/* Never called. */
void picture_copy_to_work_buffer(void) {
    switch (screen_step_number) {
    case 1:
        memcpy(work_buffer, FIRST_PICTURE, FIRST_PICTURE_BYTES);
        picture_width = 254;
        picture_height = 180;
        break;
    case 2:
        memcpy(work_buffer, SECOND_PICTURE, SECOND_PICTURE_BYTES);
        picture_width = 208;
        picture_height = 180;
        break;
    case 3:
        memcpy(work_buffer, THIRD_PICTURE, THIRD_PICTURE_BYTES);
        picture_width = 200;
        picture_height = 180;
        break;
    case 4:
        memcpy(work_buffer, FOURTH_PICTURE, FOURTH_PICTURE_BYTES);
        picture_width = 200;
        picture_height = 180;
        break;
    case 5:
        memcpy(work_buffer, FIFTH_PICTURE, FIFTH_PICTURE_BYTES);
        picture_width = 146;
        picture_height = 150;
        break;
    }
}

INCLUDE_ASM(main, pictures_directory_name);

/* Never called. */
void pictures_load_to_low_ram(void) {
    file_enter_directory(pictures_directory_name);
    if (screen_step_number != 5) {
        file_load(picture_file_first, FIRST_PICTURE, FIRST_PICTURE_BYTES);
        file_load(picture_file_second, SECOND_PICTURE, SECOND_PICTURE_BYTES);
        file_load(picture_file_fourth, FOURTH_PICTURE, FOURTH_PICTURE_BYTES);
        file_load(picture_file_third, THIRD_PICTURE, THIRD_PICTURE_BYTES);
    }
    file_load(picture_file_fifth, FIFTH_PICTURE, FIFTH_PICTURE_BYTES);
    file_enter_directory(picture_parent_directory);
}

/* Never called. */
s32 any_button_screen_frame(void) {
    s32 pressed;

    pressed = 0;
    start_screen_update();
    if (pad_a(0) || pad_b(0) || pad_c(0) || pad_x(0) || pad_y(0) || pad_z(0)
        || screen_finished || text_page_over)
        pressed = 1;
    return pressed;
}

/* Never called. */
s32 any_button_screen_frame_copy(void) {
    s32 pressed;

    pressed = 0;
    start_screen_update();
    if (pad_a(0) || pad_b(0) || pad_c(0) || pad_x(0) || pad_y(0) || pad_z(0)
        || screen_finished || text_page_over)
        pressed = 1;
    return pressed;
}

INCLUDE_ASM(main, title_picture_file);

/* Does nothing while the pictures are still in VDP2 memory. Code that overwrites them clears menu_background_loaded. */
void title_pictures_load(void) {
    if (menu_background_loaded == 0) {
        file_system_start();
        file_enter_directory(pictures_directory_name);
        file_load(title_picture_file, PICTURE_MEMORY, PICTURE_BYTES_MAX);
        file_load(title_second_picture_file, PICTURE_MEMORY + 0x40000, 71680);
        file_enter_directory(picture_parent_directory);
        menu_background_loaded = 1;
    }
}

void game_over_set_up_layers(void);

INCLUDE_ASM(main, game_over_picture_name);

/* The picture of the continue screen */
s32 game_over_load_picture(void) {
    if (in_subdirectory)
        file_enter_directory(picture_parent_directory);
    file_enter_directory(pictures_directory_name);
    file_load(game_over_picture_name, PICTURE_MEMORY, PICTURE_BYTES_MAX);
    file_enter_directory(picture_parent_directory);
    game_over_set_up_layers();
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        file_enter_directory(world1_directory_name);
        break;
    case WORLD_BAND_LAND:
        file_enter_directory(world2_directory_name);
        break;
    case WORLD_BLUE_MOUNTAINS:
        file_enter_directory(world3_directory_name);
        break;
    case WORLD_PICTURE_CITY:
        file_enter_directory(world4_directory_name);
        break;
    case WORLD_CAVES:
        file_enter_directory(world5_directory_name);
        break;
    case WORLD_CANDY_CHATEAU:
        file_enter_directory(world6_directory_name);
        break;
    }
}

void game_over_set_up_layers(void) {
    UNDECLARED(vdp2_hide_nbg0)();
    UNDECLARED(vdp2_nbg1_show_picture)(320, 224);
}

/* Never called. */
void file_load_to_work_buffer(const char *name) {
    file_load(name, work_buffer, PICTURE_BYTES_MAX);
}

INCLUDE_ASM(main, world1_level9_picture_name);

#define ENTER_PICTURES() \
    file_enter_directory(picture_parent_directory); \
    file_enter_directory(pictures_directory_name);
#define RETURN_TO_WORLD(DIRECTORY) \
    file_enter_directory(picture_parent_directory); \
    file_enter_directory(DIRECTORY);

/* Six levels have a picture that text_pairs_run shows with lines of text. level_enter loads it with the level.

   work_buffer is reused, so there are two more callers: map_screen_run for level 11 of Picture City and of the caves,
   whose picture is shown after the level, and countdown_screen_finish when the player goes on after a game over. */
void level_load_own_picture(void) {
    const char *name;

    level_picture_loaded = 0;
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        if (current_level == 9) {
            ENTER_PICTURES()
            name = world1_level9_picture_name;
            picture_width = 178;
            picture_height = 150;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world1_directory_name)
            level_picture_loaded = 1;
        }
        break;
    case WORLD_BLUE_MOUNTAINS:
        if (current_level == 6) {
            ENTER_PICTURES()
            name = world3_level6_picture_name;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world3_directory_name)
            picture_width = 159;
            picture_height = 150;
            level_picture_loaded = 1;
        }
        break;
    case WORLD_PICTURE_CITY:
        if (current_level == 11) {
            ENTER_PICTURES()
            name = world4_level11_picture_name;
            picture_width = 255;
            picture_height = 224;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world4_directory_name)
            level_picture_loaded = 1;
        }
        break;
    case WORLD_CAVES:
        if (current_level == 3) {
            ENTER_PICTURES()
            name = world5_level3_picture_name;
            picture_width = 162;
            picture_height = 150;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world5_directory_name)
            level_picture_loaded = 1;
        }
        if (current_level == 11) {
            ENTER_PICTURES()
            name = world5_level11_picture_name;
            picture_width = 251;
            picture_height = 224;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world5_directory_name)
            level_picture_loaded = 1;
        }
        break;
    case WORLD_CANDY_CHATEAU:
        if (current_level == 4) {
            ENTER_PICTURES()
            name = world6_level4_picture_name;
            picture_width = 306;
            picture_height = 240;
            file_load(name, work_buffer, PICTURE_BYTES_MAX);
            RETURN_TO_WORLD(world6_directory_name)
            level_picture_loaded = 1;
        }
        break;
    }
}

/* vdp2_map_picture ignores the name. */
void ending_picture_lay_out(void) {
    s16 layer = ending_picture_layer;
    s16 height;
    const char *name = ending_picture_names[layer_picture_number];
    u8 *size = ending_picture_sizes[layer_picture_number];

    height = size[3];
    vdp2_map_picture(size[1], height, name, layer);
}
