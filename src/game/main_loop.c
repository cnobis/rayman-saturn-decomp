/* Four nested loops: one pass of the outermost per reset, then per visit to the title, per game or demo, and per
   world. The innermost shows the map and runs the chosen world in world_run. The exit flags in game.h can be set from
   anywhere. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "progress.h"
#include "saves.h"
#include "sound.h"
#include "text.h"
#include "transitions.h"
#include "world_map.h"

void game_run(void) {
    u8 first_time;
    u8 was_reset;    /* never cleared again, so the logos and the startup movie are shown only after power-on */
    u8 skip_intro;   /* the player backed out of the menus */
    s32 first_world; /* the constant alone compiles differently */

    was_reset = 0;
    fade_running = 0;
    fade_held = 0;
    level_transitions_left = 10;
    level_transition_count = 10;
    vignette_transitions_left = 7;
    vignette_transitions_full_count = 7;
    first_time = 1;
    skip_intro = 0;
    CALLED_AS(void (*)(), machine_init)();
    sound_volume = 127;
    music_volume = 127;
    transition_sound_volume = 112;
    text_language = 0;
    UNDECLARED(menu_slide_stop)();
    demo_number = 0;
    first_world = WORLD_DREAM_FOREST;
    common_files_load();
    UNDECLARED(sound_load_world_bank)(first_world);
    file_enter_directory("..");
    for (;;) {
        pad_held = 0;
        game_requested = 0;
        menu_background_loaded = 0;
        menu_music_started = 0;
        reset_requested = 0;
        if (!first_time && !was_reset) {
            CALLED_AS(void (*)(), machine_init)();
            sound_volume = 127;
            music_volume = 127;
            transition_sound_volume = 112;
        }
        if (!was_reset)
            cd_music_set_full_volume();
        while (!title_loop_exit && !reset_requested) {
            button_config_saved = 0;
            game_init_new();
            UNDECLARED(game_clear_demo_flags)();
            level_color_offset_red = 0;
            level_color_offset_green = 0;
            level_color_offset_blue = 0;
            front_end_active = 1;
            transition_requested = 0;
            demos_left_count = 2;
            if (!game_requested) {
                if (!was_reset) {
                    if (!first_time && !skip_intro)
                        UNDECLARED(sega_picture_show)();
                    if (!skip_intro) {
                        UNDECLARED(logo_show)();
                        UNDECLARED(movie_play_startup)();
                    }
                    was_reset = 0;
                    file_system_start();
                }
                UNDECLARED(title_screen_show)();
                screen_finished = 0;
                start_screen_show();
                if (!game_requested)
                    UNDECLARED(title_sound_fade_run)();
                if (game_requested) {
                    UNDECLARED(sprite_fade_out_and_wait)();
                    demos_left_count = 0;
                }
                first_time = 0;
            } else {
                UNDECLARED(title_screen_show)();
                demos_left_count = 0;
            }
            do {
                front_end_active = 1;
                skip_intro = 0;
                UNDECLARED(game_begin_hook)();
                game_prepare_for_map();
                if (game_requested) {
                    UNDECLARED(title_screen_show)();
                    color_bank_write(LAYER_SPRITES, 0, 256, world1_sprite_colors);
                    UNDECLARED(menu_music_start)();
                    UNDECLARED(save_check_all)();
                    UNDECLARED(menu_run_before_game)();
                    if (game_over) {
                        if (game_requested) {
                            demos_left_count = 0;
                            game_requested = 0;
                            menu_music_started = 0;
                            skip_intro = 1;
                        } else {
                            game_requested = 1;
                        }
                    }
                } else {
                    demo_setup();
                }
                if (!game_over && !demo_playing)
                    movie_play_game_start();
                /* A demo already has its level and skips the map. */
                while (!game_over && player_counters.lives >= 0 && world_exit_requested && !reset_requested) {
                    background_page_loaded = -1;
                    player_leave_pan_mode();
                    if (!demo_playing)
                        front_end_active = 0;
                    game_paused = 0;
                    UNDECLARED(menu_slide_stop)();
                    shards_start_pending = 1;
                    menu_background_loaded = 0;
                    menu_music_started = 0;
                    if (!demo_playing && !reset_requested) {
                        map_last_camera_x = -1;
                        background_page_loaded = -1;
                        draw_list_second_far = 1;
                        map_screen_run();
                        transition_requested = 0;
                        draw_list_second_far = 0;
                    } else {
                        vdp2_set_sprite_color_calc(0, 0);
                        vdp2_set_color_calc_ratio(LAYER_SPRITES, UNMIXED);
                        vdp2_set_color_calc_ratio(LAYER_NBG1, UNMIXED);
                        player_init_level((u8)level_change_requested);
                        map_choose_level();
                        frame_dividers_advance();
                        if (demos_left_count == 2)
                            UNDECLARED(fade_out_and_wait)();
                    }
                    if (!reset_requested)
                        world_run();
                    if (game_over) {
                        UNDECLARED(draw_list_begin)();
                        draw_list_end();
                        frame_change_wait();
                    }
                    if (demo_playing)
                        game_over = 1;
                }
                UNDECLARED(game_end_hook)();
                if (demo_playing) {
                    demo_end();
                    vdp2_set_color_calc_ratio(LAYER_SPRITES, UNMIXED);
                    vdp2_set_color_calc_ratio(LAYER_NBG0, UNMIXED);
                    demos_left_count--;
                    if (game_requested)
                        demos_left_count = 0;
                    if (!demos_left_count) {
                        UNDECLARED(draw_list_begin)();
                        draw_list_end();
                    }
                }
            } while (demos_left_count);
        }
        /* After a reset, undo what the map or the level has left behind. */
        UNDECLARED(fade_out_and_wait)();
        was_reset = 1;
        UNDECLARED(draw_list_begin)();
        draw_list_end();
        UNDECLARED(vdp2_hide_nbg0)();
        UNDECLARED(vdp2_hide_nbg1)();
        frame_change_wait();
        /* half size with the sprites of the map */
        if (player.scale == SCALE_HALF)
            player_restore_sprites();
        /* He may have been riding the Moskito. */
        if (current_world == WORLD_DREAM_FOREST && current_level == 7)
            player = player_other_form;
        /* Joe's light */
        if (current_world == WORLD_CAVES && current_level == 4)
            UNDECLARED(vdp2_nbg3_picture_remove)();
        background_page_loaded = -1;
        player_follower_first = 0;
        player_follower_second = 0;
    }
}
