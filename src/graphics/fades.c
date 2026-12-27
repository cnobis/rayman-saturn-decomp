/* Fades to and from black with the color offset of the VDP2, which is added to the red, green and blue of every pixel.
   The chip has two offsets. Offset A covers the sprites and the two layers of the level, and outside a fade it holds
   the level's own tint. Offset B covers NBG3.

   A fade_..._begin function only sets the starting values and a count of 32 frames. fade_update makes one step per
   frame. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "menus.h"

#define FADE_FRAMES 32
#define FADE_STEP 8
#define FADE_STEP_FRONT 6 /* for NBG3 */

/* Offset A and offset B */
#define LEVEL_SET 0
#define FRONT_SET 1

/* The library's copies of CLOFEN and CLOFSL. The first switches the offset on for each layer, the second selects A or
   B. */
#define REGISTERS_CHANGED (*(u8 *)&vdp2_registers_changed)
#define COLOR_OFFSETS_CHANGED 4
#define OFFSET_REGISTERS ((u16 *)vdp2_color_offset_registers)
#define OFFSET_NBG0 1
#define OFFSET_NBG1 2
#define OFFSET_SPRITES 64

#define LEAVE_COLOR_OFFSET(LAYER_BIT) \
    REGISTERS_CHANGED |= COLOR_OFFSETS_CHANGED; \
    OFFSET_REGISTERS[0] &= ~(LAYER_BIT); \
    REGISTERS_CHANGED |= COLOR_OFFSETS_CHANGED; \
    OFFSET_REGISTERS[1] &= ~(LAYER_BIT);

void fade_in_begin(void) {
    fade_frames_left = FADE_FRAMES;
    fade_to_black = 0;
    color_offset_red = OFFSET_TO_BLACK;
    color_offset_green = OFFSET_TO_BLACK;
    color_offset_blue = OFFSET_TO_BLACK;
    vdp2_set_color_offset(LEVEL_SET, LEVEL_LAYERS, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
    vdp2_set_color_offset(FRONT_SET, LAYER_NBG3, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
}

/* The sprites keep their full brightness. The ending uses this and the next function to change the picture behind its
   text. */
void fade_in_begin_without_sprites(void) {
    fade_frames_left = FADE_FRAMES;
    fade_to_black = 0;
    LEAVE_COLOR_OFFSET(OFFSET_SPRITES)
}

void fade_out_begin_without_sprites(void) {
    fade_frames_left = FADE_FRAMES;
    fade_to_black = 1;
    LEAVE_COLOR_OFFSET(OFFSET_SPRITES)
}

/* Never called. */
void fade_exclude_main_layers(void) {
    LEAVE_COLOR_OFFSET(OFFSET_SPRITES)
    LEAVE_COLOR_OFFSET(OFFSET_NBG0)
    LEAVE_COLOR_OFFSET(OFFSET_NBG1)
}

void fade_out_begin(void) {
    fade_frames_left = FADE_FRAMES;
    fade_to_black = 1;
    color_offset_red = level_color_offset_red;
    color_offset_green = level_color_offset_green;
    color_offset_blue = level_color_offset_blue;
    vdp2_set_color_offset(LEVEL_SET, LEVEL_LAYERS, color_offset_red, color_offset_green, color_offset_blue);
    vdp2_set_color_offset(FRONT_SET, LAYER_NBG3, nbg3_color_offset, nbg3_color_offset, nbg3_color_offset);
}

/* Also moves the sliding picture behind the menus even when no fade is running. */
void fade_update(void) {
    UNDECLARED(menu_slide_step)();
    if (fade_frames_left == 0)
        return;

    fade_running = 1;
    --fade_frames_left;
    if (fade_held)
        return;

    if (!fade_to_black) {
        color_offset_red += FADE_STEP;
        color_offset_green += FADE_STEP;
        color_offset_blue += FADE_STEP;
        if (color_offset_red > level_color_offset_red)
            color_offset_red = level_color_offset_red;
        if (color_offset_green > level_color_offset_green)
            color_offset_green = level_color_offset_green;
        if (color_offset_blue > level_color_offset_blue)
            color_offset_blue = level_color_offset_blue;
        vdp2_add_color_offset(FRONT_SET, FADE_STEP_FRONT, FADE_STEP_FRONT, FADE_STEP_FRONT);
        vdp2_set_color_offset(LEVEL_SET, LEVEL_LAYERS, color_offset_red, color_offset_green, color_offset_blue);
        if (fade_frames_left == 0)
            fade_running = 0;
    } else {
        color_offset_red -= FADE_STEP;
        color_offset_green -= FADE_STEP;
        color_offset_blue -= FADE_STEP;
        if (color_offset_red < OFFSET_TO_BLACK)
            color_offset_red = OFFSET_TO_BLACK;
        if (color_offset_green < OFFSET_TO_BLACK)
            color_offset_green = OFFSET_TO_BLACK;
        if (color_offset_blue < OFFSET_TO_BLACK)
            color_offset_blue = OFFSET_TO_BLACK;
        vdp2_set_color_offset(LEVEL_SET, LEVEL_LAYERS, color_offset_red, color_offset_green, color_offset_blue);
        if (nbg3_color_offset > OFFSET_TO_BLACK + FADE_STEP_FRONT) {
            nbg3_color_offset -= FADE_STEP_FRONT;
            vdp2_set_color_offset(FRONT_SET, LAYER_NBG3, nbg3_color_offset, nbg3_color_offset, nbg3_color_offset);
        }
    }
}

void fade_out_and_wait(void) {
    if (reset_requested == 0) {
        s16 i = 0;
        s16 frames;

        fade_out_begin();
        frames = fade_frames_left;
        if (i < frames) {
            void (*step)(void) = fade_update;

        /* A loop statement compiles differently here. */
        next:
            step();
            i++;
            frame_change_wait();
            if (i < frames)
                goto next;
        }
    } else {
        vdp2_set_color_offset(LEVEL_SET, LEVEL_LAYERS, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
    }
}

void fade_in_and_wait(void) {
    s16 i;
    s16 frames;

    fade_in_begin();
    frames = fade_frames_left;
    for (i = 0; i < frames; i++) {
        fade_update();
        frame_change_wait();
    }
}
