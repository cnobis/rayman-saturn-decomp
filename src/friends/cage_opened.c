#include "common.h"
#include "camera.h"
#include "friends.h"
#include "level.h"
#include "object_types.h"

/* source is the TYPE_CAGE object, which stays behind. */
void cage_opened_send_up(Object *source) {
    s16 i;
    s16 count;
    Object *o;

    i = 0;
    o = level_objects.list;
    count = level_objects.count;
    for (; i < count; o++, i++) {
        if (o->type == TYPE_CAGE_OPENED && !(o->flags & OBJ_ACTIVE)) {
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->x = source->x;
            o->y = source->y;
            o->screen_x = o->x - camera_x;
            o->screen_y = o->y - camera_y;
            o->speed_y = -4;
            return;
        }
    }
}
