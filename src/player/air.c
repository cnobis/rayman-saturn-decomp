#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "lib/libc.h"
#include "pad.h"
#include "player.h"
#include "progress.h"
#include "sound.h"
#include "sounds.h"

/* Blocks ahead at three heights stop the super helicopter, and one overhead ends its rise. Near a tile boundary it
   looks one tile farther ahead. */
void player_super_helicopter_check_tiles(void) {
    s16 x;
    s16 top;
    s16 ahead_x;
    s16 tile_step;
    u8 x_in_tile;

    x = player.x + player.offset_x;
    ahead_x = x;
    top = player.y + player.own_5E[0];
    x_in_tile = x % 16;
    if (player_fine_speed_x > 0 || (player_fine_speed_x == 0 && (player.flags & OBJ_FLIP))) {
        tile_step = 16;
        if (x_in_tile > 13)
            ahead_x = x + 16;
    } else {
        tile_step = -16;
        if (x_in_tile <= 3)
            ahead_x -= 16;
    }
    ahead_x += tile_step;
    if (player_fine_speed_x != 0) {
        if (tile_is_block(ahead_x, top + 16) || tile_is_block(ahead_x, top + 32)
            || tile_is_block(ahead_x, top + 48)) {
            player.speed_x = 0;
            player_fine_speed_x = 0;
        }
    }
    if (player.speed_y < 0 && tile_is_block(x, top + 16))
        player.speed_y = 0;
}

/* Runs every frame in MOVE_WAIT and MOVE_WALK_TO. */
void player_walk_to_target_x(void) {
    s16 dx = player.x - player_target_x;

    if (dx > 1) {
        player.flags &= ~OBJ_FLIP;
        object_set_step(&player, MOVE_WALK_TO);
    } else if (dx < -1) {
        player.flags |= OBJ_FLIP;
        object_set_step(&player, MOVE_WALK_TO);
    } else {
        player.speed_x = 0;
        object_set_step(&player, MOVE_WAIT);
        player_target_x = player.x;
    }
}

/* Step 7 is never entered. */
void player_air_hit_ceiling(u8 tile) {
    if (player_mode != MODE_DYING && tile_flags[tile].is_block) {
        if (player.step != 7 && player.step != AIR_DIE && player.speed_y <= 0) {
            if (player.step != AIR_HIT) {
                object_set_step(&player, AIR_TOP);
                jump_button_phase = 0;
            }
            player.own_3E = 0;
            player.speed_y = 0;
        }
    }
}

/* player_update_dying calls this in every state, not only in the air.

   Gravity is off for the first 12 frames as long as the jump button is held. own_3E measures the fall from the highest
   point for the burst of a hard landing. */
void player_update_air(void) {
    u8 limit_speed_y;
    s32 tile_above;
    u8 i;
    s16 gravity;
    Step **states;

    states = player.states;
    if (push_x)
        player.script_arg = 1;
    libc_memmove(&player_x_history[1], &player_x_history[0], 9 * sizeof(s16));
    player_x_history[0] = player.x;
    if (player.step == 7)
        player.link = -1;
    limit_speed_y = 1;
    if (air_move_timer != -1)
        air_move_timer--;
    if (quick_press_frames_left != -1)
        quick_press_frames_left--;
    air_frames++;
    /* object_apply_gravity runs the counters itself for the two rules with a period. */
    gravity = STEP_GRAVITY(OBJECT_STEP(&player));
    if (gravity != GRAVITY_BY_PERIOD && gravity != GRAVITY_UP_BY_PERIOD) {
        if (++player.counts[0] > 2)
            player.counts[0] = 0;
        if (++player.counts[1] > 3)
            player.counts[1] = 0;
    }
    if (air_frames == 23)
        player.speed_y++;
    if (!JUMP_HELD() || air_frames > 12 || was_hit_in_air || player.own_6B || player.step == AIR_FALL) {
        object_apply_gravity(&player);
        if (!(jump_button_phase & 1) && !JUMP_HELD())
            jump_button_phase++;
    }
    if (air_frames == 6) {
        if (player.step == AIR_WALK_OFF || player.step == AIR_CRAWL_OFF)
            object_set_step(&player, AIR_FALL);
        else if (player.step == AIR_RUN_OFF)
            object_set_step(&player, AIR_RUN_JUMP);
    }
    if (player.own_3E != -1)
        player.own_3E += player.speed_y;
    tile_above = object_find_block_above(&player, 2);
    if (player.step != AIR_HIT && player.step != AIR_PLUNGE) {
        player_update_air_move();
        if (player.step == AIR_SUPER_HELICOPTER)
            player_super_helicopter_check_tiles();
    }
    player_air_hit_ceiling(tile_above);
    /* Rising faster than 3 pixels per frame turns the super helicopter back to falling. This patches the step table. */
    if (player.speed_y < -3 && player.step == AIR_SUPER_HELICOPTER && gravity == GRAVITY_UP_BY_PERIOD) {
        STEP_GRAVITY(states[player.state][player.step]) = GRAVITY_BY_FIRST_COUNT;
        player.counts[0] = 0;
        player.counts[1] = 0;
    }
    if (player.speed_y >= 0) {
        if (player.step == AIR_JUMP) {
            object_set_step(&player, AIR_TOP);
            player.own_3E = 0;
        } else if (player.step == AIR_RUN_JUMP || player.step == AIR_RUN_JUMP_2) {
            object_set_step(&player, AIR_ROLL);
            player.own_3E = 0;
        }
    }
    if (player.step == AIR_RUN_JUMP || player.step == AIR_JUMP || player.step == AIR_DIE || player.step == AIR_PLUNGE
        || (player.step == FIST_THROW && player.speed_y < 0) || air_frames <= 2 || player_mode == MODE_DYING) {
        /* No landing here */
    } else if (tile_flags[player.tile].is_ground) {
        /* For the player this only sets speed_y. */
        object_put_on_ground(&player);
        player.y += player.speed_y;
        player.speed_y = 0;
        player.own_6B = 0;
        was_hit_in_air = 0;
        if (!object_on_throwing_tile(&player)) {
            if (current_world == WORLD_CANDY_CHATEAU && current_level == 1)
                object_play_sound(SOUND_LANDING_BY_WORLD, -1);
            else
                object_play_sound(SOUND_LANDING, -1);
        }
        /* Without kept speed he goes on at no less than a pixel per frame in the direction of his last move, or stops
           if x has not changed for ten frames. */
        if (!player.script_arg) {
            for (i = 1; i <= 9; i++) {
                if (player_x_history[i - 1] != player_x_history[i])
                    break;
            }
            if (i != 10) {
                if (player_x_history[i - 1] < player_x_history[i])
                    player_fine_speed_x = MIN(player_fine_speed_x, -256);
                else
                    player_fine_speed_x = MAX(player_fine_speed_x, 256);
            } else
                player_fine_speed_x = 0;
        }
        air_move_timer = -1;
        if (player.step == AIR_HELICOPTER_START) {
            if (!player.frame)
                jump_button_phase = 1;
        } else if (player.step == AIR_HIT)
            player.timer = MIN(player.timer, 90);
        if (player.step == AIR_RUN_JUMP || player.step == AIR_RUN_JUMP_2 || player.step == AIR_ROLL) {
            if ((player_abilities[1] & CAN_RUN)
                && ABS(player.speed_x) >= signed_shift_right(player.states[PLAYER_WALKING][WALK_RUN].speed_right, 4))
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_LAND_ROLL);
            else
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND_ROLL);
        } else if (player.step == AIR_SLIDE_JUMP_START || player.step == AIR_SLIDE_JUMP)
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND_SLIDE);
        else if (player.step == AIR_PAN_JUMP_START || player.step == AIR_PAN_JUMP)
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND_SLIDE_END);
        else
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND);
        if (player.own_3E > 199)
            player_show_hard_landing();
        player.own_3E = -1;
    } else if (player.step != 7) {
        /* A knocked back player lands on an object only on his way down, and is safe for another 90 frames. */
        if (player.step == AIR_HIT) {
            if (player.speed_y >= 0)
                player_find_platform(&limit_speed_y, -1);
            if (player.state != PLAYER_IN_AIR || player.step != AIR_HIT)
                player.timer = 90;
        } else
            player_find_platform(&limit_speed_y, -1);
    }
    if (player_mode != MODE_DYING && player.state == PLAYER_IN_AIR && player.step != AIR_PLUNGE) {
        player_try_climb();
        player_try_ledge();
    }
    /* player_find_platform clears limit_speed_y when speed_y is the exact distance to the platform. */
    if (limit_speed_y == 1) {
        if (player.speed_y > 4)
            player.speed_y = 4;
        if (player.speed_y < -10)
            player.speed_y = -10;
    }
    /* Band Land 15 ends in the lower right corner of its map. */
    if (current_world == WORLD_BAND_LAND && current_level == 15 && player.x + 150 > camera_x_max
        && player.y > (level_map_height << 4) - 100 && player.hit_points != NO_HIT_POINTS_LEFT)
        level_finish();
}
