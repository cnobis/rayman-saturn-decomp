/* Air control works by patching the step table. Leaving the ground overwrites the left and right speeds of the airborne
   steps with the current speed, so a running jump keeps its momentum while the direction is held.

   The height depends on the speed_y chosen here and on the jump button: player_update_air leaves gravity off for up to
   12 frames while it is held. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "progress.h"

/* 1/16 pixel per frame */
enum {
    AIR_SPEED_BACK = 16, /* against the movement */
    AIR_SPEED_SLOW = 32, /* least speed after a walk */
    AIR_SPEED_FAST = 48, /* least speed after a run */
    AIR_SPEED_MAX = 112
};

/* base is the speed from a standstill and the least speed forward. */
void player_set_air_step_speed(u8 state, u8 step, s16 fine_speed, u8 base) {
    Step *record;
    s8 speed, back;
    s8 *left;

    record = &player.states[state][step];
    left = &record->speed_left;
    speed = ABS(fine_speed) >> 4;
    speed = MIN(speed, AIR_SPEED_MAX);
    back = -speed;
    if (player.speed_x > 0) {
        *left = -AIR_SPEED_BACK;
        record->speed_right = MAX(base, speed);
    } else if (player.speed_x < 0) {
        *left = MIN(-base, back);
        record->speed_right = AIR_SPEED_BACK;
    } else {
        *left = -base;
        record->speed_right = base;
    }
}

/* fast is for the steps that follow a running jump. The helicopter can follow either kind and is in both lists. */
void player_set_air_speeds(u8 fast) {
    if (fast) {
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_RUN_JUMP, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_RUN_JUMP_2, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_ROLL, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER_START, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER_END, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER, player_fine_speed_x, AIR_SPEED_FAST);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_RUN_OFF, player_fine_speed_x, AIR_SPEED_FAST);
    } else {
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_JUMP, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_TOP, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_FALL, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_WALK_OFF, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, FIST_WIND_UP, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, FIST_WOUND_UP, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, FIST_THROW, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER_START, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER_END, player_fine_speed_x, AIR_SPEED_SLOW);
        player_set_air_step_speed(PLAYER_IN_AIR, AIR_HELICOPTER, player_fine_speed_x, AIR_SPEED_SLOW);
    }
}

/* script_arg makes him keep his speed in the air. Wind does that, and so does sliding faster than one pixel per
   frame. */
void player_decide_keep_speed(void) {
    if (push_x != 0)
        player.script_arg = 1;
    else if (player.link == -1) {
        switch (on_firm_ground) {
        case 1:
            player.script_arg = 0;
            break;
        case 0:
            if (ABS(player_fine_speed_x) > 256)
                player.script_arg = 1;
            else
                player.script_arg = 0;
            break;
        }
    } else
        player.script_arg = 0;
}

/* The button must have been released since the last jump, which makes jump_button_phase odd. object_follow_ground calls
   this too, when he runs off the end of a slope. */
void player_start_jump(void) {
    s16 speed_y;
    s16 fast_above;
    u8 fast;

    if (!(OBJECT_STEP(&player).flags & STEP_CAN_JUMP))
        return;
    if (jump_button_phase % 2 != 1)
        return;
    if (player.state == PLAYER_SWINGING) {
        player_fine_speed_x = signed_shift_left(player.speed_x, 7);
        player.speed_y -= 2;
    } else if (player.state == PLAYER_CLIMBING)
        player.speed_y = -3;
    else
        player.speed_y = -5;
    speed_y = player.speed_y;
    if (player.link != -1) {
        if (speed_y > level_objects.list[player.link].own_38)
            speed_y = level_objects.list[player.link].own_38;
    } else {
        /* Running uphill turns speed into height. */
        switch (player.tile) {
        case TILE_EMPTY:
            break;
        case TILE_STEEP_1:
        case TILE_SLIPPERY_STEEP_1:
            if (player.speed_x > 5)
                speed_y = -player.speed_x - 1;
            break;
        case TILE_STEEP_2:
        case TILE_SLIPPERY_STEEP_2:
            if (player.speed_x < -5)
                speed_y = player.speed_x - 1;
            break;
        case TILE_GENTLE_1:
        case TILE_GENTLE_2:
        case TILE_SLIPPERY_GENTLE_1:
        case TILE_SLIPPERY_GENTLE_2:
            if (player.speed_x > 10)
                speed_y = -signed_shift_right(player.speed_x, 1) - 1;
            break;
        case TILE_GENTLE_3:
        case TILE_GENTLE_4:
        case TILE_SLIPPERY_GENTLE_3:
        case TILE_SLIPPERY_GENTLE_4:
            /* speed_x is negative here, so these slopes make him jump downward. */
            if (player.speed_x < -10)
                speed_y = -signed_shift_right(player.speed_x, 1) - 1;
            break;
        case TILE_SLIPPERY_GROUND:
            break;
        }
    }
    player.speed_y = speed_y;
    player_decide_keep_speed();
    if (player_abilities[1] & IS_SMALL)
        fast_above = 256;
    else
        fast_above = 512;
    if (player_rides_pan) {
        player_set_air_speeds(0);
        if (player.state == PLAYER_STANDING && player.step == STAND_SLIDE)
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_SLIDE_JUMP_START);
        else
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_PAN_JUMP_START);
    } else {
        fast = ABS(player_fine_speed_x) > fast_above;
        player_set_air_speeds(fast);
        if (fast)
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_RUN_JUMP);
        else
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_JUMP);
    }
    was_hit_in_air = 0;
    air_frames = 0;
    air_move_timer = -1;
    player.counts[0] = 0;
    player.counts[1] = 0;
    player.link = -1;
    jump_button_phase = 0;
    player_fist.charging = 0;
    player_takeoff_x = player.x;
    player_takeoff_y = player.y;
    if (player_abilities[1] & IS_SMALL)
        player.speed_y = signed_shift_right(player.speed_y, 1) - 1;
}
