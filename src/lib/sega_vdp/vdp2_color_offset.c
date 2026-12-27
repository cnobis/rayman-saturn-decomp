/* A color offset is added to the red, green and blue of every pixel of a layer. The VDP2 has two sets, A and B, and a
   layer uses one of them or none. The game fades the screen with them: -256 is black and 0 the normal picture. */
#include "common.h"
#include "lib/sega_vdp.h"

#define USE_SET(SHIFT)                                                                                        \
    VDP2_SET_BITS(CHANGED_COLOR_OFFSETS, vdp2_color_offset_registers[OFFSET_LAYERS], 1 << SHIFT, 1 << SHIFT); \
    VDP2_SET_BITS(CHANGED_COLOR_OFFSETS, vdp2_color_offset_registers[OFFSET_CHOICE], 1 << SHIFT, bank << SHIFT)

/* bank is 0 for set A and 1 for B. Layers outside mask keep their setting. RBG1 and EXBG are ignored, although they
   share the bits of NBG0 and NBG1. */
void vdp2_set_color_offset(u32 bank, u32 mask, s16 red, s16 green, s16 blue) {
    if (bank == 0) {
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_RED_A] = red;
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_GREEN_A] = green;
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_BLUE_A] = blue;
    } else {
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_RED_B] = red;
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_GREEN_B] = green;
        vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
        vdp2_color_offset_registers[OFFSET_BLUE_B] = blue;
    }
    if (mask & LAYER_SPRITES) {
        USE_SET(6);
    }
    if (mask & LAYER_NBG0) {
        USE_SET(0);
    }
    if (mask & LAYER_NBG1) {
        USE_SET(1);
    }
    if (mask & LAYER_NBG2) {
        USE_SET(2);
    }
    if (mask & LAYER_NBG3) {
        USE_SET(3);
    }
    if (mask & LAYER_RBG0) {
        USE_SET(4);
    }
}
