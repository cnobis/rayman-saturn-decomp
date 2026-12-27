#include "common.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "mr_sax.h"
#include "mr_skops.h"
#include "object_types.h"
#include "player.h"
#include "sound.h"
#include "viking.h"

/* The type is the third byte of a map cell. */
#define TILE_IN_CELL(cell) level_map.map[(cell) * 4 + 2]

extern s16 D_060A5C16; /* never read */

s16 player_touches_hurting_tile(void) {
    s16 found;
    s32 cell;
    s32 above;
    s32 above2;
    s32 above3;
    s32 left;
    s32 right;

    found = 0;
    if (player.y + player.offset_y < level_map.h << 4) {
        cell = player.own_40;
        if (player.link == -1)
            found = TILE_IN_CELL(cell) == TILE_HURTS;
        if (!found) {
            above = cell - level_map.w;
            found = TILE_IN_CELL(above) == TILE_HURTS;
            if (!found) {
                right = above + 1;
                left = above - 1;
                if (player.state != PLAYER_IN_AIR || player.speed_x)
                    found = TILE_IN_CELL(left) == TILE_HURTS || TILE_IN_CELL(right) == TILE_HURTS;
                if (!found && !(player_abilities[1] & IS_SMALL) && !(OBJECT_STEP(&player).flags & STEP_LOW)) {
                    above2 = above - level_map.w;
                    above3 = above2 - level_map.w;
                    /* Above the map, the top row counts. */
                    while (above3 < 0)
                        above3 += level_map.w;
                    while (above2 < 0)
                        above2 += level_map.w;
                    found = TILE_IN_CELL(above3) == TILE_HURTS || TILE_IN_CELL(above2) == TILE_HURTS;
                }
            }
        }
    }
    return found;
}

/* TILE_PLUNGE drops him into an abyss and locks the camera vertically. With IS_UNHURT set he dies on any ground. */
void player_check_special_tile(void) {
    s32 tile;

    if (player.y + player.offset_y < level_map.h << 4) {
        tile = TILE_IN_CELL(player.own_40);
        if (tile == TILE_KILLS) {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_DIE_SHRINK);
            death_countdown = 1;
            player.speed_y = 0;
            player.speed_x = 0;
            player.y += 5;
            sound_stop_all();
        } else if (player.tile_above == TILE_KILLS) {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_DIE_SHRINK);
            death_countdown = 1;
            player.speed_y = 0;
            player.speed_x = 0;
            sound_stop_all();
        } else if (tile == TILE_PLUNGE) {
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_PLUNGE);
            arena_y_min = arena_y_max = camera_y;
        } else if ((player_abilities[1] & IS_UNHURT) && tile_flags[tile].is_ground
                   && (player.state != PLAYER_SPECIAL || player.step != MOVE_DIE_COLLAPSE)) {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_DIE_COLLAPSE);
            death_countdown = 1;
            player.speed_y = 0;
            player.speed_x = 0;
        }
    }
}

/* player_check_object_hits calls this when a hammer clown has set own_69. */
void player_sit_dazed(void) {
    object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_SIT_DAZED);
    player.speed_x = player.speed_y = 0;
    player.own_69 = 0;
}

/* by is 0 if a tile did it. With lose_point he is also lifted out of the water. */
void player_take_hit(u8 lose_point, Object *by) {
    s16 x; /* a position, later the strength of the knockback */
    s16 dir;
    s32 diff;

    if (lose_point) {
        player_lose_hit_point();
        x = player.x + player.offset_x;
        while (CALLED_AS(s16 (*)(s16, s16), tile_at)(x, player.y + player.offset_y) == TILE_WATER)
            player.y--;
        player.tile = TILE_EMPTY;
    }
    if (player.state == PLAYER_FLYING) {
        object_set_state_and_step(&player, PLAYER_FLYING, FLY_HIT);
        player.speed_y = 0;
        player.speed_x = 0;
        player_fist.charging = 0;
        return;
    }
    if (!(player.flags & OBJ_ALIVE))
        return;
    if (player.state == PLAYER_SPECIAL
        && (player.step == MOVE_DIE || player.step == MOVE_DIE_SHRINK || player.step == MOVE_DIE_COLLAPSE))
        return;
    if (player.state == PLAYER_IN_AIR && player.step == AIR_PLUNGE)
        return;
    if ((OBJECT_STEP(&player).flags & STEP_LOW) && tile_flags[(u8)object_find_block_above(&player, 2)].is_block)
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_HIT_LYING);
    else
        object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_HIT);
    D_060A5C16 = 0;
    if (by == 0 && (player.state != PLAYER_STANDING || player.step != STAND_HIT_LYING)) {
        /* thrown backward */
        if (player.flags & OBJ_FLIP)
            player.speed_x = -2;
        else
            player.speed_x = 2;
        player.speed_y = -3;
    } else if (player.state != PLAYER_STANDING || player.step != STAND_HIT_LYING) {
        /* dir is 1 for right and -1 for left. */
        if (by->type == TYPE_MR_SAX_CHASING)
            dir = mr_sax_chasing_hit_direction();
        else if (by->type == TYPE_MR_SKOPS)
            dir = mr_skops_hit_direction();
        else if (by->type == TYPE_MR_STONE_WALKING)
            dir = 1;
        else if (by->type == TYPE_MR_STONE_JUMPING)
            dir = -1;
        else if (by->type == TYPE_MIMIC_INSECT)
            dir = (by->flags & OBJ_FLIP) ? 1 : -1;
        else if (by->type == TYPE_SPIKED_BALL_JUGGLER)
            dir = spiked_ball_juggler_push_side(by);
        else if (by->type == TYPE_VIKING)
            dir = CALLED_AS(s16 (*)(), viking_hit_player)(by);
        else if (by->type == TYPE_TRAIL_FLAME)
            dir = 1;
        else if (by->type == TYPE_TRAIL_FLAME_2)
            dir = -1;
        else {
            /* Thrown the way the object moves relative to him, or backward if it does not. */
            diff = by->speed_x - player.speed_x;
            dir = diff < 0 ? -1 : diff > 0;
            if (dir == 0)
                dir = player.flags & OBJ_FLIP ? -1 : 1;
        }
        if (type_flags[by->type].throws_back_harder)
            x = 5;
        else if (by->type == TYPE_MR_SAX_CHASING)
            x = 4;
        else
            x = 2;
        if (dir == 1)
            player.speed_x = x;
        else if (dir == -1)
            player.speed_x = -x;
        player.speed_y = -x - 1;
    }
    was_hit_in_air = 1;
    air_frames = 0;
    air_move_timer = -1;
    player.counts[0] = 0;
    player.counts[1] = 0;
    player.link = -1;
    player_fist.charging = 0;
    player_fine_speed_x = 0;
    player.script_arg = 0;
    if (player_abilities[0] & CAN_SUPER_HELICOPTER)
        jump_button_phase = 1;
    player_set_air_speeds(0);
}
