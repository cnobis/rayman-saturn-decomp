#include "common.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"

/* Called when a weight is used up. The slab goes to 5 hit points after the first and to 1 after the second, which
   stops it. */
void rope_weight_wound_slab(Object *o) {
    Object *spawned;
    s16 i;

    object_set_step(o, 21);
    if (level_objects.list[roped_slab_id].hit_points == 10) {
        level_objects.list[roped_slab_id].hit_points = 5;
    } else {
        level_objects.list[roped_slab_id].hit_points = 1;
        object_set_state_and_step(&level_objects.list[roped_slab_id], STATE_AT_REST, 23);
    }
    spawned = level_objects.list;
    for (i = 0; i < level_objects.count; spawned++, i++) {
        if (spawned->type == TYPE_SMALL_ROPE_WEIGHT && !(spawned->flags & OBJ_ACTIVE)) {
            spawned->x = o->x;
            spawned->y = o->y;
            spawned->speed_y = 1;
            spawned->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            spawned->counts[1] = 4;
            return;
        }
    }
}

void rope_hit_mark_show(s16 x, s16 y) {
    s16 i;
    Object *o = level_objects.list;
    s16 count = level_objects.count;

    for (i = 0; i < count; i++) {
        if (o->type == TYPE_ROPE_HIT_MARK && !(o->flags & OBJ_ACTIVE)) {
            o->x = x - 142;
            o->y = y - 128;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            break;
        }
        o++;
    }
}
