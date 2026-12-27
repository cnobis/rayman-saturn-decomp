/* Horizontal movement, on the ground and also in the air while left or right is held.

   player_fine_speed_x is in 1/256 pixel and carries the momentum from frame to frame. player.speed_x is what he moves
   in this frame, in whole pixels. player_ground_physics determines the target speed and the grip of the ground, and
   player_accelerate_x brings the fine speed closer to the target. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "progress.h"

/* The player falls off a platform that is farther than this from his feet (in pixels). */
#define PLATFORM_REACH 8

/* accel 0 sets the speed to target at once. Any other value adds target * accel / 256 per frame, with accel / 8 taken
   off as friction, so small values are slippery ground. slope pushes to the left if negative. push is the wind.

   On foot this also sets speed_y to keep the feet on the ground. */
void player_accelerate_x(u8 accel, s16 slope, s16 target, s16 push) {
    s16 slope_extra;
    s16 limit;
    s16 change;
    s16 friction;
    s32 slope_push;
    s16 slope_part;
    s16 drive;
    s32 base;

    if (accel == 0) {
        player_fine_speed_x = target;
        friction = 0;
    } else {
        drive = signed_shift_right32(target * accel, 8);
        friction = signed_shift_right(accel, 3);
        friction = friction ? friction : 1;
        slope_push = signed_shift_left(slope, 2);
        slope_part = slope_push;
        change = signed_shift_left(push, 3) + (drive + slope_push);
        /* The caves are missing, so slope_extra is uninitialized there. */
        switch (current_world) {
        case WORLD_DREAM_FOREST:
        case WORLD_BAND_LAND:
        case WORLD_PICTURE_CITY:
        case WORLD_CANDY_CHATEAU:
            slope_extra = 6;
            break;
        case WORLD_BLUE_MOUNTAINS:
            slope_extra = 3;
            break;
        }
        /* The limit is the target, or 0 if the target lies the other way. The slope and the push raise it. A speed that
           is already past it stays. */
        if (change > 0) {
            base = drive > 0 ? target : 0;
            limit = (slope_part > 0 ? base + signed_shift_left(slope_extra + slope, 8) / friction : base)
                    + signed_shift_left(push, 8);
            if (player_fine_speed_x > limit)
                limit = player_fine_speed_x;
        } else if (change < 0) {
            base = drive < 0 ? target : 0;
            limit = (slope_part < 0 ? base + signed_shift_left(slope - slope_extra, 8) / friction : base)
                    + signed_shift_left(push, 8);
            if (player_fine_speed_x < limit)
                limit = player_fine_speed_x;
        } else
            limit = player_fine_speed_x;
        if (change != 0) {
            if (limit > 0) {
                if (player_fine_speed_x < limit)
                    player_fine_speed_x += change;
                if (player_fine_speed_x > limit)
                    player_fine_speed_x = limit;
            } else {
                if (player_fine_speed_x > limit)
                    player_fine_speed_x += change;
                if (player_fine_speed_x < limit)
                    player_fine_speed_x = limit;
            }
        }
    }
    if (player_fine_speed_x != 0) {
        /* Goes through limit because a direct assignment compiles differently. */
        limit = speed_to_frame_pixels(signed_shift_right(player_fine_speed_x, 4));
        player.speed_x = limit;
        if (tile_flags[object_find_wall(&player, 0)].is_block && player.state != PLAYER_IN_AIR) {
            player.speed_x = 0;
            player_fine_speed_x = 0;
            player.script_arg = 0;
        }
    } else {
        player.speed_x = 0;
    }
    if ((player.state == PLAYER_STANDING || player.state == PLAYER_WALKING || player.state == PLAYER_SPECIAL)
        && player.link == -1)
        object_follow_ground(&player);
    if (player.state == PLAYER_IN_AIR && player.step == AIR_SUPER_HELICOPTER)
        friction += 2;
    if (player_fine_speed_x >= friction)
        player_fine_speed_x -= friction;
    else if (player_fine_speed_x <= -friction)
        player_fine_speed_x += friction;
    else
        player_fine_speed_x = 0;
}

void player_ground_physics(void) {
    s16 slope;
    u8 accel;
    u8 old_state;
    u8 accel_sliding;
    u8 accel_firm;
    s16 target;
    u8 falling; /* never read */
    Object *platform;

    slope = 0;
    if (current_world == WORLD_BLUE_MOUNTAINS)
        accel_sliding = 32;
    else
        accel_sliding = 16;
    if (player.link != -1) {
        platform = &level_objects.list[player.link];
        if (!(platform->flags2 & OBJ2_CARRIES))
            player.link = -1;
        if (ABS(platform->own_40) > PLATFORM_REACH || platform->own_40 < 0 || player.link == -1) {
            player_find_platform(&falling, player.link);
            if (player.link != -1 && ABS(platform->own_40) > PLATFORM_REACH) {
                player.link = -1;
                old_state = player.state;
                object_set_state(&player, PLAYER_IN_AIR);
                if (player_rides_pan) {
                    if (old_state == PLAYER_STANDING && player.step == STAND_SLIDE)
                        object_set_step(&player, AIR_SLIDE_JUMP);
                    else
                        object_set_step(&player, AIR_PAN_JUMP);
                } else {
                    if (old_state == PLAYER_WALKING
                        && (player.step == WALK_CRAWL_BACK_START || player.step == WALK_CRAWL_BACK))
                        PLAYER_FLAGS->flip = !PLAYER_FLAGS->flip;
                    if (old_state == PLAYER_WALKING) {
                        if (player.step == WALK_RUN)
                            object_set_step(&player, AIR_RUN_OFF);
                        else
                            object_set_step(&player, AIR_WALK_OFF);
                    } else
                        object_set_step(&player, AIR_TOP);
                }
                player.own_3E = 0;
                air_frames = 0;
            }
        }
    }
    if (!player_step_speed_off)
        object_speed_from_step(&player);
    /* The backward crawl moves against the facing direction. STAND_CRAWL_BACK_END is a step of another state and never
       matches. */
    if (player.state == PLAYER_WALKING
        && (player.step == WALK_CRAWL_BACK_START || player.step == STAND_CRAWL_BACK_END
            || player.step == WALK_CRAWL_BACK))
        player.speed_x = -player.speed_x;
    target = signed_shift_left(player.speed_x, 4);
    /* On firm ground a speed above one pixel per frame is reached at once. */
    if (player.speed_x) {
        if (ABS(target) > 256)
            accel_firm = 0;
        else
            accel_firm = 255;
        /* No effect because player_accelerate_x overwrites speed_x. */
        if (push_x > 0)
            player.speed_x += 10;
        else if (push_x < 0)
            player.speed_x -= 10;
    } else
        accel_firm = 0;
    if (player.state == PLAYER_IN_AIR) {
        /* Kept speed leaves little control, slightly more when he moves the way he faces. */
        if (player.step == AIR_SUPER_HELICOPTER || player.script_arg) {
            if ((PLAYER_FLAGS->flip && player_fine_speed_x > 0) || (!PLAYER_FLAGS->flip && player_fine_speed_x < 0))
                accel = 12;
            else
                accel = 8;
        } else
            accel = accel_firm;
        slope = 0;
    } else if (player.state == PLAYER_STANDING || player.state == PLAYER_WALKING || player.state == PLAYER_SPECIAL) {
        if (player.link != -1) {
            accel = 0;
            slope = 0;
        } else {
            switch (player.tile) {
            case TILE_EMPTY:
            case TILE_TURN_MARK:
            case TILE_HURTS:
            case TILE_THROWS_UP:
            case TILE_KILLS:
            case TILE_PLUNGE:
            case TILE_SLIPPERY_GROUND:
                if (!tile_flags[player.tile].is_wall && !tile_flags[player.tile_below].is_slippery
                    && tile_flags[player.tile_below].is_ground)
                    accel = accel_firm;
                else if (player.speed_x || player_fine_speed_x || push_x)
                    accel = accel_sliding;
                else
                    accel = accel_firm;
                slope = 0;
                break;
            case TILE_STEEP_1:
            case TILE_STEEP_2:
            case TILE_GENTLE_1:
            case TILE_GENTLE_2:
            case TILE_GENTLE_3:
            case TILE_GENTLE_4:
            case TILE_CLIMB:
            case TILE_GROUND:
                accel = accel_firm;
                slope = 0;
                break;
            case TILE_SLIPPERY_STEEP_1:
                accel = accel_sliding;
                slope = -6;
                break;
            case TILE_SLIPPERY_STEEP_2:
                accel = accel_sliding;
                slope = 6;
                break;
            case TILE_SLIPPERY_GENTLE_1:
            case TILE_SLIPPERY_GENTLE_2:
                accel = accel_sliding;
                slope = -4;
                break;
            case TILE_SLIPPERY_GENTLE_3:
            case TILE_SLIPPERY_GENTLE_4:
                accel = accel_sliding;
                slope = 4;
                break;
            case TILE_BLOCK:
                /* At the foot of a slope his feet are already in the block below it. */
                switch (player.tile_above) {
                case TILE_SLIPPERY_GENTLE_1:
                case TILE_SLIPPERY_GENTLE_2:
                    accel = accel_sliding;
                    slope = -4;
                    break;
                case TILE_SLIPPERY_GENTLE_3:
                case TILE_SLIPPERY_GENTLE_4:
                    accel = accel_sliding;
                    slope = 4;
                    break;
                default:
                    accel = accel_firm;
                    slope = 0;
                    break;
                case TILE_SLIPPERY_STEEP_1:
                    accel = accel_sliding;
                    slope = -6;
                    break;
                case TILE_SLIPPERY_STEEP_2:
                    accel = accel_sliding;
                    slope = 6;
                    break;
                }
                break;
            }
        }
    }
    /* accel is uninitialized from PLAYER_CLIMBING on, and for tiles that the switch leaves out. */
    if (player_rides_pan == 1)
        accel >>= 1;
    player_accelerate_x(accel, slope, target, push_x);
}

void player_stop_moving(void) {
    u8 state = player.state;

    if (state == PLAYER_WALKING || player.link != -1) {
        switch (IN_STEP(state, player.step)) {
        case IN_STEP(PLAYER_WALKING, WALK_CRAWL_START):
        case IN_STEP(PLAYER_WALKING, WALK_CRAWL):
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_CRAWL_END);
            break;
        case IN_STEP(PLAYER_WALKING, WALK_CRAWL_BACK_START):
        case IN_STEP(PLAYER_WALKING, WALK_CRAWL_BACK):
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_CRAWL_BACK_END);
            break;
        case IN_STEP(PLAYER_WALKING, WALK_NORMAL):
        case IN_STEP(PLAYER_WALKING, WALK_RUN):
        case IN_STEP(PLAYER_WALKING, WALK_TURN):
        case IN_STEP(PLAYER_WALKING, WALK_TURN_END):
        case IN_STEP(PLAYER_WALKING, WALK_LAND_ROLL):
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
            break;
        }
        if (player_fine_speed_x == 0) {
            player.speed_y = 0;
            player.speed_x = 0;
        }
    } else if (state == PLAYER_CLIMBING) {
        player.speed_y = 0;
        object_set_step(&player, CLIMB_STOP);
    }
}
