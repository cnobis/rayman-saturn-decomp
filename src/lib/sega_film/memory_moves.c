/* Memory helpers of the film library. All counts are in elements. */
#include "common.h"
#include "lib/sega_film.h"

void fill_halfwords_down(s16 *to, s32 value, s32 count) {
    to += count;
    while (--count >= 0)
        *--to = value;
}

/* Never called. */
void fill_longs_down(s32 *to, s32 value, s32 count) {
    to += count;
    while (--count >= 0)
        *--to = value;
}

void copy_longs_down(s32 *to, s32 *from, s32 count) {
    to += count;
    from += count;
    while (--count >= 0)
        *--to = *--from;
}

/* Handles overlapping areas like memmove. */
void move_bytes_safely(u8 *to, u8 *from, s32 count) {
    if (to < from) {
        while (--count >= 0)
            *to++ = *from++;
    } else if (to > from) {
        to += count;
        from += count;
        while (--count >= 0)
            *--to = *--from;
    }
}

void move_longs_safely(s32 *to, s32 *from, s32 count) {
    if (to < from) {
        while (--count >= 0)
            *to++ = *from++;
    } else if (to > from) {
        to += count;
        from += count;
        while (--count >= 0)
            *--to = *--from;
    }
}

/* Rotates data left by shift elements. spare must have room for that many. */
void rotate_bytes(u8 *spare, u8 *data, s32 count, s32 shift) {
    count -= shift;
    move_bytes_safely(spare, data, shift);
    move_bytes_safely(data, data + shift, count);
    move_bytes_safely(data + count, spare, shift);
}

void rotate_longs(s32 *spare, s32 *data, s32 count, s32 shift) {
    count -= shift;
    move_longs_safely(spare, data, shift);
    move_longs_safely(data, data + shift, count);
    move_longs_safely(data + count, spare, shift);
}
