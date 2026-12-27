/* world_run calls world_enter once and level_enter before every level. map_place and requested_level say where to go,
   while current_world and current_level describe what is loaded. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "saves.h"
#include "sound.h"
#include "transitions.h"
#include "world_map.h"

#define START_SCREEN_FILE LOW_RAM_AT(0x00280000)

extern u8 world_command_first_text[4];
extern u8 world_command_second_text[6];
#define COMMAND_DRIVER(COMMAND, A, B, C) \
    sound_driver_command(world_command_first_text, 0, 0, 0, world_command_second_text, COMMAND, A, B, C, 0)

extern const char start_screen_object_file_name[8];
extern const char start_screen_sprites_file_name[8];
extern u8 start_screen_loaded; /* never read */

void world_show_loading_picture(void);
void world_restore_layer_priorities(void);

INCLUDE_ASM(main, world_command_first_text);

/* A world is only loaded if it is not the current one. Its picture stays up in the meantime, and the sound driver plays
   sequence 0. new_world_loaded tells level_enter to end both when the first level is ready. */
void world_enter(void) {
    if (map_place != current_world) {
        current_level = 0;
        world_exit_requested = 1;
        level_change_requested = 1;
    } else {
        world_exit_requested = 0;
        level_change_requested = 1;
    }
    if (in_subdirectory) {
        file_enter_directory(picture_parent_directory);
        in_subdirectory = 0;
    }
    new_world_loaded = 0;
    if (game_over == 0) {
        if (world_exit_requested) {
            new_world_loaded = 1;
            world_show_loading_picture();
            UNDECLARED(sound_load_world_bank)(map_place);
            sound_driver_stop_sequences();
            if (music_volume > 15)
                COMMAND_DRIVER(DRIVER_SEQUENCE_VOLUME, 0, music_volume - 15, 0);
            else
                COMMAND_DRIVER(DRIVER_SEQUENCE_VOLUME, 0, 0, 0);
            COMMAND_DRIVER(DRIVER_SEQUENCE_START, 0, 0, 0);
        }
        if (in_subdirectory) {
            file_enter_directory(picture_parent_directory);
            in_subdirectory = 0;
        }
        switch (map_place) {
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
        in_subdirectory = 1;
        if (world_exit_requested) {
            world_load_common_files(map_place);
            world_load_tiles(map_place);
            level_request_start();
        }
    }
}

/* A level that is already loaded is not read again, except for three levels. level_change_requested tells the caller
   whether anything was loaded.

   After a new world, the loading sequence is muted and channels 1 to 31 go back to bank 0, instrument 0. */
void level_enter(void) {
    s32 i;

    if (requested_level != current_level
        || (map_place == WORLD_BAND_LAND && requested_level == 14)
        || (map_place == WORLD_BLUE_MOUNTAINS && requested_level == 1)
        || (map_place == WORLD_CAVES && requested_level == 9)) {
        current_world = map_place;
        current_level = requested_level;
        world_exit_requested = 0;
        level_change_requested = 1;
    } else {
        world_exit_requested = 0;
        level_change_requested = 0;
    }
    if (game_over)
        return;
    if (level_change_requested) {
        world5_level_toggle_update(current_world, current_level);
        level_load(current_world, current_level);
        if (new_world_loaded) {
            world_restore_layer_priorities();
            COMMAND_DRIVER(DRIVER_SEQUENCE_VOLUME, 0, 0, 10);
            for (i = 1; i <= 31; i++) {
                COMMAND_DRIVER(DRIVER_MIDI, MIDI_LATE_CONTROL, i, MIDI_CONTROL_BANK);
                COMMAND_DRIVER(DRIVER_MIDI, MIDI_LATE_PROGRAM, i, 0);
            }
            sound_driver_set_volume(127);
            new_world_loaded = 0;
        }
        level_load_own_picture();
    }
    level_background = level_background_pages[current_world][current_level - 1];
    background_load_page(current_world, current_level, level_background);
}

/* Also closes all places of the world map. */
void save_erase_slot(void) {
    s16 i;
    u8 *places;
    s16 size;
    u8 flags;

    UNDECLARED(save_delete)();
    for (i = 0; i < PLACE_COUNT; i++) {
        /* map_places[i] compiles differently. */
        places = (u8 *)map_places;
        size = sizeof(MapPlace);
        flags = ((MapPlace *)(places + i * size))->flags & ~PLACE_OPEN;
        ((MapPlace *)(places + i * size))->flags = flags & ~PLACE_OPENING;
    }
}

/* Never called. */
s32 unused_return_three(void) {
    return 3;
}

/* One frame of any screen that waits for Start */
void start_screen_update(void) {
    pad_read();
    UNDECLARED(menu_slide_step)();
    if (game_requested == 0)
        UNDECLARED(demo_text_draw)();
    if (pad_held & PAD_START) {
        screen_finished = 1;
        game_requested = 1;
    }
}

/* Four empty hooks. The first and the third are called by game_run, the other two by world_run. */
void game_begin_hook(void) {
}

void level_begin_hook(void) {
}

void game_end_hook(void) {
}

void world_end_hook(void) {
}

/* A transition starts from the visible screen, so there is no fade before one. */
void level_fade_out(void) {
    if (transition_requested == 0 && game_over == 0) {
        if (skip_level_fade_out)
            skip_level_fade_out = 0;
        else
            UNDECLARED(fade_out_and_wait)();
    }
}

void world_show_loading_picture(void) {
    vignette_load(map_place);
    UNDECLARED(fade_in_begin)();
    frame_change_wait();
    UNDECLARED(vignette_show_for_loading)();
    while (fade_frames_left != 0) {
        fade_update();
        frame_change_wait();
    }
}

void world_restore_layer_priorities(void) {
    UNDECLARED(vdp2_set_level_priorities)();
}

INCLUDE_ASM(main, start_screen_object_file_name);

void start_screen_load_files(void) {
    file_load(start_screen_object_file_name, START_SCREEN_FILE, 500000);
    file_load(start_screen_sprites_file_name, (u8 *)(vdp1_memory_address + WORLD_SPRITES), 500000);
    memcpy(&title_object, START_SCREEN_FILE, sizeof(Object));
    start_screen_loaded = 1;
}
