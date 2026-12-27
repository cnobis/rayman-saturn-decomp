#include "common.h"
#include "camera.h"
#include "level.h"
#include "object_types.h"
#include "script.h"

/* Never called. Turns the nearest lift or platform to the right into a TYPE_LIFT_CALLED that travels up or down until
   its feet are level with those of o. script_arg is the distance. */
void object_call_nearest_platform(Object *o) {
    s16 best = camera_x_max;
    Object *found;
    Object *other = level_objects.list;
    s16 count = level_objects.count;
    s16 i;

    for (i = 0; i < count; other++, i++) {
        if (other->type == TYPE_THIN_PLATFORM || other->type == TYPE_LIFT || other->type == TYPE_PLATFORM
            || other->type == TYPE_LIFT_CALLED) {
            s16 distance = (other->x + other->offset_x) - o->x - o->offset_x;
            if (distance > 0 && distance < best) {
                found = other;
                best = distance;
            }
        }
    }
    if (best != camera_x_max) {
        s16 way_up;

        found->type = TYPE_LIFT_CALLED;
        found->flags &= ~OBJ_SCRIPT_ON;
        way_up = (found->y + found->offset_y) - o->y - o->offset_y;
        found->command = way_up > 0 ? COMMAND_GO_UP : COMMAND_GO_DOWN;
        found->script_arg = ABS(way_up);
    }
}
