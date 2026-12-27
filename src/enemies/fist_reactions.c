/* Enemies that dodge the fist. mimic_insect_avoid_fist in insects.c is a third. */
#include "common.h"
#include "enemies.h"
#include "level.h"
#include "player.h"
#include "script.h"

/* Steps of the wary hunter */
enum {
    HUNTER_STAND = 0,
    HUNTER_CALL = 2,
    HUNTER_DUCK = 15,
    HUNTER_STAY_LOW = 16,
    HUNTER_GET_UP = 17
};

/* Script labels of the insect */
enum {
    LABEL_STOPPED = 7,
    LABEL_FIST_GONE = 8
};

#define JUMP_OVER_FIST 501 /* in link, any value but 0 makes the insect jump */

/* dist is the range in which the enemy reacts (four times its notice_range). If the fist isn't active the player's
   position is used, and the fist's speed_x is cleared because jumping_insect_avoid_fist reads it. */
void object_measure_to_fist(Object *o, s16 *dx, s16 *dy, s16 *dist) {
    Object *fist = &level_objects.list[fist_id];
    s16 x;
    s16 y;

    if (!(fist->flags & OBJ_ACTIVE)) {
        x = player.x + player.offset_x;
        y = player.y + ((player.offset_y + player.own_5E[0]) >> 1) - 10;
        fist->speed_x = 0;
    } else {
        x = fist->x + fist->offset_x;
        y = fist->y + fist->offset_y;
    }
    *dx = x - o->x - o->offset_x;
    *dy = ABS(o->y + o->own_5E[0] - y);
    *dist = o->notice_range << 2;
}

/* Ducks only if the fist, flying or being charged, faces it. That switches the script off, and it stays off after the
   hunter has got up. */
void wary_hunter_update(Object *o) {
    s16 dx;
    s16 dy;
    s16 dist;
    Object *fist;

    object_follow_command(o);
    if (player_fist.flying || player_fist.charging) {
        fist = &level_objects.list[fist_id];
        object_measure_to_fist(o, &dx, &dy, &dist);
        if (ABS(dx) <= dist && dy <= 14) {
            if (((o->state == STATE_AT_REST && (o->step == HUNTER_STAND || o->step == HUNTER_CALL))
                 || o->state == STATE_WALKING)
                && (fist->flags & OBJ_FLIP) != (o->flags & OBJ_FLIP)) {
                o->speed_x = 0;
                o->speed_y = 0;
                object_set_state_and_step(o, STATE_AT_REST, HUNTER_DUCK);
                o->flags &= ~OBJ_SCRIPT_ON;
                script_go_to_label(o, o->flags & OBJ_FLIP ? LABEL_GO_RIGHT : LABEL_GO_LEFT, 1);
            }
            return;
        }
    }
    if (o->state == STATE_AT_REST && o->step == HUNTER_STAY_LOW)
        object_set_step(o, HUNTER_GET_UP);
}

/* Reacts while walking toward the fist. A player on the ground makes it jump over the fist, a player in the air makes
   it duck. */
void jumping_insect_avoid_fist(Object *o) {
    s16 dx;
    s16 dy;
    s16 dist;
    Object *fist;

    if (player_fist.flying || player_fist.charging) {
        fist = &level_objects.list[fist_id];
        object_measure_to_fist(o, &dx, &dy, &dist);
        if (ABS(dx) > dist || dy > 34 || o->state != STATE_WALKING)
            return;
        if (!((!(o->flags & OBJ_FLIP) && dx < 0) || (o->flags & OBJ_FLIP && dx > 0)))
            return;
        /* Moving toward each other, or both standing still */
        if (SIGN(o->speed_x) == -SIGN(fist->speed_x)) {
            o->speed_x = 0;
            o->speed_y = 0;
            if (player.state != PLAYER_IN_AIR) {
                o->link = JUMP_OVER_FIST;
                return;
            }
            if (OBJECT_STEP(o).flags & MAY_DUCK) {
                object_set_state_and_step(o, STATE_AT_REST, INSECT_DUCK);
                script_go_to_label(o, LABEL_STOPPED, 1);
            }
        }
    } else if (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW) {
        o->link = 0;
        object_set_step(o, INSECT_RISE);
        script_go_to_label(o, LABEL_FIST_GONE, 1);
    }
}
