#include "common.h"
#include "camera.h"
#include "friends.h"
#include "level.h"
#include "object_types.h"

void potion_send_up(Object *src) {
    Object *o;
    s16 i;
    s16 count;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_POTION && !(o->flags & OBJ_ACTIVE)) {
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->x = src->x;
            o->y = src->y;
            object_set_state_and_step(o, 2, 18);
            o->screen_x = o->x - scroll_camera_x;
            o->screen_y = o->y - scroll_camera_y;
            o->speed_y = -2;
            o->speed_x = 1;
            object_update_screen_pos(o);
            return;
        }
    }
}

/* If every object for the dust is in use, the first one starts over. */
void fairy_dust_show_at_object(Object *src) {
    Object *candidate = level_objects.list;
    u8 count = level_objects.count;
    Object *o = 0;
    s16 i;

    for (i = 0; i < count; candidate++, i++) {
        if (candidate->type == TYPE_FAIRY_DUST && !(candidate->flags & OBJ_ACTIVE)) {
            o = candidate;
            break;
        }
    }
    if (!o)
        o = level_find_type(TYPE_FAIRY_DUST);
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->flags2 &= ~OBJ2_SPLASHED;
    o->wake_delay = 0;
    o->x = src->x - 40;
    o->y = src->y - 20;
    o->anim = 0;
    o->frame = 1;
    o->state = 0;
    o->start_state = 0;
    o->start_step = 0;
    o->step = 0;
    object_update_screen_pos(o);
}
