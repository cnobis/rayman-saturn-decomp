#include "common.h"
#include "camera.h"
#include "console.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"
#include "transitions.h"
#include "world_map.h"

extern char map_picture_directory[8];
extern const char map_picture_file[12];
extern char map_parent_directory[4];

/* The address tests are always true, and all four are in the original. */
void map_screen_draw_text_lines(void) {
    if (&text_lines[MAP_LINE_OLD_PLACE])
        UNDECLARED(text_line_draw)(&text_lines[MAP_LINE_OLD_PLACE]);
    if (text_lines)
        UNDECLARED(text_line_draw)(text_lines);
    if (&text_lines[MAP_LINE_OLD_WORLD])
        UNDECLARED(text_line_draw)(&text_lines[MAP_LINE_OLD_WORLD]);
    if (&text_lines[MAP_LINE_WORLD])
        UNDECLARED(text_line_draw)(&text_lines[MAP_LINE_WORLD]);
}

INCLUDE_ASM(main, map_picture_directory);

/* B opens the options, which overwrite the map's picture. No value is returned once a reset is requested. */
s16 map_screen_frame(void) {
    s16 done;

    if (reset_requested == 0) {
        D_0608FB2C = 0;
        UNDECLARED(fade_update)();
        UNDECLARED(map_scroll_background)(camera_x, camera_y, MAP_LEFT, MAP_TOP);
        map_draw_all_paths();
        UNDECLARED(object_draw)(&player);
        map_update();
        map_draw_places();
        UNDECLARED(map_frame_draw)();
        map_screen_draw_text_lines();
        pad_read();
        screen_finished = UNDECLARED(pad_b_live)() != 0;
        if (screen_finished) {
            screen_finished = 0;
            sound_play(SOUND_MENU_LEAVES);
            map_leave();
            UNDECLARED(options_screen_run)();
            file_enter_directory(map_picture_directory);
            file_load(map_picture_file, (u8 *)VDP2_MEMORY, PICTURE_BYTES_MAX);
            file_enter_directory(map_parent_directory);
            music_play_menu();
            map_enter();
            UNDECLARED(vdp2_nbg1_show_picture)(MAP_WIDTH, MAP_HEIGHT);
        }
        done = world_exit_requested != 0;
        while (vblank_active == 1)
            ;
        return done;
    }
}

/* Everything between two levels: a transition if one is requested, the text screen after level 11 of Picture City and
   of the caves, and the map. game_run does not call this for demos, so the tests of demo_playing do nothing. */
void map_screen_run(void) {
    u8 picked;

    if (in_subdirectory != 0) {
        file_enter_directory(map_parent_directory);
        in_subdirectory = 0;
    }
    file_system_start();
    if ((u16)transition_requested == 1) {
        if (current_world == WORLD_BAND_LAND && current_level == 13)
            UNDECLARED(transition_show)(11); /* the others are random */
        else if (level_transitions_left == 1) {
            level_transitions_left = level_transition_count;
            UNDECLARED(transition_show)(level_transition_numbers[0]);
        } else {
            level_transition_drawn = libc_rand() % level_transitions_left;
            UNDECLARED(transition_show)(level_transition_numbers[level_transition_drawn]);
            level_transitions_left--;
            picked = level_transition_numbers[level_transition_drawn];
            level_transition_numbers[level_transition_drawn] = level_transition_numbers[level_transitions_left];
            level_transition_numbers[level_transitions_left] = picked;
            transition_requested = 0;
        }
    }
    vdp2_set_sprite_color_calc(0, 0);
    vdp2_set_color_calc_ratio(LAYER_SPRITES, UNMIXED);
    vdp2_set_color_calc_ratio(LAYER_NBG1, UNMIXED);
    color_bank_write(LAYER_SPRITES, 0, 256, world1_sprite_colors);
    if (current_world >= WORLD_PICTURE_CITY && current_world <= WORLD_CAVES && current_level == 11) {
        UNDECLARED(level_load_own_picture)();
        text_pairs_run();
        file_system_start();
    }
    file_enter_directory(map_picture_directory);
    file_load(map_picture_file, (u8 *)VDP2_MEMORY, PICTURE_BYTES_MAX);
    file_enter_directory(map_parent_directory);
    UNDECLARED(vdp2_nbg1_show_picture)(MAP_WIDTH, MAP_HEIGHT);
    music_play_menu();
    if (demo_playing == 0) {
        UNDECLARED(vdp2_hide_nbg0)();
        UNDECLARED(fade_in_begin)();
    }
    player_init_level(level_change_requested);
    map_enter();
    if (demo_playing == 0)
        UNDECLARED(run_screen)(map_screen_frame);
    if (reset_requested == 0) {
        while (ANY_BUTTON_HELD()) {
            if (demo_playing != 0)
                break;
            UNDECLARED(pad_read_and_wait)();
        }
        map_choose_level();
        if (demo_playing == 0)
            sound_play(SOUND_MENU_CHOOSES);
        if (demo_playing == 0)
            UNDECLARED(fade_out_and_wait)();
        UNDECLARED(vdp2_show_nbg0)();
        UNDECLARED(vdp2_show_nbg1)();
    }
    map_leave();
    music_play_nothing();
}
