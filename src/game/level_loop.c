/* The two CPUs share the frame of a level. While the master runs the game logic and builds the command list, the
   slave scrolls the layers and draws the drifting dots and the particles. The master keeps appending jobs to the
   slave's queue after the slave has started on it. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "console.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "lib/sega_cd.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "progress.h"
#include "slave_cpu.h"
#include "sound.h"
#include "text.h"
#include "transitions.h"

/* cd_drive_status.status */
#define CD_PLAYING 3
#define CD_SEEKING 4

#define NO_FADE_COUNT 2010    /* music_frames_left of a track that plays to its end */
#define TRACK_OF_THE_LEVEL 15 /* cd_track_play picks the track */

#define LEVEL_HAS_FLASHES()                                   \
    ((current_world == WORLD_BAND_LAND && current_level == 4) \
     || (current_world == WORLD_PICTURE_CITY && current_level == 9))

/* 16.16 fixed point (converted from floating point at run time) */
#define FIXED(PIXELS) ((PIXELS) * 65536.0)

extern s8 pause_text[8];
extern u8 start_still_held;
extern u8 game_ran_last_frame;

extern s16 dots_total_count;
extern u16 dots_depth_index; /* loop counter */

extern s8 player_ground_lean; /* follows the slope (-31 to 31) */
extern u8 death_track_started;

extern s16 camera_y_at_frame_start; /* value of camera_prev_y */
extern s16 flash_chance_frames;
extern u8 track_start_volume;
extern s16 D_060A5142;              /* never read */

void level_update(void) {
    UNDECLARED(demo_step)(&demo_state);
    if (player_override == 0) {
        level_frame_begin();
        player_update();
    } else {
        player_run_override();
    }
}

INCLUDE_ASM(main, pause_text);

static __inline__ void level_draw_status(void) {
    if (boss_in_range)
        UNDECLARED(hit_point_bar_draw_active)();
    if (level_has_texts)
        level_text_draw();
    else if (game_over != 1)
        status_display_draw(level_time_left);
    if (!game_paused)
        time_limit_draw(level_time_left);
    if (demo_playing) {
        UNDECLARED(demo_text_draw)();
        UNDECLARED(demo_draw_notice)();
    }
}

/* Every 64 frames a flash starts with a chance of about 1 in 4. PLAYER_SPECIAL cuts it short. */
static __inline__ void level_run_flashes(void) {
    if (!game_paused && !fade_running && LEVEL_HAS_FLASHES()) {
        if (!(flash_chance_frames & 63) && random_up_to(256) > 192 && flashes_allowed && player.state != PLAYER_SPECIAL
            && !flash_state) {
            UNDECLARED(sound_play)(SOUND_FLASH);
            flash_state = 1;
        }
        if (flash_state == 1 && player.state == PLAYER_SPECIAL)
            flash_state = 2;
        if (flash_state && flashes_allowed) {
            if (flash_state == 1)
                UNDECLARED(flash_update)();
            else
                UNDECLARED(flash_die_away)();
        }
        flash_chance_frames++;
    }
}

/* The volume falls by one every other frame and reaches 0 with the last frame of the track. */
static __inline__ void level_count_track_down(void) {
    if (music_frames_left != NO_FADE_COUNT && !game_paused) {
        if (music_frames_left) {
            music_frames_left--;
            if (music_frames_left <= track_start_volume * 2)
                CALLED_AS(void (*)(), cd_music_set_volume)(music_frames_left / 2);
        } else {
            next_track_requested = 1;
        }
    }
}

static __inline__ void level_place_tiles(void) {
    layer_select(LAYER_NBG0);
    layer_set_position(FIXED(nbg0_scroll_x), FIXED(nbg0_scroll_y), 0);
    layer_finish();
}

/* If the frame misses its vblank, the background is scrolled a second time, so that at least the background moves at an
   even speed. */
void level_frame(void) {
    s16 old_x;
    s16 old_y;
    u8 saved;

    vblank_passed = 0;
    pad_read();
    if ((pad_held & PAD_START) && !start_still_held && !fade_running && !demo_playing) {
        start_still_held = 1;
        game_paused = 1 - game_paused;
        button_sequence_index = -1;
        if (game_paused)
            UNDECLARED(sound_pause)();
        else
            UNDECLARED(sound_resume)();
    }
    if (!(pad_held & PAD_START) && start_still_held == 1)
        start_still_held = 0;

    /* The slave scrolls by the difference between camera_x, camera_y and their previous values. While level_update
       does not advance those, they are set equal for this frame and restored later. The first frame of a pause still
       has a real distance to scroll. */
    if (game_paused || player_override) {
        if (player_override) {
            old_x = camera_prev_x;
            camera_prev_x = camera_x;
            old_y = camera_prev_y;
            camera_prev_y = camera_y;
            saved = 1;
        } else if (game_ran_last_frame != 1) {
            old_x = camera_x;
            camera_prev_x = old_x;
            old_y = camera_y;
            camera_prev_y = old_y;
            saved = 1;
        } else {
            game_ran_last_frame = 0; /* saved is not initialized on this path */
        }
    } else {
        saved = 0;
        game_ran_last_frame = 1;
    }
    if (game_paused || start_still_held) {
        switch (button_sequence_update()) {
        case SEQUENCE_5_LIVES:
            if (player.hit_points != NO_HIT_POINTS_LEFT && !game_over)
                player_counters.lives = 5;
            break;
        case SEQUENCE_99_LIVES:
            if (player.hit_points != NO_HIT_POINTS_LEFT && !game_over)
                player_counters.lives = 99;
            break;
        case SEQUENCE_10_CONTINUES:
            continues_left = 10;
            break;
        case SEQUENCE_20_LIVES:
            if (player.hit_points != NO_HIT_POINTS_LEFT && !game_over)
                player_counters.lives = 20;
            break;
        case SEQUENCE_FULL_HEALTH:
            if (player.hit_points != NO_HIT_POINTS_LEFT && !game_over)
                player.hit_points = player_counters.max_hit_points;
            break;
        case SEQUENCE_UNUSED_5:
        case SEQUENCE_UNUSED_6:
        case SEQUENCE_UNUSED_8:
            break;
        }
    }

    UNDECLARED(slave_start_frame)();
    dots_total_count = 0;
    for (dots_depth_index = 0; dots_depth_index < 8; dots_depth_index++)
        dots_total_count += dots_shown_counts[dots_depth_index];
    if (dots_total_count != 0 && dots_drawing_on == 0)
        dots_drawing_on = 1;
    else if (dots_total_count == 0 && dots_drawing_on == 1)
        dots_drawing_on = 0;
    if (fade_frames_left <= 1 && fade_to_black == 1)
        dots_drawing_on = 0;
    if (dots_drawing_on == 1)
        UNDECLARED(slave_queue_dots_draw)();

    UNDECLARED(draw_list_begin)();
    camera_y_at_frame_start = camera_prev_y;
    if (!game_paused)
        level_update();

    /* Lean by up to 31 on steep slopes and 21 on gentle ones (two units per frame). Only the steps with STEP_LOW, in
       which the player lies or crawls, show it. */
    switch (player.tile) {
    case TILE_STEEP_1:
    case TILE_SLIPPERY_STEEP_1:
        if (player_ground_lean > -31)
            player_ground_lean--;
        if (player_ground_lean > -31)
            player_ground_lean--;
        break;
    case TILE_STEEP_2:
    case TILE_SLIPPERY_STEEP_2:
        if (player_ground_lean <= 30)
            player_ground_lean++;
        if (player_ground_lean <= 30)
            player_ground_lean++;
        break;
    case TILE_GENTLE_1:
    case TILE_GENTLE_2:
    case TILE_SLIPPERY_GENTLE_1:
    case TILE_SLIPPERY_GENTLE_2:
        if (player_ground_lean > -21)
            player_ground_lean--;
        if (player_ground_lean > -21)
            player_ground_lean--;
        break;
    case TILE_GENTLE_3:
    case TILE_GENTLE_4:
    case TILE_SLIPPERY_GENTLE_3:
    case TILE_SLIPPERY_GENTLE_4:
        if (player_ground_lean <= 20)
            player_ground_lean++;
        if (player_ground_lean <= 20)
            player_ground_lean++;
        break;
    default:
        if (player_ground_lean < 0)
            player_ground_lean++;
        if (player_ground_lean < 0)
            player_ground_lean++;
        if (player_ground_lean > 0)
            player_ground_lean--;
        if (player_ground_lean > 0)
            player_ground_lean--;
        break;
    }
    player_draw_angle = player_ground_lean;
    if (!(OBJECT_STEP(&player).flags & STEP_LOW))
        player_draw_angle = 0;
    while (vblank_active == 1) {
    }
    if (!game_paused)
        UNDECLARED(slave_queue_particles)();
    slave_wait_not_busy();

    /* Sprites behind the tiles */
    switch (level_background_types[current_world][current_level]) {
    case BACKGROUND_VERTICAL:
        if (current_world == WORLD_BLUE_MOUNTAINS)
            UNDECLARED(background_pieces_draw_world3)();
        else
            UNDECLARED(background_pieces_draw)();
        break;
    case BACKGROUND_WHOLE:
    case BACKGROUND_BANDS:
    case BACKGROUND_STILL:
        UNDECLARED(background_panels_draw)();
        break;
    case BACKGROUND_LAST_FIGHT:
        backdrop_colors_copy_to_vdp1();
        if ((progress_flags[0] & MR_DARK_DEFEATED) && !game_paused)
            shards_update();
        if (shards_start_pending)
            backdrop_draw();
        else
            shards_draw();
        break;
    case BACKGROUND_WITHOUT_SPRITES:
        break;
    }
    if (dots_drawing_on == 1)
        UNDECLARED(draw_list_add_dots_call)();
    dots_total_count = 0;
    for (dots_depth_index = 0; dots_depth_index < 8; dots_depth_index++)
        dots_total_count += dots_shown_counts[dots_depth_index];
    if (world_exit_requested != 1 && level_change_requested != 1) {
        swing_line_draw();
        if (player_abilities[1] & IS_SMALL) {
            /* Shrink toward the feet. */
            scale_length_switch(0);
            if (player.flags & OBJ_FLIP)
                scale_set_origin(player.screen_x + (player.offset_x - 8), player.screen_y + player.offset_y);
            else
                scale_set_origin(player.screen_x + player.offset_x, player.screen_y + player.offset_y);
        }
        objects_draw();
    }
    UNDECLARED(slave_queue_end)();
    while (SLAVE_IS_WORKING) {
    }
    slave_read_answer();
    if (saved) {
        camera_prev_x = old_x;
        camera_prev_y = old_y;
    }
    level_place_tiles();
    /* Sprites in front of the objects */
    switch (level_background_types[current_world][current_level]) {
    case BACKGROUND_WHOLE:
    case BACKGROUND_BANDS:
    case BACKGROUND_STILL:
    case BACKGROUND_LAST_FIGHT:
        UNDECLARED(loose_sprites_draw_horizontal)();
        break;
    case BACKGROUND_VERTICAL:
        UNDECLARED(loose_sprites_draw_vertical)();
        break;
    }
    level_draw_status();
    /* Holding B and C hides the text. */
    if (game_paused && (pad_held & (PAD_B | PAD_C)) != (PAD_B | PAD_C))
        CALLED_AS(s32 (*)(s8 *, s16, s16, u8, u8), text_draw_running_colors)(pause_text, 160, 112, 1, 32);
    level_run_flashes();
    level_count_track_down();
    /* There are two sets of tracks, and a finished track is followed by one from the other set. */
    if ((cd_drive_status.status != CD_PLAYING && cd_drive_status.status != CD_SEEKING && cd_drive_status.status
         && !game_paused && level_change_requested != 1 && level_ending != 1)
        || next_track_requested == 1) {
        track_set_number = 1 - track_set_number;
        track_start_volume = CALLED_AS(s8 (*)(), cd_track_play)(current_world, current_level, TRACK_OF_THE_LEVEL);
        CALLED_AS(void (*)(), cd_track_set_fade_countdown)(current_world, current_level);
        next_track_requested = 0;
    }
    /* The Moskito fight has its own track. */
    if (hit_point_bar_on && current_level == 6 && current_world == WORLD_DREAM_FOREST && !second_track_started) {
        second_track_started = 1;
        music_play_arena_closed();
    }

    if (!vblank_passed) {
        if (world_exit_requested != 1 && level_change_requested != 1)
            draw_list_end();
    } else {
        /* vblank missed */
        if (game_paused || player_override) {
            old_x = camera_prev_x;
            camera_prev_x = camera_x;
            old_y = camera_prev_y;
            camera_prev_y = camera_y;
        }
        UNDECLARED(slave_start_background_frame)();
        if (!game_paused)
            UNDECLARED(slave_queue_particles)();
        slave_wait_not_busy();
        UNDECLARED(slave_queue_end)();
        while (SLAVE_IS_WORKING) {
        }
        if (world_exit_requested != 1 && level_change_requested != 1)
            draw_list_end();
        if (game_paused || player_override) {
            camera_prev_x = old_x;
            camera_prev_y = old_y;
        }
    }
    frame_change_wait();

    UNDECLARED(sound_stop_inactive_objects)();
    if (death_countdown != DEATH_COUNTDOWN_IDLE && !death_track_started) {
        music_play_death();
        death_track_started = 1;
    }
    /* These two levels show the text from map_screen_run. */
    if (text_screen_requested && ((current_world != WORLD_PICTURE_CITY && current_world != WORLD_CAVES)
                                  || current_level != 11))
        text_pairs_run();
}

/* The outer loop runs once per level, the middle one once per life. */
void world_run(void) {
    UNDECLARED(world_enter)();
    while (!game_over && !world_exit_requested && level_change_requested && !reset_requested) {
        UNDECLARED(level_enter)();
        UNDECLARED(level_take_map)();
        CALLED_AS(void (*)(), level_begin)(level_change_requested);
        level_texts_init();
        player_set_vehicle_wanted();
        while (!game_over && !level_change_requested && !world_exit_requested && !reset_requested) {
            level_begin_hook();
            level_restart_after_death();
            player_mount_moskito(&vehicle_requested);
            vdp2_show_nbg0();
            slave_start_level();
            level_scroll_set_up_layer();
            track_set_number = 0;
            second_track_started = 0;
            CALLED_AS(void (*)(), cd_track_play_after_wait)(current_world, current_level, TRACK_OF_THE_LEVEL);
            death_track_started = 0;
            transition_forbidden = 0;
            if (LEVEL_HAS_FLASHES()) {
                level_color_offset_red = -150;
                level_color_offset_green = -50;
                level_color_offset_blue = -30;
                D_060A5142 = 44;
                flash_state = 0;
                flashes_allowed = 1;
                flash_chance_frames = 0;
            } else {
                level_color_offset_red = 0;
                level_color_offset_green = 0;
                level_color_offset_blue = 0;
            }
            player_draw_angle = 0;
            UNDECLARED(draw_list_begin)();
            draw_list_end();
            while (death_countdown && !level_change_requested && !world_exit_requested && demo_playing != 2
                   && !reset_requested)
                level_frame();
            /* The screen stays up for a while. If the last frame moved the camera vertically, two more scrolls are
               needed to finish the tiles. */
            if (camera_prev_y != camera_y_at_frame_start && !reset_requested) {
                UNDECLARED(slave_start_frame)();
                UNDECLARED(slave_queue_particles)();
                slave_wait_not_busy();
                UNDECLARED(slave_queue_end)();
                while (SLAVE_IS_WORKING) {
                }
                slave_read_answer();
                level_place_tiles();
                frame_change_wait();
                slave_start_frame();
                slave_queue_particles();
                slave_wait_not_busy();
                slave_queue_end();
                while (SLAVE_IS_WORKING) {
                }
                slave_read_answer();
            }
            dots_drawing_on = 0;
            player_draw_angle = 0;
            if (!reset_requested) {
                continue_screen_run();
                ending_run();
                if (game_over && !demo_playing) {
                    demos_left_count = 0;
                    game_requested = 0;
                }
            }
        }
        level_loop_end();
        if (level_ending == 1)
            UNDECLARED(transition_prepare_world_end)();
        else if (level_change_requested)
            UNDECLARED(transition_prepare_next_level)();
        cd_track_wait_protected();
        UNDECLARED(sound_stop_all)();
        UNDECLARED(level_fade_out)();
    }
    UNDECLARED(world_end_hook)();
}
