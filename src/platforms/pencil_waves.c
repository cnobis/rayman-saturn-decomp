/* Each row of pencils is a group with a leader (TYPE_PENCIL_UP_LEADER or TYPE_PENCIL_DOWN_LEADER) that places the
   others beside itself. */
#include "common.h"
#include "arithmetic.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"

#define PENCIL_WIDTH 32

/* own_3C is the phase of a pencil. 4096 is a full wave. */
#define WAVE_START 4096
#define WAVE_BETWEEN_PENCILS 256
#define WAVE_STEP 24
#define WAVE_HEIGHT 40 /* amplitude in pixels */

/* The leader's hit_points give the side to build on, 1 for left and 3 for right. From one pencil to the next the
   animation is a frame ahead and the wave a sixteenth behind. */
void pencil_row_set_up(Object *o) {
    Object *member;
    s16 id;
    u8 frames;
    s16 i;
    s32 j;

    id = group_next[o->id];
    /* Reads o->states by way of &o->sprites (three words before it). Plain o->states compiles differently. */
    j = 3;
    frames = o->anims[((Step **)(&o->sprites)[j])[o->state][o->step].anim].frame_count;
    for (i = 0; id != o->id; id = group_next[id]) {
        ++i;
        member = level_objects.list + id;
        member->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        member->frame = (o->frame + i) % frames;
        j = i;
        member->start_x = o->start_x + PENCIL_WIDTH * j * (o->hit_points - 2);
        member->start_y = o->start_y;
        member->own_3C = o->own_3C - i * WAVE_BETWEEN_PENCILS;
        member->x = member->start_x;
        member->y = member->start_y;
        /* Bug: this should be member. The leader has not moved. */
        object_update_screen_pos(o);
    }
}

void pencil_wave_update(Object *o) {
    if ((o->type == TYPE_PENCIL_DOWN_LEADER || o->type == TYPE_PENCIL_UP_LEADER) && o->own_3E == 0) {
        o->frame = random_up_to(o->anims[o->anim].frame_count - 1);
        o->own_3C = WAVE_START;
        pencil_row_set_up(o);
        o->own_3E = 1;
    } else {
        o->speed_y = object_wave_speed_y(o, WAVE_STEP, WAVE_HEIGHT, (u16 *)&o->own_3C);
        o->speed_x = 0;
    }
}
