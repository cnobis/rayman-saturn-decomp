#include "common.h"
#include "effects.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

/* Returns 0 if no burst is idle. */
Object *object_show_burst(Object *o) {
    Object *candidate;
    Object *shown;
    s16 i;
    s16 count;

    shown = 0;
    candidate = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; candidate++, i++) {
        if (candidate->type == TYPE_BURST && !(candidate->flags & OBJ_ACTIVE)) {
            object_set_state_and_step(candidate, 0, 0);
            candidate->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            candidate->x = o->x + o->offset_x - candidate->offset_x;
            candidate->y = o->y + o->offset_y - candidate->offset_y + 10;
            object_update_screen_pos(candidate);
            candidate->anim = OBJECT_STEP(candidate).anim;
            candidate->frame = 0;
            candidate->anim_change = 2;
            shown = candidate;
            break;
        }
    }
    return shown;
}

void object_replace_with_burst(Object *o) {
    object_show_burst(o);
    o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
}

/* Called when the player steps on a maraca. The handle drops off, the maraca takes him up and the script continues at
   label 99. If the script sets speeds there, they are read from the handle, probably a mistake for o, and from behind
   the object list if no handle was idle. */
void maraca_drop_handle(Object *o) {
    Object *handle;
    s16 i;
    s16 count;

    i = 0;
    handle = level_objects.list;
    count = level_objects.count;
    for (; i < count; handle++, i++) {
        if (handle->type == TYPE_MARACA_HANDLE && !(handle->flags & OBJ_ACTIVE)) {
            OBJECT_FLAGS(handle)->flip = OBJECT_FLAGS(o)->flip;
            handle->speed_y = 0;
            handle->speed_x = 0;
            handle->x = o->x;
            handle->y = o->y;
            object_update_screen_pos(handle);
            handle->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            handle->counts[0] = 0;
            handle->counts[1] = 7;
            break;
        }
    }
    script_go_to_label(o, 99, 1);
    if (o->command == COMMAND_SPEEDS) {
        o->speed_x = handle->timer;
        o->speed_y = handle->link;
    }
    object_set_state_and_step(o, 0, 12);
}

/* Angles of object_angle_to_player (512 to a turn) */
enum {
    ANGLE_UP = 0,
    ANGLE_LEFT = 128,
    ANGLE_DOWN = 256,
    ANGLE_RIGHT = 384
};

/* A quarter turn less the arctangent of a ratio in 1/64, from 128 for 0 to 64 for 64 */
extern u8 angles_by_ratio[65];

/* A swing starts at this angle once the fist holds the ring. */
s16 object_angle_to_player(Object *o) {
    s16 dx = player.x - o->x - o->offset_x + player.offset_x;
    s16 dy = player.y - o->y - o->offset_y + player.offset_y;
    u8 right = dx > 0;
    u8 below = dy > 0;
    u8 angle_part; /* from the horizontal */
    s16 angle;

    if (!right)
        dx = -dx;
    if (!below)
        dy = -dy;
    if (dx > 200) {
        dx >>= 1;
        dy >>= 1;
    }
    if (dy == 0) {
        if (right)
            angle = ANGLE_RIGHT;
        else
            angle = ANGLE_LEFT;
    } else {
        if (dy > dx)
            angle_part = angles_by_ratio[(s16)(dx * 64 / dy)];
        else
            angle_part = 128 - angles_by_ratio[(s16)(dy * 64 / dx)];
        if (right) {
            if (below)
                angle = ANGLE_RIGHT - angle_part;
            else
                angle = ANGLE_RIGHT + angle_part;
        } else {
            if (below)
                angle = ANGLE_LEFT + angle_part;
            else
                angle = ANGLE_LEFT - angle_part;
        }
    }
    return angle;
}
