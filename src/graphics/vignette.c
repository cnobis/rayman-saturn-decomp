/* A vignette is a full-screen still, such as the one shown while a world loads. The CPU writes it straight into the
   VDP1's frame buffer. Until vignette_restore_layers the two frame buffers no longer swap by themselves. */
#include "common.h"
#include "effects.h"
#include "graphics.h"
#include "loading.h"
#include "transitions.h"

#define LINE_WORDS 512
#define BORDER_COLOR 0x8000 /* black with the RGB bit, since 0 is transparent */

#define PIXEL(ROW, COLUMN) ((u16 *)frame_buffer_address)[(ROW) * LINE_WORDS + (COLUMN)]

/* vignette_load has left the picture in work_buffer. */
void vignette_draw_centered(void) {
    s16 left;
    s16 top;
    s16 row;
    s16 column;
    s16 *picture;

    picture = (s16 *)work_buffer;
    left = (SCREEN_WIDTH - picture_width) / 2;
    top = (SCREEN_HEIGHT - picture_height) / 2;
    for (row = 0; row < top; row++)
        for (column = 0; column < SCREEN_WIDTH; column++)
            PIXEL(row, column) = BORDER_COLOR;
    for (row = 0; row < picture_height; row++) {
        for (column = 0; column < left; column++)
            PIXEL(row + top, column) = BORDER_COLOR;
        for (column = 0; column < picture_width; column++)
            PIXEL(row + top, column + left) = picture[column + row * picture_width];
        for (column = picture_width + left; column < SCREEN_WIDTH; column++)
            PIXEL(row + top, column) = BORDER_COLOR;
    }
    for (row = picture_height + top; row < SCREEN_HEIGHT; row++)
        for (column = 0; column < SCREEN_WIDTH; column++)
            PIXEL(row, column) = BORDER_COLOR;
}

/* Clears the screen with an empty command list and moves the sprites in front of the scroll layers. RGB pixels, as in
   a vignette, take the priority of LAYER_SPRITES. */
void vignette_prepare_screen(void) {
    vdp1_frame_change_register = &VDP1_FBCR;
    vdp1_tv_mode_register = &VDP1_TVMR;
    vdp1_set_clear(BORDER_COLOR, 0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
    vdp1_wait_draw_end();
    dots_drawing_on = 0;
    draw_list_begin();
    CALLED_AS(void (*)(), draw_list_end)();
    frame_change_wait();
    frame_change_wait();
    vdp1_set_clear(0, 0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
    vdp2_set_priority(LAYER_SPRITES_SECOND, 7);
    vdp2_set_priority(LAYER_NBG0, 0);
    vdp2_set_priority(LAYER_SPRITES, 6);
    vdp2_set_priority(LAYER_NBG1, 4);
    *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
}

/* From front to back: text and status display, NBG3, objects, tiles, background sprites, background layer */
#define SET_LEVEL_PRIORITIES \
    vdp2_set_priority(LAYER_SPRITES_SECOND, 7); \
    vdp2_set_priority(LAYER_NBG3, 6); \
    vdp2_set_priority(LAYER_SPRITES_THIRD, 5); \
    vdp2_set_priority(LAYER_NBG0, 4); \
    vdp2_set_priority(LAYER_SPRITES, 3); \
    vdp2_set_priority(LAYER_NBG1, 2);

/* Never called. */
void vignette_restore_layers_unused(void) {
    *vdp1_frame_change_register = FRAME_CHANGE_EACH_VBLANK;
    SET_LEVEL_PRIORITIES
    frame_change_wait();
}

/* A new world is entered with a transition that starts from the vignette, so its image is built here as well. */
void vignette_show_for_loading(void) {
    vignette_prepare_screen();
    vignette_draw_centered();
    *vdp1_tv_mode_register = FRAME_CLEAR_IN_VBLANK;
    *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
    frame_change_wait();
    *vdp1_tv_mode_register = 0;
    if (new_world_loaded) {
        vignette_draw_centered();
        transition_picture_type = TRANSITION_FROM_VIGNETTE;
        CALLED_AS(int (*)(), transition_draw_picture)(1);
        transition_requested = 1;
    }
}

/* Fills both frame buffers. The vignette stays until something else is drawn. */
void vignette_show(void) {
    vignette_prepare_screen();
    vignette_draw_centered();
    *vdp1_tv_mode_register = FRAME_CLEAR_IN_VBLANK;
    *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
    vdp1_wait_draw_end();
    frame_change_wait();
    *vdp1_tv_mode_register = 0;
    vignette_draw_centered();
    *vdp1_tv_mode_register = FRAME_CLEAR_IN_VBLANK;
    *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
    frame_change_wait();
    *vdp1_tv_mode_register = 0;
}

void vdp2_set_level_priorities(void) {
    SET_LEVEL_PRIORITIES
}

void vignette_restore_layers(void) {
    *vdp1_frame_change_register = FRAME_CHANGE_EACH_VBLANK;
    SET_LEVEL_PRIORITIES
    frame_change_wait();
}
