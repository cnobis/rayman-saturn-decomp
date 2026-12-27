/* Eyes that follow the player and fire lightning at him. Directions are numbered from 0 to 35 in steps of ten degrees,
   one quadrant after the other: 0 to 8 up right, 9 to 17 up left, 18 to 26 down left, 27 to 35 down right. Within a
   quadrant they go from the horizontal to the vertical. */
#include "common.h"
#include "arithmetic.h"
#include "enemies.h"
#include "object_types.h"
#include "player.h"

enum {
    EYES_OPEN = 0,
    EYES_FIRED = 1,
    EYES_BLINK = 2,
    EYES_SHUT = 3,    /* fires when the timer runs out */
    LIGHTNING_FLIES = 4, /* used by the lightning, which shares the table of steps */
    EYES_HIT = 5      /* pink eyes only (fist_check_hits sets it for 50 frames) */
};

/* The pink eyes cycle through open, shut, fired and blink by timer. For the other type only the firing at the end of
   EYES_SHUT happens here. If pink eyes are too far off the screen to fire, they stay open for 40 frames instead of 100
   before the next attempt. */
void eyes_aim_and_fire(Object *o) {
    s16 dx;
    s16 dy;
    s16 slope;
    u8 right;
    u8 below;
    s16 dir;

    if (o->type == TYPE_PINK_EYES) {
        switch (o->step) {
        case EYES_OPEN:
            if (--o->timer == 0) {
                o->step = EYES_SHUT;
                o->timer = 30;
            }
            break;
        case EYES_FIRED:
            if (--o->timer == 0) {
                o->step = EYES_BLINK;
                o->timer = 5;
            }
            break;
        case EYES_BLINK:
        case EYES_HIT:
            if (--o->timer == 0) {
                o->step = EYES_OPEN;
                o->timer = o->own_3C;
                o->own_3C = 100;
            }
            break;
        case EYES_SHUT:
        case LIGHTNING_FLIES:
            break;
        }
        o->anim_change = 0;
    }
    dx = player.x - o->x + 32;
    dy = player.y - o->y + 25;
    if (o->type == TYPE_PINK_EYES) {
        dx = player.x - o->x + 52;
        dy = player.y - o->y + 35;
    }
    right = dx > 0;
    below = dy > 0;
    if (!right)
        dx = -dx;
    if (!below)
        dy = -dy;
    if (dx > 200) {
        dx = signed_shift_right(dx, 1);
        dy = signed_shift_right(dy, 1);
    }
    if (dy == 0) {
        if (right)
            dir = 27;
        else if (dx != 0)
            dir = 9;
        else
            dir = -1; /* the player is right on top, keep the old frame */
    } else {
        slope = dx * 45 / dy;
        if (right) {
            if (below) {
                if (slope > 255)
                    dir = 27;
                else
                    dir = direction_by_slope[slope] + 27;
            } else {
                if (slope > 255)
                    dir = 0;
                else
                    dir = direction_by_slope[slope];
            }
        } else {
            if (below) {
                if (slope > 255)
                    dir = 18;
                else
                    dir = direction_by_slope[slope] + 18;
            } else {
                if (slope > 255)
                    dir = 9;
                else
                    dir = direction_by_slope[slope] + 9;
            }
        }
    }
    if (o->step == EYES_SHUT) {
        if (--o->timer == 0) {
            o->step = EYES_FIRED;
            o->timer = 60;
            dx = o->screen_x;
            dy = o->screen_y;
            if (dx > -52 && dy > -36 && dx <= 304 && dy <= 218)
                lightning_send(o->x, o->y, dir);
            else
                o->own_3C = 40;
        }
    }
    if (dir != -1)
        o->frame = dir - 1; /* direction 0 wraps around to frame 255 */
}
