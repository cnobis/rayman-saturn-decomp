/* Every level comes with idle sparkles for these functions. own_3C is the delay until sparkle_update shows
   one. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "level.h"
#include "object_types.h"

/* Returns 0 if none is free. The caller has to position the sparkle and set OBJ_ACTIVE. */
Object *sparkle_allocate(void) {
    s16 i;
    s16 count;
    Object *candidate;
    Object *taken;

    taken = 0;
    i = 0;
    candidate = level_objects.list;
    count = level_objects.count;
    for (; i < count; candidate++, i++) {
        if (candidate->type == TYPE_SPARKLE && !(candidate->flags & OBJ_ACTIVE)) {
            object_set_state_and_step(candidate, 5, 20);
            candidate->flags |= OBJ_ALIVE;
            candidate->anim = OBJECT_STEP(candidate).anim;
            candidate->frame = 0;
            taken = candidate;
            break;
        }
    }
    return taken;
}

void sparkle_show_at_object(Object *o) {
    s16 x0, y0, w0, h0, x1, y1, w1, h1;
    Object *made = sparkle_allocate();

    if (made == 0) {
        return;
    }
    made->x = o->x;
    made->y = o->y;
    object_frame_box(made, &x0, &y0, &w0, &h0);
    object_frame_box(o, &x1, &y1, &w1, &h1);
    made->flags |= OBJ_ACTIVE;
    made->x += x1 + (w1 >> 1) - (x0 + (w0 >> 1));
    made->y += y1 + (h1 >> 1) - (y0 + (h0 >> 1));
    made->layer = 1;
    made->own_3C = 0;
    object_update_screen_pos(made);
}

/* One sparkle for each corner of the object's box and one for its middle. They appear five frames apart. */
void sparkle_show_five_on_object(Object *src) {
    /* x, y, width, height */
    s16 new_box[4];
    s16 src_box[4];
    Object *o;
    s16 i;
    s16 dx;
    s16 dy;

    for (i = 0; i < 5; i++) {
        o = sparkle_allocate();
        if (o == 0)
            continue;
        o->x = src->x;
        o->y = src->y;
        object_frame_box(o, &new_box[0], &new_box[1], &new_box[2], &new_box[3]);
        object_frame_box(src, &src_box[0], &src_box[1], &src_box[2], &src_box[3]);
        dx = src_box[0] - (new_box[0] + (new_box[2] >> 1));
        dy = src_box[1] - (new_box[1] + (new_box[3] >> 1));
        o->flags |= OBJ_ACTIVE;
        switch (i) {
        case 0:
            break;
        case 1:
            dx += src_box[2];
            break;
        case 2:
            dx += src_box[2];
            dy += src_box[3];
            break;
        case 3:
            dy += src_box[3];
            break;
        case 4:
            dx += src_box[2] >> 1;
            dy += src_box[3] >> 1;
            break;
        }
        o->x += dx;
        o->y += dy;
        /* hidden until sparkle_update moves it to layer 2 */
        o->layer = 0;
        o->own_3C = i * 5;
        object_update_screen_pos(o);
    }
}

/* The sparkle in the status display that announces a new life or full health. OBJ_ACTIVE stays clear, so the loops
   over the level's objects skip it. gain_objects_update animates it after the delay in own_6B, and
   status_objects_draw draws it. Returns the id, or -1. */
s16 sparkle_allocate_on_screen(void) {
    Object *o = sparkle_allocate();
    s16 id;

    if (o != 0) {
        o->layer = 0;
        o->x = camera_x + o->offset_x;
        o->y = camera_y + o->offset_y;
        o->own_6B = 10;
        o->own_3C = SPARKLE_ON_SCREEN;
        id = o->id;
    } else
        id = -1;
    return id;
}
