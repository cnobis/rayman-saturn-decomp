/* The vblank interrupts are entered through the assembly stubs at the end of this file. machine_init installs
   vblank_start_interrupt and exit_check_interrupt. The second one calls console_check_exit_and_reset, which in turn
   runs vblank_end_interrupt. */
#include "common.h"
#include "console.h"
#include "lib/bios.h"
#include "lib/sega_pad.h"
#include "lib/sega_vdp.h"
#include "pad.h"

void vblank_start_handler(void);
void vblank_end_handler(void);

/* Never called. It bypasses the stubs. */
void vblank_install_handlers(void) {
    SYS_CHGSCUIM(-1, VBLANK_INTERRUPTS);
    SYS_SETUINT(VECTOR_VBLANK_START, vblank_start_handler);
    SYS_SETUINT(VECTOR_VBLANK_END, vblank_end_handler);
    SYS_CHGSCUIM(~VBLANK_INTERRUPTS, 0);
}

/* Never called. It clears a word that is never read. */
INCLUDE_ASM(main, func_06010210);

void vblank_start_handler(void) {
    vblank_active = 1;
    vblank_passed = 1;
    display_vblank_start();
}

/* REQUEST_PAD reads two bytes of buttons from one port. The result is in pad_port_records by the next frame. */
void vblank_end_handler(void) {
    display_vblank_end();
    vblank_active = 0;
    if (pad_request_type == REQUEST_PAD)
        pad_ports_init(PORTS_READ_PADS, 1, 0, 2, (u8 *)&pad_port_records, 0);
    else if (pad_request_type == REQUEST_CLOCK)
        pad_ports_init(PORTS_READ_CLOCK_AND_PADS, 0, 0, 0, 0, 0);
    else
        pad_ports_init(PORTS_READ_STATUS, 0, 0, 0, 0, 0);
}

/* The stubs save r0, MACH, MACL and PR around the call. */
INCLUDE_ASM(main, vblank_start_interrupt);
INCLUDE_ASM(main, exit_check_interrupt);
INCLUDE_ASM(main, vblank_end_interrupt);
