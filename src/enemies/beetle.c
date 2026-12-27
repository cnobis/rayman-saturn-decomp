/* The beetle patrols the ground, leaps to the ceiling at a turn mark and throws icicles from up there. On the ground it
   only ducks from the fist. */
#include "common.h"
#include "arithmetic.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

/* Steps in STATE_AT_REST (on the ground and on the ceiling) */
enum {
    BEETLE_PAUSE = 11,
    BEETLE_HANG_FIRST = 12, /* looks the same as BEETLE_HANG */
    BEETLE_HANG = 13,
    BEETLE_HIT = 14,
    BEETLE_HANG_HIT = 17,
    BEETLE_DIE = 18,
    BEETLE_HANG_DIE = 19,
    BEETLE_THROW = 20,
    BEETLE_CROUCH = 21,     /* before the leap */
    BEETLE_HANG_STILL = 23, /* after a throw or a hit */
    BEETLE_TURN = 24,
    BEETLE_DUCK = 25,
    BEETLE_STAY_LOW = 26,
    BEETLE_RISE = 27,
    BEETLE_LET_GO = 28,
    BEETLE_LAND = 29,
    BEETLE_TURNED = 30
};

#define BEETLE_WALK 2 /* in STATE_WALKING */

/* Steps in STATE_IN_AIR */
enum {
    BEETLE_LEAP = 1,        /* three steps up to the ceiling */
    BEETLE_LEAP_2 = 2,
    BEETLE_LEAP_3 = 3,
    BEETLE_DROP = 7
};

#define ICICLE_TOP_SPEED 32 /* 1/16 pixel per frame */

/* Step flags that select the hit box */
enum {
    BEETLE_IS_FLAT = 1,
    BEETLE_IS_HANGING = 2
};

/* Set if the player was ducking at the moment of the throw. The icicle then aims at his feet. */
extern u8 icicle_aims_low;

void beetle_hit_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h) {
    u8 flags;

    flags = OBJECT_STEP(o).flags;
    if (flags & BEETLE_IS_HANGING) {
        *x = o->x + 69;
        *y = o->y + 38;
        *w = 21;
        *h = 30;
    } else if (flags & BEETLE_IS_FLAT) {
        *x = o->x + 69;
        *y = o->y + 86;
        *w = 34;
        *h = 10;
    } else {
        *x = o->x + 71;
        *y = o->y + 71;
        *w = 29;
        *h = 19;
    }
}

void beetle_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 probe_dx;
    s16 probe_dy;
    Object *thrown;
    Object *fist;
    s16 fist_x;
    s16 fist_feet;
    s16 fist_top;
    s16 own_x;
    s16 feet;
    s16 top;
    s16 i;
    s16 n;
    u8 at_wall;

    probe_dx = object_probe_dx(o);
    probe_dy = object_probe_dy(o);
    if ((o->state == STATE_AT_REST
         && (o->step == BEETLE_RISE || o->step == BEETLE_TURN || o->step == BEETLE_TURNED || o->step == BEETLE_PAUSE))
        || (o->state == STATE_WALKING && o->step == BEETLE_WALK)) {
        if (player_fist.flying) {
            fist = &level_objects.list[fist_id];
            fist_x = fist->x + fist->offset_x;
            fist_feet = fist->y + fist->offset_y;
            fist_top = fist->own_5E[0] + fist->y;
            own_x = o->x + o->offset_x;
            feet = o->y + o->offset_y + 5;
            top = o->own_5E[0] + o->y - 5;
            if ((fist_feet <= feet || fist_top <= feet) && (fist_feet >= top || fist_top >= top)
                && fist_x <= own_x + 60 && fist_x >= own_x - 60) {
                o->speed_x = 0;
                o->speed_y = 0;
                object_set_state_and_step(o, STATE_AT_REST, BEETLE_DUCK);
            }
        }
    } else if (o->state == STATE_AT_REST && o->step == BEETLE_STAY_LOW && !player_fist.flying)
        object_set_step(o, BEETLE_RISE);
    if (o->state == STATE_WALKING && o->step == BEETLE_WALK) {
        object_speed_from_step(o);
        at_wall = tile_flags[object_find_wall(o, 0)].is_wall;
        if (at_wall) {
            OBJECT_FLAGS(o)->flip ^= 1;
            object_set_state_and_step(o, STATE_AT_REST, BEETLE_TURN);
            object_speed_from_step(o);
        }
        object_follow_ground(o);
    } else if (o->state == STATE_AT_REST)
        at_wall = 0; /* never read */
    if (object_probe_turn_mark(o, probe_dx, probe_dy) && object_point_enters_tile(o, probe_dx, probe_dy)) {
        if (o->state == STATE_WALKING && o->step == BEETLE_WALK) {
            object_set_state_and_step(o, STATE_AT_REST, BEETLE_CROUCH);
            OBJECT_FLAGS(o)->flip ^= 1;
            o->speed_x = 0;
            o->speed_y = 0;
        } else if (o->state == STATE_IN_AIR
                   && (o->step == BEETLE_LEAP_3 || o->step == BEETLE_LEAP || o->step == BEETLE_LEAP_2)) {
            object_set_state_and_step(o, STATE_AT_REST, BEETLE_HANG_FIRST);
            o->speed_x = 0;
            o->speed_y = 0;
        }
    } else if (o->state == STATE_IN_AIR && o->step == BEETLE_LEAP && o->frame == 0) {
        o->speed_x = 0;
        o->speed_y = -10;
    } else if (o->state == STATE_AT_REST && o->step == BEETLE_THROW && o->frame == 27) {
        thrown = level_objects.list;
        n = level_objects.count;
        for (i = 0; i < n; thrown++, i++) {
            if (thrown->type == TYPE_ICICLE && !(thrown->flags & OBJ_ACTIVE)) {
                object_part_box(o, 2, &x, &y, &w, &h);
                OBJECT_FLAGS(thrown)->flip = 0;
                thrown->start_x = thrown->x = x - thrown->offset_x + (w >> 1);
                thrown->start_y = thrown->y = y - thrown->offset_y + (h >> 1);
                thrown->speed_x = 0;
                thrown->speed_y = ICICLE_TOP_SPEED;
                thrown->flags |= OBJ_SCRIPT_ON | OBJ_ACTIVE | OBJ_ALIVE;
                thrown->script_pos = -1;
                thrown->script_arg = 0;
                if (OBJECT_STEP(&player).flags & STEP_LOW)
                    icicle_aims_low = 1;
                else
                    icicle_aims_low = 0;
                icicle_steer_to_player(thrown);
                break;
            }
        }
    }
    if (o->state == STATE_AT_REST
        && (o->step == BEETLE_THROW || o->step == BEETLE_HANG || o->step == BEETLE_HANG_STILL))
        OBJECT_FLAGS(o)->flip = player.x > o->x;
}

/* A hit in a step without a hit animation, such as the leap, costs a point and shows nothing unless it is the last
   one. */
void beetle_take_hit(Object *o) {
    if (--o->hit_points == 0) {
        /* BEETLE_LET_GO belongs to STATE_AT_REST, so this comparison never matches. */
        if ((o->state == STATE_AT_REST
             && (o->step == BEETLE_HANG_FIRST || o->step == BEETLE_HANG || o->step == BEETLE_HANG_STILL
                 || o->step == BEETLE_THROW))
            || (o->state == STATE_IN_AIR
                && (o->step == BEETLE_LEAP_2 || o->step == BEETLE_LEAP_3 || o->step == BEETLE_LET_GO
                    || o->step == BEETLE_DROP))) {
            object_set_state_and_step(o, STATE_AT_REST, BEETLE_HANG_DIE);
        } else {
            object_set_state_and_step(o, STATE_AT_REST, BEETLE_DIE);
        }
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
    } else if ((o->state == STATE_WALKING && o->step == BEETLE_WALK)
               || (o->state == STATE_AT_REST
                   && (o->step == BEETLE_PAUSE || o->step == BEETLE_LAND || o->step == BEETLE_DUCK
                       || o->step == BEETLE_STAY_LOW || o->step == BEETLE_RISE || o->step == BEETLE_TURN
                       || o->step == BEETLE_TURNED))) {
        object_set_state_and_step(o, STATE_AT_REST, BEETLE_HIT);
        o->speed_x = o->speed_y = 0;
    } else if (o->state == STATE_AT_REST
               && (o->step == BEETLE_HANG_FIRST || o->step == BEETLE_HANG || o->step == BEETLE_HANG_STILL
                   || o->step == BEETLE_THROW)) {
        if (o->x < player.x)
            o->flags |= OBJ_FLIP;
        else
            o->flags &= ~OBJ_FLIP;
        object_set_state_and_step(o, STATE_AT_REST, BEETLE_HANG_HIT);
    }
}

void beetle_notice_player(Object *o) {
    s32 flip;

    if (o->state == STATE_AT_REST && (o->step == BEETLE_HANG_FIRST || o->step == BEETLE_HANG)) {
        object_set_step(o, BEETLE_THROW);
        return;
    }
    if (!((o->state == STATE_AT_REST && (o->step == BEETLE_PAUSE || o->step == BEETLE_TURNED))
          || (o->state == STATE_WALKING && o->step == BEETLE_WALK)))
        return;
    flip = OBJECT_FLAGS(o)->flip;
    if (player.x > o->x) {
        if (flip == 1)
            return;
    } else if (flip == 0)
        return;
    OBJECT_FLAGS(o)->flip = player.x > o->x;
    o->speed_x = 0;
    o->speed_y = 0;
    object_set_state_and_step(o, STATE_AT_REST, BEETLE_TURN);
}

/* Homes in on the player while he is ahead and below. Each speed changes by 1 per frame. Past him the icicle doubles
   its speeds up to the maximum. COMMAND_GO_RIGHT turns the steering off.

   OBJ_FLIP is reversed here. It is set while the icicle flies left. */
void icicle_steer_to_player(Object *o) {
    s16 to_x;
    s16 to_y;
    s16 distance;
    s16 speed;
    s32 run;

    if (o->command != COMMAND_GO_RIGHT) {
        to_x = player.x + player.offset_x - (o->x + o->offset_x);
        if (icicle_aims_low)
            to_y = player.y + player.offset_y - (o->y + o->offset_y);
        else
            to_y = player.y + (player.offset_y >> 1) - (o->y + o->offset_y);
        distance = ABS(to_x) + ABS(to_y);
        if (player.y + player.offset_y > o->y + (o->offset_y - o->own_5E[0])
            && ((player.x + player.offset_x > o->x + o->offset_x && !(o->flags & OBJ_FLIP))
                || (player.x + player.offset_x < o->x + o->offset_x && o->flags & OBJ_FLIP))) {
            if (distance > 0) {
                to_x = signed_shift_left(to_x, 5) / distance;
                to_y = signed_shift_left(to_y, 5) / distance;
            }
            o->speed_y = MAX(MIN(o->speed_y + SIGN(to_y - o->speed_y), ICICLE_TOP_SPEED), 0);
            /* In horizontal flight it can only accelerate the way it faces. */
            if (o->speed_y != 0)
                o->speed_x = MAX(MIN(o->speed_x + SIGN(to_x - o->speed_x), ICICLE_TOP_SPEED), -ICICLE_TOP_SPEED);
            else if (o->flags & OBJ_FLIP)
                o->speed_x = MAX(MIN(o->speed_x - (to_x > o->speed_x), ICICLE_TOP_SPEED), -ICICLE_TOP_SPEED);
            else
                o->speed_x = MAX(MIN(o->speed_x + (to_x < o->speed_x), ICICLE_TOP_SPEED), -ICICLE_TOP_SPEED);
        } else {
            o->speed_x = MAX(MIN(o->speed_x * 2, ICICLE_TOP_SPEED), -ICICLE_TOP_SPEED);
            o->speed_y = MIN(o->speed_y * 2, ICICLE_TOP_SPEED);
        }
    } else if (player.x + player.offset_x > o->x + o->offset_x)
        o->flags &= ~OBJ_FLIP;
    else if (player.x + player.offset_x < o->x + o->offset_x)
        o->flags |= OBJ_FLIP;
    if (o->speed_x == 0 && o->speed_y == 0)
        o->speed_x = o->flags & OBJ_FLIP ? -1 : 1;
    /* Frame 0 points straight down, then come 11 and 10, and 9 is nearly horizontal. */
    speed = ABS(o->speed_x);
    if (speed * 3 < o->speed_y)
        o->frame = 0;
    else if (speed * 4 < o->speed_y * 3)
        o->frame = 0;
    else if ((run = speed * 3) < o->speed_y * 4)
        o->frame = 11;
    else if ((run = speed) < o->speed_y * 3)
        o->frame = 10;
    else
        o->frame = 9;
    if (o->speed_x > 0 && o->flags & OBJ_FLIP)
        o->flags &= ~OBJ_FLIP;
    else if (o->speed_x < 0 && !(o->flags & OBJ_FLIP))
        o->flags |= OBJ_FLIP;
}
