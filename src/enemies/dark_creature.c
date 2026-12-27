/* own_5E[1] from the level selects the behavior. object_reset translates it into the DARK_ bits of own_69. */
#include "common.h"
#include "arithmetic.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "script.h"

/* Steps in STATE_AT_REST */
enum {
    DARK_CROUCH = 2,         /* before it rises */
    DARK_SNAP = 3,
    DARK_DRIVEN_BACK = 4     /* knocked back by the fist */
};

/* Steps in STATE_IN_AIR */
enum {
    DARK_CHARGE = 0,
    DARK_FALL = 1,
    DARK_RISE = 3
};

#define DARK_SNAPPER 4       /* variant that jumps up at the player and snaps */
#define NOT_WAITING 255      /* in own_6B until it has reached its height */
#define WAIT_FRAMES 60

/* Leaves a pair of eyes where the fist hit the creature. */
void dark_eye_put_at(Object *src) {
    s16 i;
    Object *o;
    s16 count;

    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        if (o->type == TYPE_DARK_EYE && !(o->flags & OBJ_ACTIVE)) {
            o->frame = 0;
            o->x = src->x;
            o->y = src->y;
            o->speed_y = 0;
            o->speed_x = 0;
            object_set_state_and_step(o, o->start_state, o->start_step);
            object_update_screen_pos(o);
            object_face_player(o);
            o->script_pos = -1;
            o->script_arg = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            OBJECT_FLAGS2(o)->splashed = 0;
            return;
        }
    }
}

void dark_creature_fly(Object *o) {
    s16 dx;
    s16 dy;

    if (o->own_69 & DARK_FLIES) {
        dx = object_probe_dx(o);
        dy = object_probe_dy(o);
        if (object_probe_turn_mark(o, dx, dy) && object_point_enters_tile(o, dx, dy))
            script_go_to_label(o, LABEL_AT_MARK, 1);
        o->speed_x = o->timer;
        o->speed_y = o->link;
        if (o->speed_x > 0)
            o->flags |= OBJ_FLIP;
        else if (o->speed_x < 0)
            o->flags &= ~OBJ_FLIP;
    }
    if (o->own_69 & DARK_FLIES_THROUGH) {
        o->speed_x = o->timer;
        o->speed_y = o->link;
    }
}

/* link is the phase of the DARK_WAVES sine. */
void dark_creature_move(Object *o) {
    s16 dx;
    s16 dy;

    if (o->state == STATE_AT_REST && o->step == DARK_DRIVEN_BACK) {
        object_speed_from_step(o);
        o->speed_x = -o->speed_x;
        return;
    }
    if (o->command == COMMAND_GO_LEFT)
        o->flags &= ~OBJ_FLIP;
    else
        o->flags |= OBJ_FLIP;
    if (o->own_69 & DARK_WALKS) {
        object_speed_from_step(o);
        if (tile_flags[object_find_wall(o, 0)].is_wall) {
            if (o->command == COMMAND_GO_LEFT)
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
            else
                script_go_to_label(o, LABEL_GO_LEFT, 1);
        }
        object_follow_ground(o);
    }
    if (o->own_69 & DARK_WAVES) {
        o->speed_y = object_wave_speed_y(o, 48, 40, (u16 *)&o->link);
        dx = object_probe_dx(o);
        dy = object_probe_dy(o);
        if (object_probe_turn_mark(o, dx, dy) && object_point_enters_tile(o, dx, dy)) {
            o->x -= o->speed_x;
            if (o->command == COMMAND_GO_LEFT) {
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
                o->flags |= OBJ_FLIP;
            } else {
                script_go_to_label(o, LABEL_GO_LEFT, 1);
                o->flags &= ~OBJ_FLIP;
            }
        }
        object_speed_from_step(o);
    }
    if (o->own_69 & DARK_CHARGES) {
        object_speed_from_step(o);
        o->speed_y = 0;
    }
}

/* A charging creature rises to own_3C, or until its speed runs out, hovers for WAIT_FRAMES and shoots off the way it
   faces. The snapper stays at own_3C and snaps for as long as the player is near. */
void dark_creature_wait(Object *o) {
    if (o->own_69 & DARK_CHARGES
        && ((o->state == STATE_AT_REST && o->step == DARK_CROUCH)
            || (o->state == STATE_IN_AIR && o->step == DARK_RISE))) {
        if (o->own_6B == NOT_WAITING) {
            if ((o->own_3C >= o->y + o->speed_y && o->own_3C <= o->y) || o->speed_y == 0)
                o->own_6B = WAIT_FRAMES;
        } else {
            if (o->own_6B == 0) {
                object_set_state_and_step(o, STATE_IN_AIR, DARK_CHARGE);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, LABEL_GO_RIGHT, 1);
                else
                    script_go_to_label(o, LABEL_GO_LEFT, 1);
            } else
                o->own_6B--;
            o->speed_y = 0;
        }
    }
    if (o->own_5E[1] == DARK_SNAPPER
        && ((o->state == STATE_AT_REST && o->step == DARK_CROUCH)
            || (o->state == STATE_IN_AIR && o->step == DARK_RISE))) {
        if (o->noticed) {
            if (o->own_3C >= o->y + o->speed_y && o->own_3C <= o->y) {
                object_set_state_and_step(o, STATE_AT_REST, DARK_SNAP);
                o->speed_y = 0;
            }
        } else
            object_set_state_and_step(o, STATE_IN_AIR, DARK_FALL);
    }
    if (o->own_69 & DARK_WALKS && o->speed_x != 0 && tile_flags[object_find_wall(o, 0)].is_wall) {
        /* The command is always COMMAND_NONE here, so the script goes left whichever way the wall was. */
        if (o->command == COMMAND_GO_LEFT)
            script_go_to_label(o, LABEL_GO_RIGHT, 1);
        else
            script_go_to_label(o, LABEL_GO_LEFT, 1);
    }
}

void dark_creature_update(Object *o) {
    switch (o->command) {
    case COMMAND_SPEEDS:
        dark_creature_fly(o);
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        dark_creature_move(o);
        break;
    case COMMAND_NONE:
        dark_creature_wait(o);
        break;
    }
}
