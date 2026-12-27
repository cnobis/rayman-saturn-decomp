/* The state of the swing is in the ring object: own_3A is the angle, own_38 the radius in pixels, own_3E the direction
   of the angle (1 or -1) and own_6B the frames left to rest at a turning point.

   An angle has 512 units to a turn. 256 is straight below the ring, 128 level with it on the left, 384 on the right.
   The swing turns back at those two. */
#include "common.h"
#include "arithmetic.h"
#include "effects.h"
#include "level.h"
#include "player.h"
#include "sound.h"
#include "sounds.h"

enum {
    SWING_LEFT_END = 128,
    SWING_MIDDLE = 256,
    SWING_RIGHT_END = 384
};

/* One frame for 8 units of the angle, in reverse order if he is flipped. */
s16 player_swing_frame(s16 angle) {
    s16 frame;
    s16 slot;
    s16 mirrored;

    if (angle == 0)
        angle++;
    slot = (angle - 1) >> 3;
    if (slot <= 31) {
        if (!(player.flags & OBJ_FLIP)) {
            frame = slot + 31;
        } else {
            mirrored = ABS(32 - slot);
            frame = mirrored;
        }
    } else {
        if (!(player.flags & OBJ_FLIP)) {
            frame = slot - 31;
        } else {
            mirrored = ABS(95 - slot);
            frame = mirrored;
        }
    }
    return frame;
}

/* offset is in bytes. Indexing the table as an array compiles differently. */
#define COSINE_AT(offset) *(s16 *)((u8 *)cosine_table + (offset))

/* Both results are scaled to 512. The table has the cosines of half a turn. */
void swing_direction(s16 angle, s16 *minus_sine, s16 *cosine) {
    if (angle <= 256) {
        *cosine = COSINE_AT(angle + angle);
        if (angle <= 127)
            *minus_sine = COSINE_AT(angle + angle + 256);
        else
            *minus_sine = -COSINE_AT(angle + angle - 256);
    } else {
        s32 mirrored = 512 - angle;

        *cosine = COSINE_AT(mirrored + mirrored);
        if (angle > 384)
            *minus_sine = COSINE_AT(angle + angle - 768);
        else
            *minus_sine = -COSINE_AT(angle + angle - 256);
    }
}

void player_enter_swing(void) {
    if (player.state == PLAYER_IN_AIR && player.step == AIR_HIT)
        player.timer = 90;
    object_set_state_and_step(&player, PLAYER_SWINGING, SWING_GRAB);
    object_play_sound(SOUND_NONE, -1);
    player.own_3E = 0;
    player.counts[0] = 0;
    player.counts[1] = 0;
    player.link = -1;
    player_fine_speed_x = 0;
    jump_button_phase = 1;
    player.speed_y = 0;
}

/* He falls until the line is taut at about 67 pixels, and the swing starts there. */
void player_begin_swing(Object *pivot) {
    s16 minus_sine;
    s16 cosine;
    s16 dx;
    s16 dy;
    s16 angle;
    s32 distance;
    u32 radius;
    u32 radius_by_x;
    u32 radius_by_y;
    u32 distance_squared;

    dx = player.x + player.offset_x - pivot->x - pivot->offset_x;
    dy = player.y + player.offset_y - pivot->y - pivot->offset_y;
    distance_squared = dx * dx + dy * dy;
    if (player.step != SWING_GRAB)
        return;
    if (distance_squared > 4512) {
        object_set_step(&player, SWING_TURN);
        pivot->own_6B = 0;
        player.speed_x = player.speed_y = 0;
        player_fine_speed_x = 0;
        angle = object_angle_to_player(pivot);
        pivot->own_3A = angle;
        if (angle > SWING_MIDDLE || (angle == SWING_MIDDLE && !(player.flags & OBJ_FLIP)))
            pivot->own_3E = -1;
        else
            pivot->own_3E = 1;
        /* The radius is the average of what dx and dy give. Close to an axis one divisor is too small, and the distance
           along that axis is used instead. */
        swing_direction(angle, &minus_sine, &cosine);
        if (ABS(cosine) > 2 && ABS(minus_sine) > 2) {
            radius_by_x = ABS(dx * 512 / minus_sine);
            radius_by_y = ABS(dy * 512 / cosine);
            radius = (radius_by_x + radius_by_y) >> 1;
        } else {
            distance = ABS(cosine) > 2 ? dy : dx;
            if (distance < 0)
                distance = -distance;
            radius = distance;
        }
        pivot->own_38 = radius;
    } else {
        /* The ring's own speed is subtracted because player_update_swing adds it again. */
        player.speed_x = 0;
        player.counts[0]++;
        player.speed_y -= pivot->speed_y;
        if (player.counts[0] > 2) {
            player.speed_y++;
            player.counts[0] = 0;
        }
    }
}

void player_update_swing(void) {
    Object *pivot;
    Step **states;
    s16 angle;
    s16 minus_sine;
    s16 cosine;
    s16 right_end;
    s16 left_end;
    s32 middle;
    s32 offset;
    s16 value;
    s16 turn;
    s16 old_x;
    s16 old_y;
    s16 new_x;
    s16 new_y;

    states = player.states;
    pivot = &level_objects.list[swing_pivot_id];
    angle = pivot->own_3A;
    if (player.step == SWING_GRAB) {
        player_begin_swing(pivot);
    } else if (player.step == SWING_TURN) {
        if (pivot->own_6B == 0) {
            /* settles between 95 and 100 pixels */
            if (pivot->own_38 > 100)
                pivot->own_38 -= 2;
            else if (pivot->own_38 <= 94)
                pivot->own_38++;
            swing_direction(angle, &minus_sine, &cosine);
            /* rests 5 frames when it arrives at an end */
            left_end = SWING_LEFT_END;
            right_end = SWING_RIGHT_END;
            if (angle >= right_end) {
                if (pivot->own_3E > 0)
                    pivot->own_6B = 5;
                pivot->own_3E = -1;
            } else if (angle <= left_end) {
                if (pivot->own_3E < 0)
                    pivot->own_6B = 5;
                pivot->own_3E = 1;
            }
            /* 5 units per frame at the bottom and 1 at the ends (follows a cosine) */
            middle = SWING_MIDDLE;
            if (angle <= middle)
                offset = -((middle - angle) * 128) / (middle - left_end);
            else
                offset = (angle - middle) * 128 / (middle - right_end);
            value = offset + middle;
            value = cosine_table[SWING_MIDDLE - value];
            turn = (ABS(value) >> 7) + 1;
            if (pivot->own_3E < 0)
                turn = -turn;
            pivot->own_3A += turn;
            /* The direction is the one before this turn, so the position lags a frame behind. */
            old_x = player.x;
            old_y = player.y;
            new_x = pivot->x + pivot->offset_x + (pivot->own_38 * minus_sine >> 9) - player.offset_x;
            new_y = pivot->y + pivot->offset_y - (pivot->own_38 * cosine >> 9) - player.offset_y;
            player.speed_x = new_x - old_x;
            player.speed_y = new_y - old_y;
        } else {
            pivot->own_6B--;
            player.speed_x = 0;
            player.speed_y = 0;
            player_fine_speed_x = 0;
        }
    }
    player.anim = states[player.state][player.step].anim;
    player.frame = player_swing_frame(angle);
    player.speed_x += pivot->speed_x;
    player.speed_y += pivot->speed_y;
    /* landing needs ground below and on the side he faces */
    if (tile_flags[player.tile].is_ground
        && ((!(player.flags & OBJ_FLIP) && tile_flags[player.tile_left].is_ground)
            || ((player.flags & OBJ_FLIP) && tile_flags[player.tile_right].is_ground))
        && (player.speed_y > 0 || pivot->speed_y > 0)) {
        object_put_on_ground(&player);
        player.y += player.speed_y;
        player.speed_y = 0;
        player.own_6B = 0;
        air_move_timer = -1;
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND);
        object_play_sound(SOUND_LANDING, -1);
        player.own_3E = -1;
        return;
    }
    if (tile_flags[player.tile_right].is_block || tile_flags[player.tile_left].is_block)
        player_leave_swing();
}

/* He falls facing the ring. */
void player_leave_swing(void) {
    Object *pivot = &level_objects.list[swing_pivot_id];

    ((ObjectFlagsAt *)&player)->flip = pivot->own_3A <= 255;
    object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_FALL);
    player.speed_y = 0;
    player.counts[0] = 0;
    player.counts[1] = 0;
    air_move_timer = -1;
    player.own_3E = -1;
    player.x -= player.speed_x;
}
