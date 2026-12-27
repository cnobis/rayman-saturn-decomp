/* The loop of a level calls level_frame_begin, which updates the objects, and then player_update, which updates the
   player and moves everything. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "pad.h"
#include "player.h"
#include "progress.h"
#include "slave_cpu.h"
#include "sound.h"

extern u8 platform_own_layer;     /* layer to restore (see the end of player_update) */
extern u8 small_form_frames_left; /* until the drumstick's small form starts to grow */

void player_update_push(void) {
    if (current_world == WORLD_BLUE_MOUNTAINS) {
        push_x = 0;
    } else {
        push_x = wanted_push_x;
    }
}

void level_frame_begin(void) {
    if (demo_playing && (pad_held & PAD_START)) {
        demo_playing = 2;
        world_exit_requested = 1;
        game_requested = 1;
    }
    level_run_fades();
    frame_dividers_advance();
    level_run_time_limit();
    player_prev_state = player.state;
    player_prev_step = player.step;
    player_prev_x = player.x;
    player_prev_y = player.y;
    play_frame_count++;
    camera_prev_x = camera_x;
    camera_prev_y = camera_y;
    if (player.link != -1)
        level_objects.list[player.link].layer = platform_own_layer;
    if (player_abilities[1] & HAS_FIREFLY)
        UNDECLARED(firefly_update)();
    player_update_push();
    objects_update();
}

/* A player who is not alive is skipped, and death_countdown runs down to the end of the level. */
void player_update(void) {
    player_add_pending_tings();
    timed_level_update_win();
    checkpoint_update_objects();
    objects_animate();
    if (player.flags & OBJ_ALIVE) {
        if (death_countdown != DEATH_COUNTDOWN_IDLE)
            player.link = -1;
        switch (player_mode) {
        case MODE_NORMAL:
            player_update_normal();
            break;
        case MODE_FLYING:
            if (player.state != PLAYER_FLYING)
                object_set_state_and_step(&player, PLAYER_FLYING, FLY_SLOW);
            player_update_flying();
            break;
        case MODE_DYING:
        case MODE_DYING_IN_FLIGHT:
            player_update_dying();
            break;
        default:
            player_update_free_move();
            break;
        }
        /* The scroll signs of the level take over the camera. */
        if (scroll_marker_count > 0 && player_mode > MODE_FREE) {
            camera_update_forced_scroll();
        } else {
            forced_scroll_x = -1;
            forced_scroll_y = -1;
        }
        objects_move();
        object_update_screen_pos(&player);
        if (forced_scroll_y != -1 && scroll_dy == SCROLL_DY_LOOK_UP)
            scroll_dy = 0;
        if (player_override == 0 && player_mode > MODE_FREE)
            camera_follow_player();
        if (player_mode == MODE_FLYING) {
            /* The screen carries him along. forced_scroll_x holds his own speed meanwhile. */
            if (forced_scroll_x != -1) {
                forced_scroll_x = player.speed_x;
                player.speed_x = scroll_dx;
                if (player.speed_x > 0)
                    player_move_right();
                else if (player.speed_x < 0)
                    player_move_left();
                player.speed_x = forced_scroll_x;
            }
            if (player.step != FLY_LEVEL_DONE) {
                switch (player.step) {
                case FLY_SLOW:
                    if (ABS(player.speed_x) > 1 || ABS(scroll_dx) > 1)
                        object_set_step(&player, FLY_START);
                    break;
                case FLY_CRUISE:
                    if (ABS(player.speed_x) <= 1 && ABS(scroll_dx) <= 1)
                        object_set_step(&player, FLY_BRAKE);
                    else if (ABS(scroll_dx) > 4 && camera_x < camera_x_max - 100) {
                        object_set_step(&player, FLY_SPEED_UP);
                        music_play_flight_fast();
                    }
                    break;
                case FLY_FAST:
                    if (ABS(scroll_dx) <= 4) {
                        object_set_step(&player, FLY_SLOW_DOWN);
                        music_play_flight_slowed();
                    }
                    break;
                }
                if (camera_x == camera_x_max)
                    arena_x_min = camera_x;
            }
            level_objects.list[fist_id].x += scroll_dx;
            level_objects.list[fist_id].y += scroll_dy;
        }
        camera_apply_scroll(&scroll_dx, &scroll_dy);
        objects_build_active_list();
        objects_update_screen_pos();
        /* A platform comes forward to layer 3 while he stands on it. level_frame_begin restores its layer. */
        if (player.link != -1) {
            platform_own_layer = level_objects.list[player.link].layer;
            if (platform_own_layer > 3)
                level_objects.list[player.link].layer = 3;
        }
    } else {
        objects_move();
        forced_scroll_y = -1;
        objects_build_active_list();
        death_countdown--;
    }
    player_counters_split_digits();
    UNDECLARED(slave_queue_dots_move)();
    if (player_abilities[1] & IS_SMALL) {
        /* The drumstick's form grows back after 200 frames, and a hit starts it over at half size. The other small form
           stays. */
        scale_length_switch(0);
        if (!(player_abilities[2] & IS_CHANGED_BY_DRUMSTICK)
            || (player.timer != -1 && (player.scale == SCALE_HALF || player.scale == 0))) {
            player.scale = SCALE_HALF;
            small_form_frames_left = 200;
        } else if ((player_abilities[2] & IS_CHANGED_BY_DRUMSTICK) && player.state != PLAYER_HANGING) {
            if (small_form_frames_left == 0)
                player.scale = MAX(player.scale - 5, 0);
            else
                small_form_frames_left--;
        }
        /* The feet stay in place. */
        if (player.flags & OBJ_FLIP)
            scale_set_origin(player.screen_x + (player.offset_x - 8), player.screen_y + player.offset_y);
        else
            scale_set_origin(player.screen_x + player.offset_x, player.screen_y + player.offset_y);
    }
    player_limit_frame_move();
}
