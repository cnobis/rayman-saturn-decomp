#include "common.h"
#include "effects.h"
#include "game.h"
#include "last_fight.h"
#include "level.h"
#include "player.h"
#include "progress.h"
#include "sound.h"
#include "sounds.h"

#define TILE_AT(x, y) CALLED_AS(s32 (*)(s16, s16), tile_at)(x, y)

/* Runs before each world. */
void player_leave_pan_mode(void) {
    last_fight_phase = 0;
    if (player_rides_pan == 1) {
        player_abilities_restore();
        player_rides_pan = 0;
    }
}

void player_show_hard_landing(void) {
    Object *burst;

    if (hard_landing_off == 0) {
        burst = (Object *)object_show_burst(&player);
        if (burst) {
            object_set_state_and_step(burst, 0, 1);
            object_update_screen_pos(burst);
        }
    }
}

/* One of the three tiles must be climbable. Otherwise tile_x is uninitialized. */
void player_align_climb(void) {
    s16 tile_x;

    if (climb_tile == TILE_CLIMB)
        tile_x = (player.x + player.offset_x) & ~15;
    else if (climb_tile_left == TILE_CLIMB) {
        tile_x = (player.x + player.offset_x - 15) & ~15;
        climb_tile = climb_tile_left;
    } else if (climb_tile_right == TILE_CLIMB) {
        tile_x = (player.x + player.offset_x + 15) & ~15;
        climb_tile = climb_tile_right;
    }
    player.x = tile_x - (s16)(player.offset_x - 8);
}

/* The hands are 22 pixels below the top of the body. speed_y is added to get the tile he will be at after the move. For
   the small player the point moves halfway to his feet, which are about 80 pixels below y. */
void player_read_climb_tiles(Object *o) {
    s16 x;
    s16 y;
    u8 dy;

    x = o->x + o->offset_x;
    dy = o->own_5E[0] + 22 + o->speed_y;
    if (player_abilities[1] & IS_SMALL)
        dy = 80 - ((80 - dy) >> 1);
    y = o->y + dy;
    climb_tile = TILE_AT(x, y);
    if (climb_tile != TILE_CLIMB) {
        climb_tile_left = TILE_AT(x - 8, y);
        climb_tile_right = TILE_AT(x + 8, y);
    } else {
        climb_tile_right = TILE_BLOCK;
        climb_tile_left = TILE_BLOCK;
    }
}

/* Also called by object_leave_ground when the ground ends. Nothing is grabbed in the first ten frames after a jump, nor
   while own_6B runs after he has let go. */
void player_try_climb(void) {
    s16 speed_y;

    if (player.state != PLAYER_IN_AIR || player.own_6B == 0) {
        if (air_frames > 10) {
            /* undo the look-ahead of player_read_climb_tiles */
            speed_y = player.speed_y;
            player.speed_y = 0;
            player_read_climb_tiles(&player);
            player.speed_y = speed_y;
            if ((climb_tile == TILE_CLIMB || climb_tile_left == TILE_CLIMB || climb_tile_right == TILE_CLIMB)
                && !(player_abilities[1] & FORCED_WALK)) {
                if (player.state == PLAYER_IN_AIR && player.step == AIR_HIT)
                    player.timer = 90;
                player_align_climb();
                object_set_state_and_step(&player, PLAYER_CLIMBING, CLIMB_REST);
                player.speed_y = 0;
                player.speed_x = 0;
                player.own_3E = 0;
                player_fine_speed_x = 0;
                object_play_sound(SOUND_CLIMB_BEGINS, -1);
            }
        }
    } else {
        player.own_6B--;
    }
}
