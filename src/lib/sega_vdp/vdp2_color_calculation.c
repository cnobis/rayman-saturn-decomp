/* Color calculation, sprite shadow, and the reset values of the registers from 0xE0 on. */
#include "common.h"
#include "lib/sega_vdp.h"

/* Automatic fades. They advance by one step per frame sent to the VDP2. Neither the game nor the movie player starts
   one. The game computes its fades itself. */
enum {
    FADE_NONE = 0,
    FADE_COLORS = 1, /* the palette of a layer */
    FADE_COLOR_CALC_RATIO = 2,
    FADE_COLOR_OFFSET = 3
};
extern u8 vdp2_fade_type;
extern u32 vdp2_fade_wait;   /* calls of vdp2_fade_step between two steps */
extern u32 vdp2_fade_wait_count;
extern u32 vdp2_fade_layers; /* for FADE_COLOR_OFFSET the set, 0 or 1 */

/* FADE_COLORS */
extern u32 vdp2_fade_first_color;
extern u32 vdp2_fade_color_count;
extern u8 fade_current_blues[256];
extern u8 fade_current_greens[256];
extern u8 fade_current_reds[256];
extern u8 fade_goal_blues[256];
extern u8 fade_goal_greens[256];
extern u8 fade_goal_reds[256];

/* FADE_COLOR_CALC_RATIO */
extern u8 vdp2_fade_ratio;
extern u8 vdp2_fade_ratio_goal;
extern u8 vdp2_fade_ratio_rises;

/* FADE_COLOR_OFFSET (with the distance that is left) */
extern s16 fade_red_left;
extern s16 fade_red_step;
extern s16 fade_green_left;
extern s16 fade_green_step;
extern s16 fade_blue_left;
extern s16 fade_blue_step;
extern u16 fade_red_goal;
extern u16 fade_green_goal;
extern u16 fade_blue_goal;

#define SET_CONTROL(FIELD, MASK, BITS) VDP2_SET_BITS(CHANGED_COLOR_CONTROL, vdp2_color_control_copy.FIELD, MASK, BITS)
#define SET_OFFSET(PLACE, MASK, BITS) \
    VDP2_SET_BITS(CHANGED_COLOR_OFFSETS, vdp2_color_offset_registers[PLACE], MASK, BITS)

/* Bits of CCCTL */
#define COLOR_CALC_NBG0 1
#define COLOR_CALC_NBG1 2
#define COLOR_CALC_NBG2 4
#define COLOR_CALC_NBG3 8
#define COLOR_CALC_RBG0 0x10
#define COLOR_CALC_LINE_COLOR 0x20
#define COLOR_CALC_SPRITES 0x40
#define COLOR_CALC_ADD 0x100          /* adds the colors and ignores the ratio */
#define COLOR_CALC_SECOND_RATIO 0x200 /* uses the ratio of the layer behind */

void vdp2_init_color_control(void);
void vdp2_init_sprite_priorities(void);
void vdp2_init_layer_priorities(void);
void vdp2_init_sprite_rates(void);
void vdp2_init_layer_rates(void);
void vdp2_init_color_offsets(void);

/* Also frees color RAM and stops the fade. */
void vdp2_init_layers(void) {
    u8 i;

    vdp2_init_color_control();
    vdp2_init_sprite_priorities();
    vdp2_init_layer_priorities();
    vdp2_init_sprite_rates();
    vdp2_init_layer_rates();
    vdp2_init_color_offsets();
    for (i = 0; i < 8; i++)
        color_bank_users[i] = 0;
    color_memory_whole_user = 0;
    vdp2_fade_type = FADE_NONE;
}

s32 vdp2_color_memory_mode(void) {
    return (vdp2_screen_registers.memory_control & 0x3000) >> 12;
}

/* Never called. */
void vdp2_fade_stop(void) {
    vdp2_fade_type = FADE_NONE;
}

#define SET_RATIO(BIT, SET)              \
    if (ratio <= 31) {                   \
        SET_CONTROL(color_calc, BIT, BIT);  \
        SET;                            \
    } else {                            \
        SET_CONTROL(color_calc, BIT, 0);    \
    }
#define SPRITE_LOW(n) VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[n], 0xFF, ratio)
#define SPRITE_HIGH(n) VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[n], 0xFF00, ratio << 8)
#define LAYER_LOW(n) VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[n], 0xFF, ratio)
#define LAYER_HIGH(n) VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[n], 0xFF00, ratio << 8)

/* A ratio above 31 turns color calculation off, and callers pass UNMIXED for that. The sprites have eight ratios but
   a single enable bit, so turning off one of them turns off all. */
void vdp2_set_color_calc_ratio(u32 mask, u8 ratio) {
    SET_CONTROL(color_calc, COLOR_CALC_SECOND_RATIO, 0);
    SET_CONTROL(color_calc, COLOR_CALC_ADD, 0);
    if (mask & LAYER_SPRITES) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_LOW(0))
    }
    if (mask & LAYER_SPRITES_SECOND) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_HIGH(0))
    }
    if (mask & LAYER_SPRITES_THIRD) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_LOW(1))
    }
    if (mask & LAYER_SPRITES_FOURTH) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_HIGH(1))
    }
    if (mask & LAYER_SPRITES_FIFTH) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_LOW(2))
    }
    if (mask & LAYER_SPRITES_SIXTH) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_HIGH(2))
    }
    if (mask & LAYER_SPRITES_SEVENTH) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_LOW(3))
    }
    if (mask & LAYER_SPRITES_EIGHTH) {
        SET_RATIO(COLOR_CALC_SPRITES, SPRITE_HIGH(3))
    }
    if (mask & LAYER_NBG0 || mask & LAYER_RBG1) {
        SET_RATIO(COLOR_CALC_NBG0, LAYER_LOW(0))
    }
    if (mask & LAYER_NBG1 || mask & LAYER_EXBG) {
        SET_RATIO(COLOR_CALC_NBG1, LAYER_HIGH(0))
    }
    if (mask & LAYER_NBG2) {
        SET_RATIO(COLOR_CALC_NBG2, LAYER_LOW(1))
    }
    if (mask & LAYER_NBG3) {
        SET_RATIO(COLOR_CALC_NBG3, LAYER_HIGH(1))
    }
    if (mask & LAYER_RBG0) {
        SET_RATIO(COLOR_CALC_RBG0, vdp2_registers_changed |= CHANGED_LAYER_RATIOS; vdp2_layer_ratio_copy[2] = ratio)
    }
}

/* The type is set again as long as any color still changes, which keeps the fade running. */
#define STEP_TO_GOAL(CURRENT, GOAL)          \
    if (GOAL[i] > CURRENT[i]) {              \
        CURRENT[i]++;                        \
        vdp2_fade_type = FADE_COLORS;        \
    } else if (GOAL[i] < CURRENT[i]) {       \
        CURRENT[i]--;                        \
        vdp2_fade_type = FADE_COLORS;        \
    }

#define END_AT_GOAL(LEFT, STEP) \
    if (STEP > 0) {             \
        if (LEFT <= 0)          \
            STEP = 0;           \
    } else {                    \
        if (LEFT >= 0)          \
            STEP = 0;           \
    }

#define FADE_RATIO_OF(LAYER)       \
    if (vdp2_fade_layers & LAYER) \
        vdp2_set_color_calc_ratio(LAYER, vdp2_fade_ratio);

void vdp2_fade_step(void) {
    u32 value;
    u8 *bytes = (u8 *)&value;
    u32 i;

    switch (vdp2_fade_type) {
    case FADE_COLORS:
        if (vdp2_fade_wait > vdp2_fade_wait_count) {
            vdp2_fade_wait_count++;
        } else {
            vdp2_fade_type = FADE_NONE;
            for (i = 0; i < vdp2_fade_color_count; i++) {
                STEP_TO_GOAL(fade_current_blues, fade_goal_blues)
                STEP_TO_GOAL(fade_current_greens, fade_goal_greens)
                STEP_TO_GOAL(fade_current_reds, fade_goal_reds)
            }
            vdp2_fade_wait_count = 0;
            if (vdp2_color_memory_mode() == 2) {
                for (i = 0; i < vdp2_fade_color_count; i++) {
                    bytes[0] = 0;
                    bytes[1] = fade_current_blues[i];
                    bytes[2] = fade_current_greens[i];
                    bytes[3] = fade_current_reds[i];
                    color_bank_write(vdp2_fade_layers, vdp2_fade_first_color + i, 1, &value);
                }
            } else {
                /* Bug: the color is in the low half of value, but color_bank_write reads a halfword at its address
                   and gets the high half. The colors turn black at once. */
                for (i = 0; i < vdp2_fade_color_count; i++) {
                    value = fade_current_blues[i];
                    value = (value << 5) | fade_current_greens[i];
                    value = (value << 5) | fade_current_reds[i];
                    color_bank_write(vdp2_fade_layers, vdp2_fade_first_color + i, 1, &value);
                }
            }
        }
        break;
    case FADE_COLOR_CALC_RATIO:
        if (vdp2_fade_wait > vdp2_fade_wait_count) {
            vdp2_fade_wait_count++;
        } else {
            if (vdp2_fade_ratio_rises) {
                vdp2_fade_ratio++;
                if (vdp2_fade_ratio >= vdp2_fade_ratio_goal) {
                    vdp2_fade_ratio = vdp2_fade_ratio_goal;
                    vdp2_fade_type = FADE_NONE;
                }
            } else {
                vdp2_fade_ratio--;
                if (vdp2_fade_ratio <= vdp2_fade_ratio_goal) {
                    vdp2_fade_ratio = vdp2_fade_ratio_goal;
                    vdp2_fade_type = FADE_NONE;
                }
            }
            FADE_RATIO_OF(LAYER_SPRITES)
            FADE_RATIO_OF(LAYER_SPRITES_SECOND)
            FADE_RATIO_OF(LAYER_SPRITES_THIRD)
            FADE_RATIO_OF(LAYER_SPRITES_FOURTH)
            FADE_RATIO_OF(LAYER_SPRITES_FIFTH)
            FADE_RATIO_OF(LAYER_SPRITES_SIXTH)
            FADE_RATIO_OF(LAYER_SPRITES_SEVENTH)
            FADE_RATIO_OF(LAYER_SPRITES_EIGHTH)
            FADE_RATIO_OF(LAYER_NBG0)
            FADE_RATIO_OF(LAYER_NBG1)
            FADE_RATIO_OF(LAYER_NBG2)
            FADE_RATIO_OF(LAYER_NBG3)
            FADE_RATIO_OF(LAYER_RBG0)
            FADE_RATIO_OF(LAYER_RBG1)
            FADE_RATIO_OF(LAYER_EXBG)
            vdp2_fade_wait_count = 0;
        }
        break;
    case FADE_COLOR_OFFSET:
        if (vdp2_fade_wait > vdp2_fade_wait_count) {
            vdp2_fade_wait_count++;
        } else {
            fade_red_left -= fade_red_step;
            fade_green_left -= fade_green_step;
            fade_blue_left -= fade_blue_step;
            END_AT_GOAL(fade_red_left, fade_red_step)
            END_AT_GOAL(fade_green_left, fade_green_step)
            END_AT_GOAL(fade_blue_left, fade_blue_step)
            vdp2_add_color_offset(vdp2_fade_layers, fade_red_step, fade_green_step, fade_blue_step);
            if (fade_red_step == 0 && fade_green_step == 0 && fade_blue_step == 0) {
                vdp2_fade_type = FADE_NONE;
                if (vdp2_fade_layers == 0) {
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_RED_A] = fade_red_goal;
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_GREEN_A] = fade_green_goal;
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_BLUE_A] = fade_blue_goal;
                } else {
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_RED_B] = fade_red_goal;
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_GREEN_B] = fade_green_goal;
                    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
                    vdp2_color_offset_registers[OFFSET_BLUE_B] = fade_blue_goal;
                }
            }
            vdp2_fade_wait_count = 0;
        }
        break;
    }
}

/* The registers hold 9-bit signed numbers. */
#define ADD_TO_OFFSET(PLACE, AMOUNT)                 \
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS; \
    vdp2_color_offset_registers[PLACE] = (vdp2_color_offset_registers[PLACE] & 0x1FF) + AMOUNT

void vdp2_add_color_offset(s32 bank, s16 red, s16 green, s16 blue) {
    if (bank == 0) {
        ADD_TO_OFFSET(OFFSET_RED_A, red);
        ADD_TO_OFFSET(OFFSET_GREEN_A, green);
        ADD_TO_OFFSET(OFFSET_BLUE_A, blue);
    } else {
        ADD_TO_OFFSET(OFFSET_RED_B, red);
        ADD_TO_OFFSET(OFFSET_GREEN_B, green);
        ADD_TO_OFFSET(OFFSET_BLUE_B, blue);
    }
}

/* The color banks are cleared twice in the original. */
void vdp2_init_color_control(void) {
    /* Sprites blend by the top bit of their color, once color calculation is turned on. */
    SET_CONTROL(sprite_control, 0xF000, 3 << 12);
    SET_CONTROL(color_calc, COLOR_CALC_SPRITES, 0);
    /* Same as vdp2_set_sprite_type(7, 1, 0) */
    SET_CONTROL(sprite_control, 0x20, 0x20);
    SET_CONTROL(sprite_control, 0x10, 0);
    SET_CONTROL(sprite_control, 0xF, 7);
    SET_CONTROL(color_banks[0], 0xF, 0);
    SET_CONTROL(color_banks[0], 0xF0, 0);
    SET_CONTROL(color_banks[0], 0xF00, 0);
    SET_CONTROL(color_banks[0], 0xF000, 0);
    SET_CONTROL(color_banks[1], 0xF, 0);
    SET_CONTROL(color_banks[1], 0xF0, 0);
    SET_CONTROL(color_banks[0], 0xF, 0);
    SET_CONTROL(color_banks[0], 0xF0, 0);
    SET_CONTROL(color_banks[0], 0xF00, 0);
    SET_CONTROL(color_banks[0], 0xF000, 0);
    SET_CONTROL(color_banks[1], 0xF, 0);
    SET_CONTROL(color_banks[1], 0xF0, 0);
    SET_CONTROL(line_color_layers, 1, 0);
    SET_CONTROL(line_color_layers, 2, 0);
    SET_CONTROL(line_color_layers, 4, 0);
    SET_CONTROL(line_color_layers, 8, 0);
    SET_CONTROL(line_color_layers, 0x10, 0);
    SET_CONTROL(line_color_layers, 0x20, 0);
    SET_CONTROL(special_priorities, 3, 0);
    SET_CONTROL(special_priorities, 0xC, 0);
    SET_CONTROL(special_priorities, 0x30, 0);
    SET_CONTROL(special_priorities, 0xC0, 0);
    SET_CONTROL(special_priorities, 0x300, 0);
    /* No blur and no extended color calculation. Colors are added until the first call of vdp2_set_color_calc_ratio. */
    SET_CONTROL(color_calc, 0x8000, 0);
    SET_CONTROL(color_calc, 0x7000, 0);
    SET_CONTROL(color_calc, 0x400, 0);
    SET_CONTROL(color_calc, COLOR_CALC_SECOND_RATIO, 0);
    SET_CONTROL(color_calc, COLOR_CALC_ADD, COLOR_CALC_ADD);
    SET_CONTROL(color_calc, COLOR_CALC_SPRITES, 0);
    SET_CONTROL(color_calc, COLOR_CALC_LINE_COLOR, 0);
    SET_CONTROL(color_calc, COLOR_CALC_RBG0, 0);
    SET_CONTROL(color_calc, COLOR_CALC_NBG3, 0);
    SET_CONTROL(color_calc, COLOR_CALC_NBG2, 0);
    SET_CONTROL(color_calc, COLOR_CALC_NBG1, 0);
    SET_CONTROL(color_calc, COLOR_CALC_NBG0, 0);
    SET_CONTROL(special_color_calc, 3, 0);
    SET_CONTROL(special_color_calc, 0xC, 0);
    SET_CONTROL(special_color_calc, 0x30, 0);
    SET_CONTROL(special_color_calc, 0xC0, 0);
    SET_CONTROL(special_color_calc, 0x300, 0);
    SET_CONTROL(shadow, 1, 0);
    SET_CONTROL(shadow, 2, 0);
    SET_CONTROL(shadow, 4, 0);
    SET_CONTROL(shadow, 8, 0);
    SET_CONTROL(shadow, 0x10, 0);
    SET_CONTROL(shadow, 0x20, 0);
    SET_CONTROL(shadow, 0x100, 0);
    vdp2_registers_changed |= CHANGED_COLOR_CONTROL;
}

/* Priority 0 hides all sprites. */
void vdp2_init_sprite_priorities(void) {
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[0], 0xF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[0], 0xF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[1], 0xF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[1], 0xF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[2], 0xF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[2], 0xF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[3], 0xF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_PRIORITIES, vdp2_sprite_priority_copy[3], 0xF00, 0);
    vdp2_registers_changed |= CHANGED_SPRITE_PRIORITIES;
}

void vdp2_init_layer_priorities(void) {
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[0], 0xFF, 3);
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[0], 0xFF00, 2 << 8);
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[1], 0xFF, 1);
    VDP2_SET_BITS(CHANGED_LAYER_PRIORITIES, vdp2_layer_priority_copy[1], 0xFF00, 0);
    vdp2_registers_changed |= CHANGED_LAYER_PRIORITIES;
    vdp2_layer_priority_copy[2] = 4;
    vdp2_registers_changed |= CHANGED_LAYER_PRIORITIES;
}

/* Bug: the last line repeats register 2 where 3 is meant, so the eighth ratio keeps its old value. */
void vdp2_init_sprite_rates(void) {
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[0], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[0], 0xFF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[1], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[1], 0xFF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[2], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[2], 0xFF00, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[3], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_SPRITE_RATIOS, vdp2_sprite_ratio_copy[2], 0xFF00, 0);
    vdp2_registers_changed |= CHANGED_SPRITE_RATIOS;
}

void vdp2_init_layer_rates(void) {
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[0], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[0], 0xFF00, 0);
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[1], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[1], 0xFF00, 0);
    vdp2_registers_changed |= CHANGED_LAYER_RATIOS;
    vdp2_layer_ratio_copy[2] = 0;
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[3], 0xFF, 0);
    VDP2_SET_BITS(CHANGED_LAYER_RATIOS, vdp2_layer_ratio_copy[3], 0xFF00, 0);
    vdp2_registers_changed |= CHANGED_LAYER_RATIOS;
}

void vdp2_init_color_offsets(void) {
    SET_OFFSET(OFFSET_LAYERS, 1, 0);
    SET_OFFSET(OFFSET_LAYERS, 2, 0);
    SET_OFFSET(OFFSET_LAYERS, 4, 0);
    SET_OFFSET(OFFSET_LAYERS, 8, 0);
    SET_OFFSET(OFFSET_LAYERS, 0x10, 0);
    SET_OFFSET(OFFSET_LAYERS, 0x20, 0);
    SET_OFFSET(OFFSET_LAYERS, 0x40, 0);
    SET_OFFSET(OFFSET_CHOICE, 1, 0);
    SET_OFFSET(OFFSET_CHOICE, 2, 0);
    SET_OFFSET(OFFSET_CHOICE, 4, 0);
    SET_OFFSET(OFFSET_CHOICE, 8, 0);
    SET_OFFSET(OFFSET_CHOICE, 0x10, 0);
    SET_OFFSET(OFFSET_CHOICE, 0x20, 0);
    SET_OFFSET(OFFSET_CHOICE, 0x40, 0);
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_RED_A] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_GREEN_A] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_BLUE_A] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_RED_B] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_GREEN_B] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
    vdp2_color_offset_registers[OFFSET_BLUE_B] = 0;
    vdp2_registers_changed |= CHANGED_COLOR_OFFSETS;
}

/* A shadow pixel halves the brightness of what is behind it. This only applies to the layers of mask. Bit 0x100 turns
   pixels that have only their top bit set into shadows as well. Never called. */
void vdp2_set_shadow_layers(u32 mask) {
    SET_CONTROL(shadow, 0x100, 0);
    SET_CONTROL(shadow, 1, 0);
    SET_CONTROL(shadow, 2, 0);
    SET_CONTROL(shadow, 4, 0);
    SET_CONTROL(shadow, 8, 0);
    SET_CONTROL(shadow, 0x10, 0);
    SET_CONTROL(shadow, 0x20, 0);
    if (mask != 0) {
        SET_CONTROL(shadow, 0x100, 0x100);
        if (mask & LAYER_NBG0) {
            SET_CONTROL(shadow, 1, 1);
        }
        if (mask & LAYER_RBG1) {
            SET_CONTROL(shadow, 1, 1);
        }
        if (mask & LAYER_NBG1) {
            SET_CONTROL(shadow, 2, 2);
        }
        if (mask & LAYER_EXBG) {
            SET_CONTROL(shadow, 2, 2);
        }
        if (mask & LAYER_NBG2) {
            SET_CONTROL(shadow, 4, 4);
        }
        if (mask & LAYER_NBG3) {
            SET_CONTROL(shadow, 8, 8);
        }
        if (mask & LAYER_RBG0) {
            SET_CONTROL(shadow, 0x10, 0x10);
        }
        if (mask & LAYER_BACK) {
            SET_CONTROL(shadow, 0x20, 0x20);
        }
    }
}
