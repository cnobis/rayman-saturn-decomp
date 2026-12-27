#include "common.h"
#include "effects.h"
#include "level.h"
#include "object_types.h"

/* Dust at the feet of an object that lands or stomps. One cloud goes to layer 7 at the very back, the other to layer
   2 in front of most objects. */
void dust_show_pair(Object *src) {
    Object *o;
    s16 count;
    s16 i;
    s16 pass;

    for (pass = 0; pass <= 2; pass += 2) {
        o = level_objects.list;
        count = level_objects.count;
        for (i = 0; i < count; o++, i++) {
            if (o->type == TYPE_DUST && !(o->flags & OBJ_ACTIVE)) {
                o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                o->wake_delay = 0;
                o->entry_state = ENTRY_IN_PLAY;
                object_set_state_and_step(o, 0, pass != 0);
                o->x = src->x + src->offset_x - o->offset_x;
                o->y = src->y + src->offset_y - o->offset_y;
                o->layer = pass != 0 ? 2 : 7;
                object_update_screen_pos(o);
                break;
            }
        }
    }
}
