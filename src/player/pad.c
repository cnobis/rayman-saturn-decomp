/* One handler for each direction and button. It is called on every frame while it is held. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "pad.h"
#include "player.h"

/* Nothing here starts this step. Its animation is held at the last frame while down is held or the ceiling is low. */
#define STAND_STEP_20 20

/* 1/256 pixel per frame */
#define SKID_ENDS_AT 128

#define PLAYER_STEP OBJECT_STEP(&player)
#define PLAYER_STEP_BITS ((StepBits **)player.states)[player.state][player.step]

/* 1 is right */
#define FACED_SIDE ((ObjectFlagsAt *)&player)->flip

/* Blocks within about 40 pixels above the feet leave no room to stand up. */
#define NO_HEADROOM() (tile_flags[(u8)object_find_block_above(&player, 2)].is_block)

extern s16 D_060AB4A4; /* never read */

void player_on_down(void) {
    u8 step;

    switch (player.state) {
    case PLAYER_CLIMBING:
        if (player.step != FIST_WIND_UP && player.step != FIST_WOUND_UP) {
            player.speed_y = 1;
            if (player.scale && frame_divider[2])
                object_animate(&player);
            player_read_climb_tiles(&player);
            if (climb_tile != TILE_CLIMB) {
                player_start_fall();
                break;
            }
            if (player.step != CLIMB_DOWN)
                object_set_step(&player, CLIMB_DOWN);
        } else
            player.speed_y = 0;
        break;
    case PLAYER_STANDING:
        step = player.step;
        if (step == STAND_REST || step == STAND_REST_2 || step == STAND_REST_3 || step == STAND_TEETER
            || step == STAND_TEETER_BACK || step == STAND_LAND || step == STAND_LAND_ROLL
            || step == STAND_SKID_START || step == STAND_SKID || step == STAND_SKID_END || step == STAND_SETTLE
            || step == STAND_SLIDE || step == STAND_SLIDE_START || step == STAND_SLIDE_END
            || step == FIST_THROW || step == STAND_LOOK_ROUND || step == STAND_IDLE_2 || step == STAND_IDLE_3) {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LIE_DOWN);
        } else if (step == STAND_STEP_20 && OBJECT_ANIM_ENDS(&player)) {
            /* Holds the last frame. object_set_frame counts from the end if the step runs backward, so the direction is
               flipped for the call. */
            PLAYER_STEP_BITS.backward = !PLAYER_STEP_BITS.backward;
            object_set_frame(&player, 1);
            PLAYER_STEP_BITS.backward = !PLAYER_STEP_BITS.backward;
        }
        player_ground_physics();
        break;
    case PLAYER_WALKING:
        if (!(player_abilities[1] & FORCED_WALK) && !pad_l(0) && !pad_r(0))
            player_stop_moving();
        player_ground_physics();
        break;
    case PLAYER_HANGING:
        player.y += 14;
        player_start_fall();
        break;
    case PLAYER_FLYING:
        player.flags |= OBJ_FLIP;
        player_fine_speed_x = 0;
        if (player.speed_y <= 2 && !player.counts[0])
            player.speed_y++;
        break;
    }
}

void player_on_up(void) {
    switch (player.state) {
    case PLAYER_CLIMBING:
        if (player.step != FIST_WIND_UP && player.step != FIST_WOUND_UP) {
            player_read_climb_tiles(&player);
            if (climb_tile == TILE_EMPTY) {
                player_start_fall();
                player.own_6B = 10;
                player.speed_y = 1;
            } else if (climb_tile != TILE_CLIMB) {
                player.speed_y = 0;
            } else {
                player.speed_y = -1;
                if (player.scale && frame_divider[2])
                    object_animate(&player);
            }
            if (player.step != CLIMB_UP)
                object_set_step(&player, CLIMB_UP);
        } else {
            player.speed_y = 0;
        }
        break;
    case PLAYER_WALKING:
        if (!(player_abilities[1] & FORCED_WALK) && !pad_l(0) && !pad_r(0))
            player_stop_moving();
        break;
    case PLAYER_HANGING:
        scroll_dy = SCROLL_DY_LOOK_UP;
        break;
    case PLAYER_STANDING:
        if (player.step == STAND_SKID && ABS(player_fine_speed_x) <= SKID_ENDS_AT)
            object_set_step(&player, STAND_SKID_END);
        player_ground_physics();
        if (player.link == -1)
            scroll_dy = SCROLL_DY_LOOK_UP;
        if (player.state == PLAYER_STANDING && player.step == STAND_LIE && !NO_HEADROOM())
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_GET_UP);
        break;
    case PLAYER_FLYING:
        player.flags |= OBJ_FLIP;
        player_fine_speed_x = 0;
        if (player.speed_y > -3 && player.counts[0] == 0)
            player.speed_y--;
        break;
    }
}

/* right is 1 or 0. On slippery ground a change of side goes through WALK_TURN. */
void player_on_left_right(s16 right) {
    Anim *old_anim;

    switch (player.state) {
    case PLAYER_WALKING:
        direction_inputs++;
        if (PLAYER_STEP.flags & STEP_LOW && !pad_l(0) && !pad_r(0)) {
            if (!NO_HEADROOM()) {
                if (player.state != PLAYER_STANDING || player.step != STAND_GET_UP)
                    object_set_state_and_step(&player, PLAYER_STANDING, STAND_GET_UP);
            } else if (player.state != PLAYER_STANDING
                       || (player.step != STAND_LIE && player.step != STAND_HIT_LYING)) {
                /* start at the frame number where the crawl ended */
                old_anim = &player.anims[player.anim];
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE);
                player.frame = old_anim->frame_count - 1;
            }
        } else if (FACED_SIDE != right && player.step != WALK_CRAWL_BACK
                   /* Steps of PLAYER_STANDING, they never match here. */
                   && player.step != STAND_LIE_TURN && player.step != STAND_LIE_TURN_2 && on_firm_ground != 1)
            object_set_state_and_step(&player, PLAYER_WALKING, WALK_TURN);
        if (!(PLAYER_STEP.flags & STEP_LOW))
            FACED_SIDE = right;
        player_ground_physics();
        break;
    case PLAYER_STANDING:
        direction_inputs++;
        if (player.step == STAND_LIE && !pad_down(0) && !NO_HEADROOM())
            object_set_state_and_step(&player, PLAYER_WALKING, WALK_NORMAL);
        else if (player.step != FIST_WIND_UP && player.step != FIST_WOUND_UP && player.step != STAND_GRIMACE
                 && player.step != STAND_STEP_20 && player.step != STAND_LIE && player.step != STAND_CRAWL_END
                 && player.step != STAND_CRAWL_BACK_END && player.step != STAND_LIE_TURN
                 && player.step != STAND_LIE_TURN_2 && player.step != STAND_HIT_LYING) {
            if (FACED_SIDE != right) {
                if (on_firm_ground != 1)
                    object_set_state_and_step(&player, PLAYER_WALKING, WALK_TURN);
                else
                    object_set_state_and_step(&player, PLAYER_WALKING, WALK_NORMAL);
                FACED_SIDE = right;
            } else {
                object_set_state(&player, PLAYER_WALKING);
                object_set_step(&player, WALK_NORMAL);
            }
        }
        player_ground_physics();
        break;
    case PLAYER_IN_AIR:
        direction_inputs++;
        /* Without kept speed, the speed of the step applies at once. */
        if (player.step != AIR_SUPER_HELICOPTER && player.script_arg == 0)
            player_fine_speed_x = 0;
        player_ground_physics();
        if (!player_rides_pan)
            FACED_SIDE = right;
        break;
    case PLAYER_CLIMBING:
        direction_inputs++;
        if ((player.step == CLIMB_UP && pad_up(0)) || (player.step == CLIMB_DOWN && pad_down(0))) {
            player_read_climb_tiles(&player);
            if (climb_tile == TILE_EMPTY) {
                if (player.step == CLIMB_UP) {
                    player_start_fall();
                    player.own_6B = 10;
                    player.speed_y = 1;
                } else
                    player_start_fall();
            } else if (climb_tile != TILE_CLIMB)
                player_stop_moving();
        } else if (player.step == CLIMB_UP || player.step == CLIMB_DOWN)
            player_stop_moving();
        /* An odd phase means the button was released, so holding it from an earlier jump does nothing. */
        if (JUMP_HELD() && jump_button_phase % 2 == 1 && player.step != FIST_WIND_UP && player.step != FIST_WOUND_UP
            && player.step != FIST_THROW) {
            player_start_jump();
            player_fine_speed_x = 256;
        } else {
            if (player.step == FIST_THROW && FACED_SIDE != right)
                object_set_step(&player, CLIMB_REST);
            if (player.step != FIST_WIND_UP && player.step != FIST_WOUND_UP)
                FACED_SIDE = right;
        }
        break;
    case PLAYER_HANGING:
        direction_inputs++;
        if (FACED_SIDE != right)
            player_start_fall();
        break;
    case PLAYER_FLYING:
        direction_inputs++;
        player.flags |= OBJ_FLIP;
        player_fine_speed_x = 0;
        /* from here on 1 or -1 */
        right = right ? right : -1;
        if (right * player.speed_x <= 2 && player.counts[0] == 0)
            player.speed_x += right;
        break;
    case PLAYER_SPECIAL:
        break;
    }
}

void player_on_no_direction(void) {
    Anim *old_anim;
    /* A separate variable for each use compiles differently. */
    u32 v;
    u32 k;

    switch (player.state) {
    case PLAYER_WALKING:
        if ((!(PLAYER_STEP.flags & STEP_LOW) || (!pad_l(0) && !pad_r(0))) && player.step != WALK_TURN
            && player.step != WALK_TURN_END && !(player_abilities[1] & FORCED_WALK)) {
            object_set_state(&player, PLAYER_STANDING);
            /* player.step is still a step of PLAYER_WALKING here. */
            if (player.step == WALK_CRAWL_START || player.step == WALK_CRAWL)
                object_set_step(&player, STAND_CRAWL_END);
            else if (player.step == WALK_CRAWL_BACK_START || player.step == WALK_CRAWL_BACK)
                object_set_step(&player, STAND_CRAWL_BACK_END);
            else if (player.step == WALK_RUN || player.step == WALK_LAND_ROLL)
                object_set_step(&player, STAND_SKID_START);
            else if (!pad_l(0) && !pad_r(0))
                object_set_step(&player, STAND_REST);
        }
        player_ground_physics();
        break;
    case PLAYER_STANDING:
        player.speed_x = 0;
        if (player.own_3C != -1 && player.step == STAND_REST) {
            if (player.own_3C == 1)
                object_set_step(&player, STAND_TEETER_BACK);
            else
                object_set_step(&player, STAND_TEETER);
        }
        if (PLAYER_STEP.flags & STEP_LOW && !pad_r(0) && !pad_l(0)) {
            if (!tile_flags[(u8)(v = object_find_block_above(&player, 2))].is_block) {
                if (player.state != PLAYER_STANDING || player.step != STAND_GET_UP)
                    object_set_state_and_step(&player, PLAYER_STANDING, STAND_GET_UP);
            } else if (player.state != PLAYER_STANDING
                       || (player.step != STAND_LIE && player.step != STAND_HIT_LYING)) {
                old_anim = &player.anims[player.anim];
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE);
                player.frame = old_anim->frame_count - 1;
            }
        } else if (player.step == STAND_SKID && ABS(player_fine_speed_x) <= SKID_ENDS_AT)
            object_set_step(&player, STAND_SKID_END);
        else if (player.step == STAND_STEP_20 && OBJECT_ANIM_ENDS(&player)) {
            if (tile_flags[(u8)(v = object_find_block_above(&player, 2))].is_block) {
                PLAYER_STEP_BITS.backward = !PLAYER_STEP_BITS.backward;
                object_set_frame(&player, 1);
                PLAYER_STEP_BITS.backward = !PLAYER_STEP_BITS.backward;
            }
        } else if (player.step == STAND_LOOK_ROUND || player.step == STAND_IDLE_2 || player.step == STAND_IDLE_3) {
            if (OBJECT_ANIM_ENDS(&player)) {
                idle_frames = 0;
                object_set_step(&player, STAND_REST);
            }
        } else if ((u8)(k = player.step) <= STAND_REST_2 || player.step == STAND_REST_3) {
            if (++idle_frames >= 500)
                object_set_step(&player, STAND_LOOK_ROUND);
        }
        player_ground_physics();
        break;
    case PLAYER_CLIMBING:
        if (player.step == CLIMB_UP || player.step == CLIMB_DOWN) {
            object_set_step(&player, CLIMB_STOP);
            player.speed_y = 0;
        }
        break;
    case PLAYER_IN_AIR:
        idle_frames = 0;
        D_060AB4A4 = 0;
        if (player.step != AIR_HIT)
            player.speed_x = 0;
        if (player.step == AIR_SUPER_HELICOPTER || player.script_arg != 0)
            player_accelerate_x(8, 0, 0, push_x);
        else
            player_accelerate_x(0, 0, 0, push_x);
        break;
    case PLAYER_SPECIAL:
    case PLAYER_HANGING:
        break;
    case PLAYER_FLYING:
        direction_inputs++;
        player.flags |= OBJ_FLIP;
        player_fine_speed_x = 0;
        if (player.counts[0] == 0) {
            if (player.speed_x > 0)
                player.speed_x--;
            else if (player.speed_x < 0)
                player.speed_x++;
            if (player.speed_y > 0)
                player.speed_y--;
            else if (player.speed_y < 0)
                player.speed_y++;
        }
        break;
    }
}

/* Crawl to the right. Lying down cancels a charging fist. */
void player_on_r(void) {
    switch (player.state) {
    case PLAYER_STANDING:
        if (player.step == STAND_LIE || player.step == STAND_CRAWL_END) {
            if (player.flags & OBJ_FLIP)
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_CRAWL_START);
            else {
                FACED_SIDE ^= 1;
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE_TURN);
            }
        } else if (player.step != STAND_LIE_TURN) {
            if (!player_fist.flying) {
                player_fist.charging = 0;
                player_fist.charge = 0;
            }
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LIE_DOWN);
        }
        player_ground_physics();
        break;
    case PLAYER_WALKING:
        if (player.step == WALK_CRAWL_START || player.step == WALK_CRAWL) {
            if (!(player.flags & OBJ_FLIP)) {
                player.flags |= OBJ_FLIP;
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE_TURN);
            }
        } else if (!(PLAYER_STEP.flags & STEP_LOW))
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LIE_DOWN);
        player_ground_physics();
        break;
    }
}

void player_on_l(void) {
    switch (player.state) {
    case PLAYER_STANDING:
        if (player.step == STAND_LIE || player.step == STAND_CRAWL_END) {
            if (!(player.flags & OBJ_FLIP))
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_CRAWL_START);
            else {
                FACED_SIDE ^= 1;
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE_TURN);
            }
        } else if (player.step != STAND_LIE_TURN) {
            if (!player_fist.flying) {
                player_fist.charging = 0;
                player_fist.charge = 0;
            }
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LIE_DOWN);
        }
        player_ground_physics();
        break;
    case PLAYER_WALKING:
        if (player.step == WALK_CRAWL_START || player.step == WALK_CRAWL) {
            if (player.flags & OBJ_FLIP) {
                player.flags &= ~OBJ_FLIP;
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE_TURN);
            }
        } else if (!(PLAYER_STEP.flags & STEP_LOW))
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LIE_DOWN);
        player_ground_physics();
        break;
    }
}

/* The options can assign a third button, which has no function. */
void player_on_third_button(void) {
}

/* He runs or plants a seed if he can, and pulls a face as long as he has learned neither. */
void player_on_action_button(void) {
    if (player.state == PLAYER_IN_AIR)
        return;
    if (player.state != PLAYER_WALKING) {
        player_stop_moving();
        if (player.state != PLAYER_STANDING)
            return;
        if (player.step == STAND_REST || player.step == STAND_REST_2 || player.step == STAND_REST_3
            || player.step == STAND_IDLE_3 || player.step == STAND_LOOK_ROUND || player.step == STAND_IDLE_2
            || player.step == STAND_TEETER || player.step == STAND_LAND) {
            if (player_abilities[0] & CAN_PLANT_SEED) {
                if (player.link == -1) {
                    object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_PLANT_SEED);
                    player.speed_x = 0;
                    player.speed_y = 0;
                }
            } else if (player_rides_pan == 0 && player.step != STAND_GRIMACE
                       && !(player_abilities[1] & (FORCED_WALK | CAN_RUN))
                       && player.step != STAND_LAND && !(player_abilities[2] & IS_CHANGED_BY_DRUMSTICK)) {
                object_set_step(&player, STAND_GRIMACE);
            }
        }
    } else {
        if (!(player_abilities[1] & FORCED_WALK)) {
            if ((player_abilities[1] & CAN_RUN) && player.step == WALK_NORMAL)
                object_set_step(&player, WALK_RUN);
        }
    }
}

void player_on_fist_button(void) {
    if (player_fist.flying == 0 && (player_abilities[0] & CAN_THROW_FIST) && !(player_abilities[1] & FORCED_WALK))
        fist_begin_charge();
}

/* Jumping off a climbing tile also needs a direction (see player_on_left_right). */
void player_on_jump_button(void) {
    if (level_ending == 0) {
        switch (player.state) {
        case PLAYER_STANDING:
        case PLAYER_WALKING:
        case PLAYER_IN_AIR:
        case PLAYER_HANGING:
        case PLAYER_SWINGING:
            player_start_jump();
            break;
        }
    }
}
