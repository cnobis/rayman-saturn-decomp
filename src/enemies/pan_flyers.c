/* Flyers that dive at the player with a pan. The four types are left and right, slow and fast. They also come in two
   looks. The steps of the second are 15 higher (SECOND). The pan of a dying flyer flies on as TYPE_THROWN_PAN. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"

/* Steps in STATE_AT_REST */
enum {
    FLYER_WAIT = 0,          /* also the lost pan in flight */
    FLYER_WAIT_2 = 1,
    FLYER_HIT = 10,
    FLYER_HIT_DIVING = 11,
    FLYER_HIT_HORIZONTAL = 12,
    FLYER_LOSE_PAN = 13,
    FLYER_LEAVE = 14         /* flies off upward without the pan */
};

/* Steps in STATE_WALKING */
enum {
    FLYER_HORIZONTAL = 2,
    FLYER_HORIZONTAL_2 = 3,
    FLYER_HORIZONTAL_3 = 4,
    FLYER_DUCK = 5,
    FLYER_DIVE = 6,
    FLYER_STRAIGHTEN = 7
};

#define SECOND(step) ((step) + 15)

/* speed_x is in 1/16 pixel per frame. Turn marks end the dive. On the first one speed_y counts down to 0, and the next
   one starts the horizontal flight. */
void pan_flyer_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 dx;
    s16 dy;
    Object *pan;
    s16 i;
    s16 n;

    dx = object_probe_dx(o);
    dy = object_probe_dy(o);
    if (object_probe_turn_mark(o, dx, dy) && o->step != FLYER_LOSE_PAN && o->step != SECOND(FLYER_LOSE_PAN)
        && o->step != FLYER_LEAVE && o->step != SECOND(FLYER_LEAVE)) {
        if (o->speed_y > 0) {
            o->speed_y--;
            if (o->type == TYPE_PAN_FLYER || o->type == TYPE_PAN_FLYER_FAST)
                o->speed_x = -36;
            else
                o->speed_x = 36;
            object_point_enters_tile(o, dx, dy);
        } else if (object_point_enters_tile(o, dx, dy)) {
            o->speed_y = -1;
            if (o->type == TYPE_PAN_FLYER || o->type == TYPE_PAN_FLYER_FAST)
                o->speed_x = -16;
            else
                o->speed_x = 16;
            if (o->step == FLYER_DIVE)
                object_set_state_and_step(o, STATE_WALKING, FLYER_STRAIGHTEN);
            else if (o->step == SECOND(FLYER_DIVE))
                object_set_state_and_step(o, STATE_WALKING, SECOND(FLYER_STRAIGHTEN));
        }
    }
    if ((o->step == FLYER_LOSE_PAN || o->step == SECOND(FLYER_LOSE_PAN)) && o->frame == 6 && frame_divider[2]) {
        pan = level_objects.list;
        n = level_objects.count;
        for (i = 0; i < n; pan++, i++) {
            if (pan->type == TYPE_THROWN_PAN && !(pan->flags & OBJ_ACTIVE)) {
                object_part_box(o, 0, &x, &y, &w, &h);
                if (o->flags & OBJ_FLIP) {
                    pan->start_x = pan->x = x - pan->offset_x + (w >> 1) + 13;
                    pan->speed_x = 13;
                    pan->flags |= OBJ_FLIP;
                } else {
                    pan->start_x = pan->x = x - pan->offset_x + (w >> 1) - 13;
                    pan->speed_x = -13;
                }
                pan->start_y = pan->y = y - pan->offset_y + h + 2;
                pan->speed_y = 2;
                pan->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                pan->flags &= ~OBJ_SCRIPT_ON;
                return;
            }
        }
    } else if (o->step == FLYER_LEAVE || o->step == SECOND(FLYER_LEAVE)) {
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
    } else if (o->speed_y == -1) {
        /* Back to horizontal flight (after a hit in the dive too) */
        if (o->step == FLYER_DIVE)
            object_set_state_and_step(o, STATE_WALKING, FLYER_STRAIGHTEN);
        else if (o->step == SECOND(FLYER_DIVE))
            object_set_state_and_step(o, STATE_WALKING, SECOND(FLYER_STRAIGHTEN));
        else if (o->step == FLYER_HIT_DIVING && o->frame == 54)
            object_set_state_and_step(o, STATE_WALKING, FLYER_HORIZONTAL);
        else if (o->step == SECOND(FLYER_HIT_DIVING) && o->frame == 54)
            object_set_state_and_step(o, STATE_WALKING, SECOND(FLYER_HORIZONTAL_3));
    }
}

/* A flyer in one of the hit steps cannot be hit again. */
void pan_flyer_take_hit(Object *o) {
    if (o->step <= FLYER_WAIT_2) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, FLYER_LOSE_PAN);
        else
            object_set_state_and_step(o, STATE_AT_REST, FLYER_HIT);
    } else if (o->step == FLYER_STRAIGHTEN || o->step == FLYER_HORIZONTAL || o->step == FLYER_HORIZONTAL_2
               || o->step == FLYER_HORIZONTAL_3) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, FLYER_LOSE_PAN);
        else
            object_set_state_and_step(o, STATE_AT_REST, FLYER_HIT_HORIZONTAL);
    } else if (o->step == FLYER_DUCK || o->step == FLYER_DIVE) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, FLYER_LOSE_PAN);
        else
            object_set_state_and_step(o, STATE_AT_REST, FLYER_HIT_DIVING);
    } else if (o->step == SECOND(FLYER_WAIT) || o->step == SECOND(FLYER_WAIT_2)) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_LOSE_PAN));
        else
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_HIT));
    } else if (o->step == SECOND(FLYER_STRAIGHTEN) || o->step == SECOND(FLYER_HORIZONTAL)
               || o->step == SECOND(FLYER_HORIZONTAL_2) || o->step == SECOND(FLYER_HORIZONTAL_3)) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_LOSE_PAN));
        else
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_HIT_HORIZONTAL));
    } else if (o->step == SECOND(FLYER_DUCK) || o->step == SECOND(FLYER_DIVE)) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_LOSE_PAN));
        else
            object_set_state_and_step(o, STATE_AT_REST, SECOND(FLYER_HIT_DIVING));
    }
}

void pan_flyer_notice_player(Object *o) {
    if (o->state != STATE_AT_REST)
        return;
    if (o->step > FLYER_WAIT_2 && (o->step < SECOND(FLYER_WAIT) || o->step > SECOND(FLYER_WAIT_2)))
        return;
    if (o->step <= FLYER_WAIT_2)
        object_set_state_and_step(o, STATE_WALKING, FLYER_DUCK);
    else if (o->step >= SECOND(FLYER_WAIT) && o->step <= SECOND(FLYER_WAIT_2))
        object_set_state_and_step(o, STATE_WALKING, SECOND(FLYER_DUCK));
    if (o->type == TYPE_PAN_FLYER || o->type == TYPE_PAN_FLYER_RIGHT) {
        o->speed_y = 3;
        if (o->type == TYPE_PAN_FLYER)
            o->speed_x = -24;
        else
            o->speed_x = 24;
    } else {
        o->speed_y = 2;
        if (o->type == TYPE_PAN_FLYER_FAST)
            o->speed_x = -36;
        else
            o->speed_x = 36;
    }
}
