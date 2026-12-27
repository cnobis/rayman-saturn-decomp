/* One bit per object and level. It is set when something is gone for good, such as an opened cage. The bits are part of
   the saved game. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "lib/libc.h"
#include "object.h"

#define DONE_BYTES_PER_LEVEL 32 /* 256 objects */

extern u8 level_counts_by_world[8];

s16 object_done_byte_index(s16 id) {
    s32 offset = 0;
    s16 i;

    for (i = 1; i < current_world; i++)
        offset += level_counts_by_world[i] * DONE_BYTES_PER_LEVEL;
    for (i = 1; i < current_level; i++)
        offset += DONE_BYTES_PER_LEVEL;
    return signed_shift_right(id, 3) + offset;
}

/* Never called. */
void level_clear_done_bits(void) {
    libc_memset(object_done_bits + object_done_byte_index(0), 0, DONE_BYTES_PER_LEVEL);
}

void object_set_done(s16 id) {
    object_done_bits[object_done_byte_index(id)] |= signed_shift_right(128, id & 7);
}

u8 object_is_done(s16 id) {
    return object_done_bits[object_done_byte_index(id)] & signed_shift_right(128, id & 7);
}
