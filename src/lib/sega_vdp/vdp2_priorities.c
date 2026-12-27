/* Priorities go from 0 to 7. The highest is in front, and 0 hides a layer. */
#include "common.h"
#include "lib/sega_vdp.h"

#define SET_SPRITE_LOW(n) \
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[n], 0xF, value)
#define SET_SPRITE_HIGH(n) \
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[n], 0xF00, value << 8)
#define SET_LAYER_LOW(n) \
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[n], 0xFF, value)
#define SET_LAYER_HIGH(n) \
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[n], 0xFF00, value << 8)

void vdp2_set_priority(u32 mask, u8 priority) {
    u16 value;

    value = priority;
    if (mask & LAYER_SPRITES) {
        SET_SPRITE_LOW(0);
    }
    if (mask & LAYER_SPRITES_SECOND) {
        SET_SPRITE_HIGH(0);
    }
    if (mask & LAYER_SPRITES_THIRD) {
        SET_SPRITE_LOW(1);
    }
    if (mask & LAYER_SPRITES_FOURTH) {
        SET_SPRITE_HIGH(1);
    }
    if (mask & LAYER_SPRITES_FIFTH) {
        SET_SPRITE_LOW(2);
    }
    if (mask & LAYER_SPRITES_SIXTH) {
        SET_SPRITE_HIGH(2);
    }
    if (mask & LAYER_SPRITES_SEVENTH) {
        SET_SPRITE_LOW(3);
    }
    if (mask & LAYER_SPRITES_EIGHTH) {
        SET_SPRITE_HIGH(3);
    }
    if (mask & LAYER_NBG0) {
        SET_LAYER_LOW(0);
    }
    if (mask & LAYER_RBG1) {
        SET_LAYER_LOW(0);
    }
    if (mask & LAYER_NBG1) {
        SET_LAYER_HIGH(0);
    }
    if (mask & LAYER_EXBG) {
        SET_LAYER_HIGH(0);
    }
    if (mask & LAYER_NBG2) {
        SET_LAYER_LOW(1);
    }
    if (mask & LAYER_NBG3) {
        SET_LAYER_HIGH(1);
    }
    if (mask & LAYER_RBG0) {
        vdp2_registers_changed |= CHANGED_LAYER_PRIORITIES;
        vdp2_layer_priority_copy[2] = value;
    }
}

#ifndef PROGRAM_cpk
/* Selects the sprites that take part in color calculation: those with this priority or a lower one (condition 0),
   exactly this one (1), this one or higher (2). Condition 3 goes by the top bit of each pixel's color. */
void vdp2_set_sprite_color_calc(u32 priority, u8 condition) {
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.sprite_control, 0xF000, condition << 12);
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.sprite_control, 0xF00, priority << 8);
}
#endif

/* type is one of the 16 sprite pixel formats of the VDP2 manual. mixed allows RGB pixels next to palette ones. window
   uses the top bit of a pixel as the sprite window. */
void vdp2_set_sprite_type(u8 type, u8 mixed, u8 window) {
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.sprite_control, 0xF, type);
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.sprite_control, 0x20, mixed << 5);
    VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.sprite_control, 0x10, window << 4);
}
