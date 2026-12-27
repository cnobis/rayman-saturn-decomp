/* A layer's color bank selects the 256 colors of color RAM where its palette starts. */
#include "common.h"
#include "lib/sega_vdp.h"

extern u32 extra_layer_color_bank; /* LAYER_UNKNOWN */

#ifndef PROGRAM_cpk
#define SET_BANK(REGISTER, SHIFT) \
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.color_banks[REGISTER], 0xF << SHIFT, bank << SHIFT)

/* BGON has a bit per layer that makes color 0 opaque. */
#define SET_SOLID(BIT)                                    \
    if (solid)                                            \
        vdp2_screen_registers.layers_on |= BIT;           \
    else                                                  \
        vdp2_screen_registers.layers_on &= 0xFFFF ^ BIT;

void layer_set_color_bank(s32 mask, s32 bank, u8 solid) {
    if (mask & LAYER_SPRITES) {
        SET_BANK(1, 4);
    }
    if ((mask & LAYER_NBG0) || (mask & LAYER_RBG1)) {
        SET_BANK(0, 0);
        SET_SOLID(0x100)
    }
    if ((mask & LAYER_NBG1) || (mask & LAYER_EXBG)) {
        SET_BANK(0, 4);
        SET_SOLID(0x200)
    }
    if (mask & LAYER_NBG2) {
        SET_BANK(0, 8);
        SET_SOLID(0x400)
    }
    if (mask & LAYER_NBG3) {
        SET_BANK(0, 12);
        SET_SOLID(0x800)
    }
    if (mask & LAYER_RBG0) {
        SET_BANK(1, 0);
        SET_SOLID(0x1000)
    }
    if (mask & LAYER_UNKNOWN)
        extra_layer_color_bank = bank;
}
#endif

/* Takes a single layer. The result is undefined for a mask of several. */
s32 layer_color_bank(u32 layer) {
    switch (layer) {
    case LAYER_SPRITES:
        return (vdp2_color_control_copy.color_banks[1] & 0x70) >> 4;
    case LAYER_RBG1:
    case LAYER_NBG0:
        return vdp2_color_control_copy.color_banks[0] & 7;
    case LAYER_NBG1:
    case LAYER_EXBG:
        return (vdp2_color_control_copy.color_banks[0] & 0x70) >> 4;
    case LAYER_NBG2:
        return (vdp2_color_control_copy.color_banks[0] >> 8) & 7;
    case LAYER_NBG3:
        return ((vdp2_color_control_copy.color_banks[0] >> 8) & 0x70) >> 4;
    case LAYER_RBG0:
        return vdp2_color_control_copy.color_banks[1] & 7;
    case LAYER_UNKNOWN:
        return extra_layer_color_bank;
    }
}
