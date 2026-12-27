/* Flight to a point (mostly for bosses). The boss sets steer_target_x and steer_target_y and calls
   object_steer_to_target in every frame until object_at_target returns 1. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object.h"

/* 1.0 */
#define STEER_SPEED_SCALE_1 16384

/* All speeds are in 1/16 pixel. The larger component of the wanted speed is the speed of the step times the scale, or
   the remaining distance if that is shorter. Every `period` frames the actual speed is blended with it, where a weight
   of 255 replaces the old speed. In the air y is always replaced, except while the target is further below than one
   frame's move. */
void object_steer_to_target(Object *o, u8 period, u8 weight_x, u8 weight_y) {
    s16 target_x;
    s16 target_y;
    s32 speed;
    s16 dx;
    s16 dy;
    s16 longer;
    s32 frames;
    s16 want_x;
    s16 want_y;

    if ((target_x = steer_target_x) == NO_TARGET)
        goto stop;
    if ((target_y = steer_target_y) == NO_TARGET)
        goto stop;
    speed = OBJECT_STEP(o).speed_right * (steer_speed_scale + steer_speed_extra) / STEER_SPEED_SCALE_1;
    dx = (target_x - o->x) * 16;
    dy = (target_y - o->y) * 16;
    if (dx == 0 && dy == 0)
        goto stop;
    /* A goto stop here gives different code. */
    if (speed == 0) {
        o->speed_x = 0;
        o->speed_y = 0;
        return;
    }
    longer = MAX(ABS(dx), ABS(dy));
    speed = MIN(longer, speed);
    /* Travel time in 1/16 frame */
    frames = signed_shift_left(longer, 4) / speed;
    want_x = signed_shift_left(dx, 4) / frames;
    want_y = signed_shift_left(dy, 4) / frames;
    if (frame_divider[period] != 0)
        return;
    o->speed_x = (o->speed_x * (255 - weight_x) + want_x * weight_x) / 255;
    if (o->state == STATE_IN_AIR && dy <= speed)
        weight_y = 255;
    o->speed_y = (o->speed_y * (255 - weight_y) + want_y * weight_y) / 255;
    return;
stop:
    o->speed_x = 0;
    o->speed_y = 0;
}

/* Without a target the object has arrived when its script has finished waiting. Arriving also requests the boss's next
   command. */
s16 object_at_target(Object *o) {
    s16 arrived = 0;

    if (steer_target_x == NO_TARGET && steer_target_y == NO_TARGET) {
        if (o->script_arg == 0)
            arrived = 1;
    } else if (o->x == steer_target_x && o->y == steer_target_y)
        arrived = 1;
    if (arrived)
        boss_command_due = 1;
    return arrived;
}

/* Never called. */
void box_shrink(s16 *x, s16 *y, s16 *w, s16 *h, u8 less) {
    s16 middle_x = *x + (*w >> 1);
    s16 middle_y = *y + (*h >> 1);

    *w -= less;
    *h -= less;
    if (*w < 10)
        *w = 10;
    if (*h < 10)
        *h = 10;
    *x = middle_x - (*w >> 1);
    *y = middle_y - (*h >> 1);
}

/* If there is no ground below the feet, the result lies below the level. */
s16 object_ground_y(Object *o) {
    s16 x = o->x + o->offset_x;
    s16 y = o->y + o->offset_y;
    u8 tile = tile_at(x, y);

    while (!tile_flags[tile].is_ground && y <= camera_y_max + SCREEN_HEIGHT) {
        y += 16;
        tile = tile_at(x, y);
    }
    return tile_ground_distance(tile, x & 15, 0) + (y & -16);
}
