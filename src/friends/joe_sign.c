/* The two lit animations alternate once the fist has put the plug in. */
#include "common.h"
#include "friends.h"
#include "script.h"

/* Labels of its script */
enum {
    SIGN_DARK,
    SIGN_LIT_FIRST,
    SIGN_LIT_SECOND
};

void joe_sign_update(Object *o) {
    object_follow_command(o);
    if (joe_plug_was_hit != 0) {
        if (o->state == 0 && o->step == 0)
            script_go_to_label(o, SIGN_LIT_FIRST, 1);
        if (o->state == 0 && o->step == 1 && o->frame >= o->anims[1].frame_count - 1)
            script_go_to_label(o, SIGN_LIT_SECOND, 1);
        if (o->state == 0 && o->step == 2 && o->frame >= o->anims[2].frame_count - 1)
            script_go_to_label(o, SIGN_LIT_FIRST, 1);
    } else {
        script_go_to_label(o, SIGN_DARK, 1);
    }
}
