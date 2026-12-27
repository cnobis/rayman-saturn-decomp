#include "common.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "script.h"

#define LABEL_START 4 /* script label */

/* Called when the player steps on the leader */
void cymbal_pair_start(Object *o) {
    Object *next;
    s16 next_id;

    script_go_to_label(o, LABEL_START, 1);
    o->own_3E = PAIR_MOVING;
    next_id = group_next[o->id];
    if (next_id != o->id) {
        next = &level_objects.list[next_id];
        if (next->type == TYPE_CYMBAL_PARTNER) {
            script_go_to_label(next, LABEL_START, 1);
            next->own_3E = PAIR_MOVING;
        }
    }
}
