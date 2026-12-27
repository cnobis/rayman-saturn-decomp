/* Allocates color RAM in banks of 256 colors. A layer that needs more gets all of it. */
#include "common.h"
#include "lib/sega_vdp.h"

#ifndef PROGRAM_cpk
void color_bank_release(u32 mask) {
    u8 i;

    mask = ~mask;
    for (i = 0; i < 8; i++)
        color_bank_users[i] &= mask;
    color_memory_whole_user &= mask;
}

/* Returns the address of the layer's colors, or 0 if color RAM is too small or in use by a layer that needs all of
   it. A layer with more than 256 colors also gets 0 while any bank is taken. If a smaller one finds no free bank, the
   function ends without a return value. solid makes color 0 opaque. */
u32 color_bank_allocate(u32 layer, u32 colors, u8 solid) {
    u32 size; /* bytes per bank */
    u8 count;
    u32 i;

    color_bank_release(layer);
    if (color_memory_whole_user != 0)
        return 0;
    switch ((u32)vdp2_color_memory_mode()) {
    case 0:
        if (colors > 1024)
            return 0;
        size = 256 * 2;
        count = 4;
        break;
    case 1:
        if (colors > 2048)
            return 0;
        size = 256 * 2;
        count = 8;
        break;
    case 2:
        if (colors > 1024)
            return 0;
        size = 256 * 4;
        count = 4;
        break;
    }
    if (colors <= 256) {
        for (i = 0; i < count; i++) {
            if (color_bank_users[i] == 0) {
                color_bank_users[i] = layer;
                UNDECLARED(layer_set_color_bank)(layer, i, solid);
                return size * i + COLOR_MEMORY;
            }
        }
    } else {
        for (i = 0; i < count; i++) {
            if (color_bank_users[i] != 0)
                return 0;
        }
        color_memory_whole_user = layer;
        UNDECLARED(layer_set_color_bank)(layer, 0, solid);
        return COLOR_MEMORY;
    }
}
#endif

/* Colors have 32 bits in color RAM mode 2, otherwise 16. */
void color_bank_write(u32 layer, u32 first, u32 n, void *colors) {
    u32 to;
    s32 mode;
    u32 *longs;
    u16 *halfwords;

    mode = vdp2_color_memory_mode();
    longs = colors;
    halfwords = colors;
    if (mode == 2) {
        to = COLOR_MEMORY + layer_color_bank(layer) * (256 * 4) + first * 4;
        if (n == 1)
            *(u32 *)to = *longs;
        else
            UNDECLARED(copy_halfwords)(to, longs, n * 4);
    } else {
        to = COLOR_MEMORY + layer_color_bank(layer) * (256 * 2) + first * 2;
        if (n == 1)
            *(u16 *)to = *halfwords;
        else
            UNDECLARED(copy_halfwords)(to, halfwords, n * 2);
    }
}
