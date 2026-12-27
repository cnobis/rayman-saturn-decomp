/* Angles here have 512 steps to the full circle and results are scaled by 512. sine_table, which other files read
   directly, has 256 of each.

   Object scale: 0 is full size and 256 is half size. Lengths are multiplied by 256 / (scale + 256), and positions
   shrink toward scale_origin_x and scale_origin_y (normally the feet of the object). */
#include "common.h"
#include "arithmetic.h"
#include "effects.h"

extern u8 length_scaling_on;

/* 8.8 fixed point */
#define SCALE_FACTOR(SCALE) (65536 / ((SCALE) + 256))

void bits_set(u8 *bits, u16 n) {
    s32 i = n >> 3;

    bits[i] |= 1 << (n & 7);
}

/* Never called. */
void bits_clear(u8 *bits, u16 n) {
    s32 i = n >> 3;

    bits[i] &= ~(1 << (n & 7));
}

/* Returns the masked bit, which is only 1 if n is a multiple of 8. */
u8 bits_test(u8 *bits, u16 n) {
    s32 i = n >> 3;
    s32 mask = 1 << (n & 7);
    struct { u8 v; } result, byte; /* plain u8 locals compile differently */

    byte.v = bits[i];
    result.v = byte.v & mask;
    return result.v;
}

s16 cosine512(s16 angle) {
    return sine512(angle + 128);
}

/* cosine_table covers half a circle, so every quadrant reads its first half forward or backward. The remainder of a
   negative angle is negative. That still works down to -128, and below it the index runs off the end of the table. */
s16 sine512(s16 angle) {
    s16 turn_angle = angle % 512;
    s16 i;
    s16 result;

    if (turn_angle <= 127) {
        i = turn_angle;
        result = cosine_table[128 - i];
    } else if (turn_angle <= 255) {
        i = turn_angle - 128;
        result = cosine_table[i];
    } else if (turn_angle <= 383) {
        i = turn_angle - 256;
        result = -cosine_table[128 - i];
    } else {
        i = turn_angle - 384;
        result = -cosine_table[i];
    }
    return result;
}

/* The y speed that puts o on a vertical wave around start_y this frame. amplitude is in pixels, and the phase wraps
   around at 4096. */
s16 object_wave_speed_y(Object *o, s16 step, s16 amplitude, u16 *phase) {
    u16 next = (step + *phase) & 0xFFF;
    s16 y = o->y - o->start_y;
    s32 wave = sine512(next >> 3) * amplitude >> 9;

    *phase = next;
    return wave - y;
}

/* These shift the magnitude and put the sign back, so shifting right rounds toward 0. */
s32 signed_shift_left(s16 x, u8 n) {
    s16 sign = x & 0x8000;
    s32 result;

    result = (sign ? -x : x) << n;
    if (sign)
        result = -result;
    return result;
}

s16 signed_shift_right(s16 x, u8 n) {
    s16 sign = x & 0x8000;
    s16 result;

    result = (sign ? -x : x) >> n;
    if (sign)
        result = -result;
    return result;
}

/* Never called. */
s32 signed_shift_left32(s32 x, u8 n) {
    s32 sign = x & 0x80000000;

    x = (sign ? -x : x) << n;
    return sign ? -x : x;
}

s32 signed_shift_right32(s32 x, u8 n) {
    s32 sign = x & 0x80000000;

    x = (sign ? -x : x) >> n;
    return sign ? -x : x;
}

void scale_set_origin(s16 x, s16 y) {
    scale_origin_x = x;
    scale_origin_y = y;
}

/* Never called, and every call of scale_length_switch passes 0. */
s16 scale_length_if_on(s16 scale, s16 length) {
    s32 factor;

    if (length_scaling_on == 0)
        return length;
    factor = SCALE_FACTOR(scale);
    return (factor * length) / 256;
}

s16 scale_length(s16 scale, s16 length) {
    return (SCALE_FACTOR(scale) * length) >> 8;
}

s16 scale_x(s16 scale, s16 x) {
    s32 factor = SCALE_FACTOR(scale);

    return scale_origin_x + (factor * (x - scale_origin_x)) / 256;
}

s16 scale_y(s16 scale, s16 y) {
    s32 factor = SCALE_FACTOR(scale);

    return scale_origin_y + (factor * (y - scale_origin_y)) / 256;
}

void scale_length_switch(u8 on) {
    length_scaling_on = on;
}

s16 unscale_x(s16 scale, s16 x) {
    s32 factor;
    s16 result;

    factor = SCALE_FACTOR(scale);
    result = (x - scale_origin_x) * 256 / factor + scale_origin_x;
    return result;
}

s16 unscale_y(s16 scale, s16 y) {
    s32 factor = SCALE_FACTOR(scale);

    return (y - scale_origin_y) * 256 / factor + scale_origin_y;
}
