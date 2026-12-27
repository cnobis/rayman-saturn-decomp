#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"

/* From 1/16 pixel to whole pixels for this frame. A remainder of n gives one more pixel in n of 16 frames. */
s16 speed_to_frame_pixels(s16 speed) {
    s32 pixels = signed_shift_right(speed, 4);
    s32 rest = ABS(speed) & 15;
    s32 extra;

    if (rest) {
        extra = signed_shift_right32(level_frame_count * rest, 4)
                - signed_shift_right32(level_frame_count * rest - rest, 4);
        if (speed >= 0) {
            if (speed > 0)
                pixels += extra;
        } else
            pixels -= extra;
    }
    return pixels;
}

/* The x speed of the current step. The top two bits of the animation's count are n - 1 for a jerky walk: n times the
   speed in one frame of n, 0 in the others. */
void object_speed_from_step(Object *o) {
    u8 n;
    s16 speed;
    Step *step;

    n = ((o->anims[o->anim].count & 0xC000) >> 14) + 1;
    if (frame_divider[n] == 0) {
        step = &OBJECT_STEP(o);
        /* A switch over one bit, because an if gives different code. */
        switch (OBJECT_FLAGS(o)->flip) {
        case 0:
            speed = step->speed_left * n;
            break;
        case 1:
            speed = step->speed_right * n;
            break;
        }
    } else {
        speed = 0;
    }
    if (o->type == TYPE_PLAYER && (player_abilities[1] & IS_SMALL))
        speed = signed_shift_right(speed, 1);
    o->speed_x = speed;
}
