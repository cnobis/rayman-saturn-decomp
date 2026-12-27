/* object_update_as_platform bounces a player who lands on the drum. */
#include "common.h"
#include "enemies.h"
#include "script.h"

#define DRUM_WAIT 2 /* step */

/* Script labels of the peppers */
enum {
    LABEL_LEFTWARD = 1,
    LABEL_RIGHTWARD = 2
};

/* The drum's hit_points are the direction it faces while it waits, 0 for left and 1 for right. */
void walking_drum_update(Object *o) {
    switch (o->command) {
    case COMMAND_WAIT:
    case COMMAND_NONE:
        object_speed_from_step(o);
        object_follow_ground(o);
        if (o->state == STATE_AT_REST && o->step == DRUM_WAIT && o->hit_points != OBJECT_FLAGS(o)->flip)
            OBJECT_FLAGS(o)->flip = (s8)o->hit_points;
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        object_follow_ground(o);
        break;
    }
}

void pepper_update(Object *o) {
    s16 dx;
    s16 dy;

    switch (o->command) {
    case COMMAND_WAIT:
        object_speed_from_step(o);
        object_follow_ground(o);
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        object_follow_ground(o);
        break;
    }
    if (o->speed_x != 0) {
        dx = o->offset_x;
        dy = o->offset_y - 8;
        if (object_point_enters_tile(o, dx, dy) && object_probe_turn_mark(o, dx, dy)) {
            if (!(o->flags & OBJ_FLIP)) {
                o->flags |= OBJ_FLIP;
                script_go_to_label(o, LABEL_RIGHTWARD, 1);
            } else {
                o->flags &= ~OBJ_FLIP;
                script_go_to_label(o, LABEL_LEFTWARD, 1);
            }
        }
    }
}
