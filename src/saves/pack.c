/* Compression for saves, which consist mostly of a bit table that is nearly all 0.

   The data is processed in groups of eight bytes with the help of a table of 256 groups. At the start, entry n is eight
   bytes of value n. For each group the packer finds the entry with the most equal bytes and writes its index, a mask of
   the bytes that differ, and those bytes. The group then replaces the entry, and the unpacker makes the same change to
   its table. A last group of fewer than eight bytes is followed by its size. */
#include "common.h"
#include "saves.h"

#define GROUP_SIZE 8
#define GROUP_COUNT 256

/* per group. The loops over it run once */
#define MASK_BYTES 1

typedef struct {
    u8 b[GROUP_SIZE];
} PackGroup;

extern PackGroup save_pack_table[GROUP_COUNT];
extern u8 save_pack_group[GROUP_SIZE];
extern u8 save_pack_at_end;

/* Returns -1 at the end of the data. */
s16 save_pack_read_byte(u8 **in) {
    u8 *source = *in;
    s16 byte = *source++;

    *in = source;
    if (++save_pack_bytes_read > save_unpacked_size)
        return -1;
    return byte;
}

void save_unpack_write_byte(s8 byte, u8 **out) {
    **out = byte;
    save_pack_bytes_written++;
    (*out)++;
}

s16 save_unpack_read_byte(u8 **in) {
    u8 *source = *in;
    s16 byte = *source++;

    *in = source;
    if (++save_pack_bytes_read > save_packed_size)
        return -1;
    return byte;
}

/* Nothing is returned, but the calls in save_pack were compiled as if there were a result. */
s32 save_pack_write_byte(s16 byte, u8 **out) {
    **out = byte;
    (*out)++;
    save_pack_bytes_written++;
}

void save_pack_reset_table(void) {
    s16 i, j;

    for (i = 0; i < GROUP_COUNT; i++)
        for (j = 0; j < GROUP_SIZE; j++)
            save_pack_table[i].b[j] = i;
    save_pack_at_end = 0;
}

void save_pack(u8 *in, u8 *out) {
    s16 i, k;
    s16 size;
    s16 equal, most_equal;
    s16 mask, bit;
    s16 entry;

    save_pack_reset_table();
    while (save_pack_at_end == 0) {
        size = GROUP_SIZE;
        for (i = 0; i < GROUP_SIZE; i++) {
            k = save_pack_read_byte(&in);
            if (k == -1) {
                size = i;
                break;
            }
            save_pack_group[i] = k;
        }
        if (size == 0) {
            save_pack_at_end = 1;
            continue;
        }

        most_equal = -1;
        for (k = 0; k < GROUP_COUNT; k++) {
            equal = 0;
            for (i = 0; i < size; i++)
                if ((s8)save_pack_table[k].b[i] == (s8)save_pack_group[i])
                    equal++;
            if (equal > most_equal) {
                most_equal = equal;
                entry = k;
                if (equal == size)
                    break;
            }
        }
        save_pack_write_byte(entry, &out);

        for (k = 0; k < MASK_BYTES; k++) {
            mask = 0;
            bit = 1;
            for (i = k * 8; i < k * 8 + 8 && i < size; i++) {
                if ((s8)save_pack_table[entry].b[i] != (s8)save_pack_group[i])
                    mask += bit;
                bit *= 2;
            }
            save_pack_write_byte(mask, &out);
            for (i = k * 8; i < k * 8 + 8; i++) {
                if (mask % 2 == 1)
                    save_pack_write_byte((s8)save_pack_group[i], &out);
                mask /= 2;
            }
            if (size < GROUP_SIZE) {
                save_pack_write_byte(size, &out);
                save_pack_at_end = 1;
            } else {
                for (i = 0; i < GROUP_SIZE; i++)
                    save_pack_table[entry].b[i] = save_pack_group[i];
            }
        }
    }
}

/* A group is written one round late, because its size is only known from what follows. No more data means that it was
   complete. If exactly one byte is left, it is the size of an incomplete group. The return value is never used. */
s16 save_unpack(u8 *in, u8 *out) {
    s16 entry = -1;
    s16 mask;
    s16 i;
    s16 k;

    save_pack_reset_table();
    if (save_pack_at_end == 0) {
        do {
            if (entry == -1) {
                /* The first round has nothing to write yet. */
                entry = save_unpack_read_byte(&in);
                if (entry == -1)
                    save_pack_at_end = 1;
                else
                    mask = save_unpack_read_byte(&in);
            } else {
                entry = save_unpack_read_byte(&in);
                if (entry == -1) {
                    for (i = 0; i < GROUP_SIZE; i++)
                        save_unpack_write_byte(save_pack_group[i], &out);
                    save_pack_at_end = 1;
                } else {
                    mask = save_unpack_read_byte(&in);
                    if (mask == -1) {
                        /* entry is really the size of the last group. */
                        for (i = 0; i < entry; i++)
                            save_unpack_write_byte(save_pack_group[i], &out);
                        save_pack_at_end = 1;
                    } else {
                        for (i = 0; i < GROUP_SIZE; i++)
                            save_unpack_write_byte(save_pack_group[i], &out);
                    }
                }
            }
            if (save_pack_at_end == 0) {
                for (k = 0; k < MASK_BYTES; k++) {
                    if (k > 0)
                        mask = save_unpack_read_byte(&in);
                    for (i = k * 8; i < k * 8 + 8; i++) {
                        if (mask % 2 == 1)
                            save_pack_table[entry].b[i] = save_unpack_read_byte(&in);
                        save_pack_group[i] = save_pack_table[entry].b[i];
                        mask /= 2;
                    }
                }
            }
        } while (save_pack_at_end == 0);
    }
    return entry;
}
