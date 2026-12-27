/* Water and a fall off the map are handled in player_check_bounds_and_death: the player goes into a step of dying,
   death_countdown runs out and a life is taken. Losing the last hit point sets player_mode to MODE_DYING, and
   player_update_dying then replaces the normal update. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "progress.h"

void fist_take_back_if_flying(void) {
    Object *fist;

    if (player_fist.flying) {
        fist = &level_objects.list[fist_id];
        sparkle_show_at_object(fist);
        fist_take_back(fist);
    }
}

/* A burst of walkers comes out of the object, which is always the player. A death in water, on TILE_KILLS or with
   IS_UNHURT set has none. */
void player_lose_life(Object *object) {
    player_counters.lives--;
    player_counters.ting_count = 0;
    player_abilities[0] &= ~CAN_SUPER_HELICOPTER;
    if (died_in_water == 0) {
        if (player.state != PLAYER_SPECIAL || player.step != MOVE_DIE_SHRINK) {
            if (!(player_abilities[1] & IS_UNHURT)) {
                walker_burst_requested = 5;
                walker_burst_object = object;
                player_life_lost = 1;
            }
        }
    }
    fist_take_back_if_flying();
}

/* With death_countdown at 1 the life is taken when the animation of MOVE_DIE ends. */
void player_start_water_death(void) {
    object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_DIE);
    player.frame = 0;
    player.speed_y = 0;
    player.speed_x = 0;
    player_fine_speed_x = 0;
    if (player_rides_pan)
        player.x -= scroll_dx;
    scroll_dx = 0;
    death_countdown = 1;
    player.timer = 120;
    died_in_water = 1;
    object_show_splash(&player);
    fist_take_back_if_flying();
}

/* Returns whether the rest of the player's frame should run. */
s32 player_check_bounds_and_death(void) {
    s32 screen_y;

    /* Off the screen. The top is open while the screen scrolls by itself. Assigning screen_y outside the condition
       compiles differently. */
    if (player.x < camera_x - player.offset_x + 10
        || ((screen_y = player.screen_y) + player.offset_y < -20 && forced_scroll_y == -1)
        || player.x > camera_x + SCREEN_WIDTH - player.offset_x - 10 || screen_y > 204) {
        player.hit_points = 0;
        player_take_hit(1, 0);
    } else {
        if (!(player.state == PLAYER_IN_AIR && player.step == AIR_DIE)
            && !(player.state == PLAYER_SPECIAL && player.step == MOVE_DIE) && player.flags & OBJ_ALIVE) {
            if (player.tile == TILE_WATER && player.link == -1 && player.state != PLAYER_FLYING) {
                player_start_water_death();
            } else if (player.y + player.offset_y > (level_map_height + 1) << 4) {
                object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_DIE);
                if (player.speed_y < 0)
                    player.speed_y = 0;
            }
        }
        /* AIR_DIE counts on every frame, the others only on the last one of their animation. */
        if ((player.state == PLAYER_IN_AIR && player.step == AIR_DIE)
            || (player.state == PLAYER_SPECIAL
                && (player.step == MOVE_DIE || player.step == MOVE_DIE_SHRINK || player.step == MOVE_DIE_COLLAPSE)
                && OBJECT_ANIM_ENDS(&player))) {
            if (--death_countdown == 0 && game_over == 0) {
                player.hit_points = 2;
                if (player.flags & OBJ_ACTIVE) {
                    player.flags &= ~OBJ_ACTIVE;
                    player.flags &= ~OBJ_ALIVE;
                    death_countdown = DEATH_COUNTDOWN_IDLE;
                    player_lose_life(&player);
                    if (player_counters.lives < 0) {
                        game_over = 1;
                        player_counters.lives = 0;
                        player.hit_points = 0;
                    }
                }
                player_counters.max_hit_points = player.hit_points;
                player.timer = 90;
            } else {
                player.link = -1;
            }
        }
    }
    return (player.flags & (OBJ_ACTIVE | OBJ_ALIVE)) == (OBJ_ACTIVE | OBJ_ALIVE) && player_mode != MODE_DYING
           && player_mode != MODE_DYING_IN_FLIGHT;
}

/* He is safe for two seconds after a hit. Lying under a block it is one second, since he cannot be knocked away
   there. */
void player_lose_hit_point(void) {
    player_take_pending_gains();
    player.hit_points--;
    if (player.timer == -1) {
        if (OBJECT_STEP(&player).flags & STEP_LOW && tile_flags[(u8)object_find_block_above(&player, 2)].is_block)
            player.timer = 60;
        else
            player.timer = 120;
    }
    if (player.hit_points == NO_HIT_POINTS_LEFT) {
        if (player_mode == MODE_FLYING)
            player_mode = MODE_DYING_IN_FLIGHT;
        else
            player_mode = MODE_DYING;
        air_frames = 0;
    }
}
