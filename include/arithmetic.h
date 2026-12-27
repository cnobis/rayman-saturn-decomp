#ifndef ARITHMETIC_H
#define ARITHMETIC_H

#include "object.h"
#include "types.h"

extern s16 sine_table[256];   /* 256 * sin (256 steps to the full circle) */
extern s16 cosine_table[257]; /* 512 * cos over half a circle */

/* Index: 45 * dx / dy. Result: 8 for vertical down to 1 for almost horizontal. */
extern u8 direction_by_slope[256];

/* game/arithmetic.c */
void bits_set(u8 *bits, u16 n);
u8 bits_test(u8 *bits, u16 n);
s16 cosine512(s16 angle);
s16 sine512(s16 angle);
s16 object_wave_speed_y(Object *o, s16 step, s16 amplitude, u16 *phase);
s32 signed_shift_left(s16 x, u8 n);
s16 signed_shift_right(s16 x, u8 n);
s32 signed_shift_right32(s32 x, u8 n);
void scale_set_origin(s16 x, s16 y);
s16 scale_length(s16 scale, s16 length);
s16 scale_x(s16 scale, s16 x);
s16 scale_y(s16 scale, s16 y);
void scale_length_switch(u8 on);
s16 unscale_x(s16 scale, s16 x);
s16 unscale_y(s16 scale, s16 y);

#endif
