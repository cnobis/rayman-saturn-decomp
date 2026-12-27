#include "common.h"
#include "enemies.h"

void standing_hazard_update(Object *o) {
    object_follow_command(o);
    o->speed_x = 0;
    o->speed_y = 0;
}

/* Values of 3 and up start over at frame 0. */
void hit_point_sign_update(Object *o) {
    if (o->hit_points <= 2)
        o->frame = o->hit_points - 1;
    else
        o->frame = o->hit_points - 3;
}

/* If the step would reverse the direction of travel, only the flip changes and the old speed stays. */
void dark_eye_keep_speed(Object *o) {
    s16 old_speed = o->speed_x;

    object_speed_from_step(o);
    if (old_speed * o->speed_x < 0) {
        OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
        o->speed_x = old_speed;
    }
}
