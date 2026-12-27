#ifndef CONSOLE_H
#define CONSOLE_H

#include "types.h"

extern volatile u8 vblank_active;
extern u8 vblank_passed; /* level_frame clears it, and a 1 at the end means that the frame took too long */

/* BIOS vectors of the two interrupts, and their bits in the SCU's mask */
enum {
    VECTOR_VBLANK_START = 0x40,
    VECTOR_VBLANK_END = 0x41
};
#define VBLANK_INTERRUPTS 3

/* console/entry.c */
int main(void);

/* console/vblank.c */
void vblank_start_interrupt(void);
void vblank_end_interrupt(void);

/* console/leave_or_reset.c */
void file_library_on_error(void);

/* In assembly at the end of bosses/last_fight_backdrop.c */
int stack_pointer_set();

#endif
