/* The order inside player_update_normal matters. The pad handlers (player_on_...) choose the step and the speed.
   Platforms, slips, objects and walls then correct that speed, and only after that does the player move, animate and
   touch objects. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "pad.h"
#include "platforms.h"
#include "player.h"
#include "progress.h"
#include "sound.h"

/* JUMP_HELD is in player.h. */
#define FIST_HELD() button_config.queries[1](button_config.fist_argument)
#define THIRD_HELD() button_config.queries[2](button_config.third_argument)
#define ACTION_HELD() button_config.queries[3](button_config.action_argument)

#define TILE_AT(x, y) CALLED_AS(s16 (*)(s16, s16), tile_at)(x, y)

/* 1 held alone, 2 the one that counts while both are held */
extern u8 r_held;
extern u8 l_held;

extern s16 D_060ABCF2; /* never written. The planting music plays only at 0 */

s16 tile_is_slippery_slope(u8 type) {
    return tile_flags[type].is_slope && tile_flags[type].is_slippery;
}

/* Tests the tiles 8, 24 and 40 pixels above the feet (two frames ahead). A block with a slippery slope on top does not
   stop him.

   The air speeds are recomputed as well, because they came from the speed that he has now lost. */
void player_check_wall(void) {
    s16 x;
    s16 y;
    u8 tile0;
    u8 tile1;
    u8 tile2;
    u8 tile3;
    s16 wall;

    if (player.state == PLAYER_SWINGING)
        return;
    x = player.x + player.offset_x;
    y = player.y + player.offset_y;
    if (tile_flags[player.tile].is_slope)
        y -= 8;
    x += player.speed_x * 2;
    tile0 = TILE_AT(x, y - 8);
    tile1 = TILE_AT(x, y - 24);
    tile2 = TILE_AT(x, y - 40);
    tile3 = TILE_AT(x, y - 56);
    wall = 0;
    if (tile_flags[tile0].is_block && !tile_is_slippery_slope(tile1))
        wall = 1;
    if (!(OBJECT_STEP(&player).flags & STEP_LOW) && !(player_abilities[1] & IS_SMALL) && !wall) {
        if (tile_flags[tile1].is_block && !tile_is_slippery_slope(tile2))
            wall = 1;
        else if (tile_flags[tile2].is_block && !tile_is_slippery_slope(tile3))
            wall = 1;
    }
    if (wall) {
        player.speed_x = 0;
        player_fine_speed_x = 0;
        player.script_arg = 0;
        player_set_air_speeds(1);
        player_set_air_speeds(0);
    }
}

void player_handle_directions(void) {
    if (player_rides_pan == 1) {
        /* The pan moves by itself. The pad only turns him around while it stands still. */
        if (player_fine_speed_x == 0 && player.speed_y == 0) {
            if (pad_right(0) && !(player.flags & OBJ_FLIP))
                player_on_left_right(1);
            else if (pad_left(0) && (player.flags & OBJ_FLIP))
                player_on_left_right(0);
        } else if (player_fine_speed_x > 0 && !(player.flags & OBJ_FLIP))
            player_on_left_right(1);
        else if (player_fine_speed_x < 0 && (player.flags & OBJ_FLIP))
            player_on_left_right(0);
        if (direction_inputs == 0)
            player_on_no_direction();
        else
            idle_frames = 0;
    } else if (!(player_abilities[1] & SIDES_SWAPPED)) {
        /* A forced walk goes to the right and ignores the pad. */
        if (pad_right(0) || (player_abilities[1] & FORCED_WALK))
            player_on_left_right(1);
        if (pad_left(0) && !(player_abilities[1] & FORCED_WALK))
            player_on_left_right(0);
        if (pad_down(0) && direction_inputs == 0 && !(player_abilities[1] & FORCED_WALK)) {
            player_on_down();
            direction_inputs++;
        }
        if (pad_up(0) && direction_inputs == 0 && !(player_abilities[1] & FORCED_WALK)) {
            player_on_up();
            direction_inputs++;
        }
        if (direction_inputs == 0 && !(player_abilities[1] & FORCED_WALK))
            player_on_no_direction();
        else
            idle_frames = 0;
    } else {
        if (pad_right(0))
            player_on_left_right(0);
        if (pad_left(0))
            player_on_left_right(1);
        if (pad_down(0) && direction_inputs == 0) {
            player_on_down();
            direction_inputs++;
        }
        if (pad_up(0) && direction_inputs == 0) {
            player_on_up();
            direction_inputs++;
        }
        if (direction_inputs == 0)
            player_on_no_direction();
        else
            idle_frames = 0;
    }
}

/* The record for the echo is written even while he is dying or off the screen. */
void player_update_normal(void) {
    s16 x, y, w, h;
    s16 feet_x, feet_y;

    scroll_dy = 0;
    scroll_dx = 0;
    CALLED_AS(void (*)(), object_update_sound)(-1, CALLED_AS(u8 (*)(), object_sound_unused_argument)(&player));

    if (CALLED_AS(u8 (*)(), player_check_bounds_and_death)()) {
        feet_x = player.x + player.offset_x;
        feet_y = player.y + player.offset_y;
        player.own_40 = (feet_x >> 4) + (feet_y >> 4) * level_map.w;
        player_check_special_tile();
        if (forced_scroll_y != -1 && player.screen_y + player.offset_y < 0)
            player.speed_y = 0;
        if (player.timer == -1 && OBJECT_STEP(&player).flags & STEP_VULNERABLE && player_touches_hurting_tile())
            player_take_hit(1, 0);
        /* the drumstick's small form has grown back to full size */
        if (player_abilities[2] & IS_CHANGED_BY_DRUMSTICK && player.timer == -1 && player.scale == 0)
            player_toggle_drumstick_form();
        direction_inputs = 0;
        object_update_screen_pos(&player);
        /* On a platform only the platform sets the speed. */
        if (player.link == -1)
            object_read_ground(&player);
        if (player.link != -1) {
            player.speed_x = 0;
            player.speed_y = 0;
        }

        /* The level can send him to an x position, which he obeys from any upright step on the ground. MOVE_WAIT for a
           target of 0 does not last, player_walk_to_target_x picks the step again below. The steps given by number are
           never entered. */
        if (player_target_x != NO_TARGET
            && !(OBJECT_STEP(&player).flags & STEP_LOW)
            && ((player.state == PLAYER_STANDING && player.step != 4 && player.step != 5 && player.step != 6
                 && player.step != 7 && player.step != 9 && player.step != 10)
                || (player.state == PLAYER_WALKING && player.step != 1)
                || (player.state == PLAYER_SPECIAL && player.step != 1 && (player.step != 2 && player.step != 3)
                    && player.step != 4))) {
            if (player_target_x)
                object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_WALK_TO);
            else
                object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_WAIT);
        }

        /* The pad is ignored during a knockback, a plunge and PLAYER_SPECIAL. */
        if (player.state == PLAYER_IN_AIR && (player.step == AIR_HIT || player.step == AIR_PLUNGE)) {
            player_update_air();
        } else if (player.state == PLAYER_SPECIAL) {
            if (player.step == MOVE_PLANT_SEED) {
                player_start_planted_seed();
                /* The water of the level starts to rise. */
                if (water_leader_id != -1) {
                    level_objects.list[water_leader_id].timer = 1;
                    if (D_060ABCF2 == 0)
                        music_play_planting_once();
                }
            } else if (player.step == MOVE_WAIT || player.step == MOVE_WALK_TO) {
                player_walk_to_target_x();
            }
            if (player.step != MOVE_DIE && player.step != MOVE_LEVEL_DONE && player.step != MOVE_DIE_SHRINK)
                player_ground_physics();
        } else {
            /* With both shoulder buttons held the later one counts. If they were pressed in the same frame, it is the
               one on the side he faces. */
            if (!player_rides_pan && !(player_abilities[1] & FORCED_WALK)
                && (u8)(player.state - PLAYER_STANDING) <= PLAYER_WALKING - PLAYER_STANDING) {
                if (pad_r(0) && !pad_l(0)) {
                    r_held = 1;
                    l_held = 0;
                } else if (!pad_r(0) && pad_l(0)) {
                    r_held = 0;
                    l_held = 1;
                } else if (pad_r(0) && pad_l(0)) {
                    if (l_held == 1) {
                        r_held = 2;
                        l_held = 0;
                    } else if (r_held == 1) {
                        r_held = 0;
                        l_held = 2;
                    } else if (r_held == 0 && l_held == 0) {
                        if (player.flags & OBJ_FLIP)
                            r_held = 2;
                        else
                            l_held = 2;
                    }
                } else {
                    r_held = 0;
                    l_held = 0;
                }
                if (!(player_abilities[1] & SIDES_SWAPPED)) {
                    if (r_held)
                        player_on_r();
                    else if (l_held)
                        player_on_l();
                } else {
                    if (r_held)
                        player_on_l();
                    else if (l_held)
                        player_on_r();
                }
            } else if (r_held || l_held) {
                r_held = 0;
                l_held = 0;
            }
            if (JUMP_HELD())
                player_on_jump_button();
            if (FIST_HELD())
                player_on_fist_button();
            if (ACTION_HELD())
                player_on_action_button();
            if (THIRD_HELD())
                player_on_third_button();
            if (player_fist.charging) {
                if (player.step == FIST_WOUND_UP)
                    fist_charge_more();
                if (!FIST_HELD())
                    fist_launch();
            }
            if (player.state == PLAYER_SWINGING)
                player_update_swing();
            else if (player.state == PLAYER_IN_AIR)
                player_update_air();
            else if (!JUMP_HELD())
                jump_button_phase = 1;
            if (!r_held && !l_held)
                player_handle_directions();
        }

        if (player_abilities[1] & SIDES_SWAPPED) {
            /* The lights sit on top of sprite part 5 (one on layer 3 and one on layer 1). */
            object_part_box(&player, 5, &x, &y, &w, &h);
            player_follower_first->x = player_follower_second->x = x + (w >> 1) - player_follower_second->offset_x;
            player_follower_first->y = player_follower_second->y = y - player_follower_second->own_5E[0];
            player_follower_first->flags |= OBJ_ALIVE;
            player_follower_first->flags |= OBJ_ACTIVE;
            player_follower_first->layer = 3;
            player_follower_second->flags |= OBJ_ALIVE;
            player_follower_second->flags |= OBJ_ACTIVE;
            player_follower_second->layer = 1;
        } else if (player_abilities[1] & FORCED_WALK) {
            if ((player_abilities[1] & FORCED_WALK) == FORCED_WALK_BEGIN) {
                player_abilities[1] = (player_abilities[1] & ~FORCED_WALK) | (CAN_RUN | FORCED_WALK_MIDDLE);
                sparkle_show_at_object(&player);
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_RUN);
            } else if (!((player.state == PLAYER_WALKING && (player.step == WALK_RUN || player.step == WALK_LAND_ROLL))
                         || player.state == PLAYER_IN_AIR)) {
                /* only a jump may interrupt it */
                player_abilities[1] |= CAN_RUN;
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_RUN);
            } else {
                /* Both bits set mark its last level, where it ends on the ground. */
                if ((player_abilities[1] & FORCED_WALK) == FORCED_WALK && player.state != PLAYER_IN_AIR)
                    player_abilities[1] &= ~FORCED_WALK;
            }
        }

        if (player.link != -1)
            player_follow_platform();
        player_slip_while_climbing();
        if (player_blocked_by_object()) {
            if (player.state == PLAYER_SWINGING)
                player_leave_swing();
            player.speed_x = 0;
            player_fine_speed_x = 0;
            player.script_arg = 0;
        }
        if (roped_slab_id != -1)
            player_pushed_down_by_object();
        player_update_slide_step();
        player_check_wall();

        if (player.speed_y > 0)
            player_move_down();
        else if (player.speed_y < 0)
            player_move_up();
        if (player.speed_x < 0)
            player_move_left();
        else if (player.speed_x > 0)
            player_move_right();

        /* the swing sets its own frames */
        if (player.flags & OBJ_ALIVE && player.state != PLAYER_SWINGING) {
            object_animate(&player);
            player_update_slide_anim();
        }
        if (!world_exit_requested && !level_change_requested) {
            object_hit_box(&player, &player_box_x, &player_box_y, &player_box_w, &player_box_h);
            player_check_object_hits();
        }
        if (level_ending)
            player_end_level_move();
    }
    player_record_frame();
}

/* On the Moskito. The screen scrolls by itself, and leaving it costs all hit points. */
void player_update_flying(void) {
    s16 feet_x;
    s16 feet_y;

    scroll_dy = 0;
    scroll_dx = 0;
    if (CALLED_AS(u8 (*)(), player_check_bounds_and_death)()) {
        player.counts[0]++;
        if (player.counts[0] > 3)
            player.counts[0] = 0;
        feet_x = player.x + player.offset_x;
        feet_y = player.y + player.offset_y;
        player.own_40 = (feet_x >> 4) + (feet_y >> 4) * level_map.w;
        if (player.screen_x + player.offset_x + 30 < 0 || player.screen_y + player.offset_y + 20 < 0
            || player.screen_x > 290 || player.screen_y > 200) {
            player.hit_points = 0;
            player_lose_hit_point();
        }
        if (player.timer == -1 && OBJECT_STEP(&player).flags & STEP_VULNERABLE && player_touches_hurting_tile())
            player_take_hit(1, 0);
        direction_inputs = 0;
        object_update_screen_pos(&player);
        if (player.link == -1)
            object_read_ground(&player);
        if (player.state != PLAYER_SPECIAL && !(player.state == PLAYER_FLYING && player.step == FLY_LEVEL_DONE)) {
            if (FIST_HELD() && player.step != 4 && player.step != FLY_SPEED_UP && player.step != FLY_HIT
                && player.step != FLY_FAST && player.step != FLY_SLOW_DOWN)
                player_on_fist_button();
            if (ACTION_HELD())
                player_on_action_button();
            if (THIRD_HELD())
                player_on_third_button();
            if (player_fist.charging) {
                if (player.step == FIST_WOUND_UP)
                    fist_charge_more();
                if (!FIST_HELD())
                    fist_launch();
            }
            if (pad_right(0))
                player_on_left_right(1);
            if (pad_left(0))
                player_on_left_right(0);
            if (pad_down(0)) {
                player_on_down();
                direction_inputs++;
            }
            if (pad_up(0)) {
                player_on_up();
                direction_inputs++;
            }
            if (!direction_inputs)
                player_on_no_direction();
            if (player.screen_x < -20 && player.speed_x < 0)
                player.speed_x = 0;
            if (player.screen_x > 210 && player.speed_x > 0)
                player.speed_x = 0;
            if (player.screen_y <= 2 && player.speed_y < 0)
                player.speed_y = 0;
            if (player.screen_y + player.offset_y > 214 && player.speed_y > 0)
                player.speed_y = 0;
        }
        if (player.speed_y > 0)
            player_move_down();
        else if (player.speed_y < 0)
            player_move_up();
        if (player.speed_x < 0)
            player_move_left();
        else if (player.speed_x > 0)
            player_move_right();
        if (player.flags & OBJ_ALIVE)
            object_animate(&player);
        object_hit_box(&player, &player_box_x, &player_box_y, &player_box_w, &player_box_h);
        player_check_object_hits();
    }
}

void player_update_free_move(void) {
    scroll_dx = 0;
    scroll_dy = 0;
    player.speed_x = 0;
    player.speed_y = 0;
    if (pad_right(0))
        player.speed_x += free_move_speed;
    else if (pad_left(0))
        player.speed_x -= free_move_speed;
    if (pad_down(0))
        player.speed_y += free_move_speed >> 1;
    else if (pad_up(0))
        player.speed_y -= free_move_speed >> 1;
    if (player.speed_y > 0)
        player_move_down();
    else if (player.speed_y < 0)
        player_move_up();
    object_update_screen_pos(&player);
    if (player.speed_x < 0)
        player_move_left();
    else if (player.speed_x > 0)
        player_move_right();
    scroll_dx = player.speed_x;
    scroll_dy = player.speed_y;
}
