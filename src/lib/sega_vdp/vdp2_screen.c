/* The back screen and the screen mode. The movie player keeps the mode that the game has set. */
#include "common.h"
#include "lib/bios.h"
#include "lib/sega_vdp.h"

/* The horizontal resolutions of 352 and 704 need the faster system clock. */
#define SET_CLOCK(n) \
    if (clock != n)  \
        SYS_CHGSYSCK(n);

/* One color for the whole screen or one per line. Any other number of lines is ignored. at is the address in VDP2
   memory that the colors are copied to. */
void vdp2_set_back_colors(u32 at, u16 lines, s32 colors) {
    if (lines == 1 || lines == display_height) {
        vdp2_scroll_registers.back_colors = at & 0x7FFFF;
        UNDECLARED(copy_halfwords)(vdp2_scroll_registers.back_colors | VDP2_MEMORY, colors, lines * 2);
        vdp2_scroll_registers.back_colors >>= 1;
        if (lines != 1)
            vdp2_scroll_registers.back_colors |= 0x80000000;
        if (vdp2_registers_pending == PENDING_NOTHING)
            vdp2_registers_pending = PENDING_REGISTERS;
    }
}

#ifndef PROGRAM_cpk
/* height: 0 to 2 for 224, 240 or 256 lines.

   interlace: 0 for none, 2 to show each line in both fields, 3 to double the number of lines.

   width: 0 to 3 for 320, 352, 640 or 704 pixels. 4 to 7 are the same widths with 480 progressive lines, which a
   television can't show. */
void vdp2_set_screen_mode(u8 interlace, u8 height, u8 width) {
    s32 clock;

    clock = SYS_GETSYSCK;
    vdp2_screen_registers.screen_mode &= 0xFFFF ^ 0x30;
    switch (height) {
    case 0:
        display_height = 224;
        break;
    case 1:
        display_height = 240;
        vdp2_screen_registers.screen_mode |= 0x10;
        break;
    case 2:
        display_height = 256;
        vdp2_screen_registers.screen_mode |= 0x20;
        break;
    }
    vdp2_screen_registers.screen_mode &= 0xFFFF ^ 0xC0;
    switch (interlace) {
    case 0:
        break;
    case 2:
        vdp2_screen_registers.screen_mode |= 0x80;
        break;
    case 3:
        display_height *= 2;
        vdp2_screen_registers.screen_mode |= 0xC0;
        break;
    }
    vdp2_screen_registers.screen_mode &= 0xFFFF ^ 0xF;
    switch (width) {
    case 0:
        SET_CLOCK(0)
        display_width = 320;
        break;
    case 1:
        SET_CLOCK(1)
        display_width = 352;
        vdp2_screen_registers.screen_mode |= 1;
        break;
    case 2:
        SET_CLOCK(0)
        display_width = 640;
        vdp2_screen_registers.screen_mode |= 2;
        break;
    case 3:
        SET_CLOCK(1)
        display_width = 704;
        vdp2_screen_registers.screen_mode |= 3;
        break;
    case 4:
        SET_CLOCK(0)
        display_width = 320;
        display_height = 480;
        vdp2_screen_registers.screen_mode |= 4;
        break;
    case 5:
        SET_CLOCK(1)
        display_width = 352;
        display_height = 480;
        vdp2_screen_registers.screen_mode |= 5;
        break;
    case 6:
        SET_CLOCK(0)
        display_width = 640;
        display_height = 480;
        vdp2_screen_registers.screen_mode |= 6;
        break;
    case 7:
        SET_CLOCK(1)
        display_width = 704;
        display_height = 480;
        vdp2_screen_registers.screen_mode |= 7;
        break;
    }
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}
#endif
