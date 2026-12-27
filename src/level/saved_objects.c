/* Remembers which objects of a level are active and alive while the player is in a side level, so that collected Tings
   and defeated enemies stay gone. Each object has two bits (active above alive). There are 16 objects to a word, and
   the first one has the top bits. */
#include "common.h"
#include "level.h"
#include "object.h"
#include "object_types.h"

extern u32 saved_alive_flags[16]; /* 256 objects */

void bit_pairs_set(u32 *word, s8 n, u32 pair) {
    s32 shift = 15 - n;
    u32 mask;

    shift *= 2;
    mask = 3 << shift;
    *word = (pair << shift) | (*word & ~mask);
}

void bit_pairs_get(u32 *word, s8 n, s32 *high, s32 *low) {
    u32 bits = *word;
    s32 shift = 15 - n;
    u32 pair;

    shift *= 2;
    bits &= 3 << shift;
    pair = (s32)bits >> shift;
    *high = (s32)(pair & 2) >> 1;
    *low = pair & 1;
}

void objects_save_alive_flags(void) {
    s32 i;
    Object *o = level_objects.list;
    s32 n = level_objects.count;

    for (i = 0; i < n; i++, o++) {
        s32 word = i >> 4;
        ObjectFlags *flags = (ObjectFlags *)&o->flags_base;

        bit_pairs_set(&saved_alive_flags[word], i & 15, flags->active * 2 + flags->alive);
    }
}

/* Cages are skipped because the level setup already knows which are open. */
void objects_restore_alive_flags(void) {
    s32 i;
    s32 n;
    Object *o;
    s32 active, alive;
    s32 word, k;

    i = 0;
    o = level_objects.list;
    n = level_objects.count;
    for (; i < n; i++, o++) {
        if (o->type != TYPE_CAGE) {
            word = i >> 4;
            k = i & 15;
            bit_pairs_get(&saved_alive_flags[word], k, &active, &alive);
            ((ObjectFlags *)&o->flags_base)->active = active;
            ((ObjectFlags *)&o->flags_base)->alive = alive;
        }
    }
}
