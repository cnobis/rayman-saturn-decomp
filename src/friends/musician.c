#include "common.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "progress.h"
#include "text.h"

void musician_update(Object *o) {
    if (o->state == 0 && o->step == 4) {
        if (OBJECT_ANIM_ENDS(o) && !(progress_flags[1] & POTION_GIVEN)) {
            progress_flags[1] |= POTION_GIVEN;
            potion_send_up(&level_objects.list[musician_id]);
            text_screen_requested = 1;
        }
    }
}
