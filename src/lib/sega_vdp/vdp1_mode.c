#include "common.h"
#include "lib/sega_vdp.h"

extern s32 vdp1_screen_width;
extern s32 vdp1_screen_height;
extern s16 vdp1_screen_sizes[8][2]; /* width, height */
extern u16 vdp1_eight_bit_mode;
extern u16 vdp1_clear_color;
extern u16 vdp1_clear_left;
extern u16 vdp1_clear_top;
extern u16 vdp1_clear_right;
extern u16 vdp1_clear_bottom;
extern u16 vdp1_clear_start_packed; /* as written to EWLR and EWRR */
extern u16 vdp1_clear_end_packed;
extern u16 vdp1_mode_unread;        /* never read */

/* Clears the whole frame and starts the VDP1 on an empty command list, whose address is stored in *command_base. From
   then on each swap starts the drawing. Also sets frame_change_waits_for_drawing. Assembly, because it masks
   interrupts. */
INCLUDE_ASM(PROGRAM, vdp1_init_drawing);

/* mode is the TVM field of TVMR: 1 for 8-bit pixels, 2 for a frame buffer that can be rotated, 4 for a monitor with
   480 progressive lines. Any interlace but 0 makes the VDP1 draw every other line per frame, and 1 also doubles the
   height. */
void vdp1_set_mode(u16 mode, u16 size, u16 interlace) {
    vdp1_mode_value = mode & 7;
    VDP1_TVMR = mode & 7;
    if (size > 7)
        size = 0;
    vdp1_screen_width = vdp1_screen_sizes[size][0];
    vdp1_screen_height = vdp1_screen_sizes[size][1];
    if (interlace == 1)
        vdp1_screen_height = vdp1_screen_height * 2;
    if (mode == 1 || mode == 3)
        vdp1_eight_bit_mode = 1;
    else
        vdp1_eight_bit_mode = 0;
    if (interlace != 0)
        vdp1_interlace_bits = 8;
    else
        vdp1_interlace_bits = 0;
    vdp1_mode_unread = 0;
}

/* Never called. */
void display_get_settings(s16 *settings) {
    settings[0] = frame_change_mode;
    settings[1] = frame_change_early_write;
    settings[2] = frame_change_interval;
    settings[3] = vdp1_clear_color;
    settings[4] = vdp1_clear_left;
    settings[5] = vdp1_clear_top;
    settings[6] = vdp1_clear_right;
    settings[7] = vdp1_clear_bottom;
}

/* Both corners are inclusive. The registers count x in units of 8 pixels, or 16 with 8-bit pixels, and y in lines of
   one field. */
void vdp1_set_clear(u16 color, u16 left, u16 top, u16 right, u16 bottom) {
    vdp1_clear_color = color;
    vdp1_clear_left = left;
    vdp1_clear_top = top;
    vdp1_clear_right = right;
    vdp1_clear_bottom = bottom;
    VDP1_EWDR = color;
    if (vdp1_eight_bit_mode != 0)
        left >>= 4;
    else
        left >>= 3;
    if (vdp1_interlace_bits != 0)
        top >>= 1;
    vdp1_clear_start_packed = (left << 9) + top;
    VDP1_EWLR = vdp1_clear_start_packed;
    right++;
    if (vdp1_eight_bit_mode != 0)
        right >>= 4;
    else
        right >>= 3;
    if (vdp1_interlace_bits != 0)
        bottom >>= 1;
    vdp1_clear_end_packed = (right << 9) + bottom;
    VDP1_EWRR = vdp1_clear_end_packed;
}

/* Never called. */
void vdp1_wait_for_end(void) {
    while (!(VDP1_EDSR & EDSR_DRAWING_ENDED))
        ;
}

/* FBCR's EOS bit. High-speed shrink samples only the even columns of a sprite, or the odd ones if this is on. */
void vdp1_set_shrink_pixels(s32 on) {
    if (on)
        vdp1_frame_change_value = 0x10;
    else
        vdp1_frame_change_value = 0;
}
