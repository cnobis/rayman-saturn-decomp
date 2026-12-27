/* The nosed fish and the tusked fish patrol between turn marks, which they detect 20 pixels ahead. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "script.h"

/* Steps of the tusked fish in STATE_IN_AIR */
enum {
    TUSKED_FALL_BACK = 17,   /* after a leap */
    TUSKED_DIE = 18
};

/* Script labels of the nosed fish */
enum {
    NOSED_LEFTWARD = 7,
    NOSED_RIGHTWARD = 8
};

/* Script labels of the tusked fish */
enum {
    TUSKED_LANDED_LEFTWARD = 9,
    TUSKED_LANDED_RIGHTWARD = 10,
    TUSKED_SINK = 12,
    TUSKED_LEFTWARD = 13,
    TUSKED_RIGHTWARD = 14
};

void nosed_fish_update(Object *o) {
    object_follow_command(o);
    if ((!(o->flags & OBJ_FLIP) && object_probe_turn_mark(o, o->offset_x - 20, o->offset_y - 3)
         && object_point_enters_tile(o, o->offset_x - 20, o->offset_y - 3))
        || (o->flags & OBJ_FLIP && object_probe_turn_mark(o, o->offset_x + 20, o->offset_y - 3)
            && object_point_enters_tile(o, o->offset_x + 20, o->offset_y - 3))) {
        if (o->flags & OBJ_FLIP) {
            o->flags &= ~OBJ_FLIP;
            script_go_to_label(o, NOSED_LEFTWARD, 1);
        } else {
            o->flags |= OBJ_FLIP;
            script_go_to_label(o, NOSED_RIGHTWARD, 1);
        }
    }
    object_strike_other_objects(o, 4);
}

/* TUSKED_DIE plays its animation twice. The fish sinks during the second run, and the speed of 5 tells the two runs
   apart. */
void tusked_fish_update(Object *o) {
    object_follow_command(o);
    if ((!(o->flags & OBJ_FLIP) && object_probe_turn_mark(o, o->offset_x - 20, o->offset_y - 3)
         && object_point_enters_tile(o, o->offset_x - 20, o->offset_y - 3))
        || (o->flags & OBJ_FLIP && object_probe_turn_mark(o, o->offset_x + 20, o->offset_y - 3)
            && object_point_enters_tile(o, o->offset_x + 20, o->offset_y - 3))) {
        if (o->flags & OBJ_FLIP) {
            o->flags &= ~OBJ_FLIP;
            script_go_to_label(o, TUSKED_LEFTWARD, 1);
        } else {
            o->flags |= OBJ_FLIP;
            script_go_to_label(o, TUSKED_RIGHTWARD, 1);
        }
        o->y = o->start_y;
    }
    if (o->state == STATE_IN_AIR && o->step == TUSKED_FALL_BACK && o->start_y <= o->y) {
        if (o->flags & OBJ_FLIP)
            script_go_to_label(o, TUSKED_LANDED_RIGHTWARD, 1);
        else
            script_go_to_label(o, TUSKED_LANDED_LEFTWARD, 1);
        o->y = o->start_y;
    }
    if (o->state == STATE_IN_AIR && o->step == TUSKED_DIE && OBJECT_ANIM_ENDS(o)) {
        if (o->speed_y == 5) {
            o->flags &= ~OBJ_ACTIVE;
            o->layer = 0;
        } else {
            o->speed_x = 0;
            o->speed_y = 5;
            script_go_to_label(o, TUSKED_SINK, 1);
        }
    }
}
