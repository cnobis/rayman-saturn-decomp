#include "common.h"
#include "console.h"
#include "game.h"
#include "lib/bios.h"
#include "lib/sega_cd.h"
#include "lib/sega_file.h"
#include "pad.h"

#define PAD_RESET (PAD_A | PAD_B | PAD_C | PAD_START)

extern s16 console_exit_requested;

/* Called by exit_check_interrupt at the end of every vblank. The game is left for the console's own menu when the lid
   is open or the drive is busy without reporting a position. A, B, C and Start together do the same in the front end,
   but during a game they reset it to the title.

   level_frame reads cd_drive_status as well to find out whether the track has ended. */
void console_check_exit_and_reset(void) {
    cd_command_get_status(&cd_drive_status);
    if (cd_drive_status.status == CD_STATUS_OPEN)
        console_exit_requested = 1;
    if (cd_drive_status.status == CD_STATUS_BUSY && cd_drive_status.position.all == -1
        && cd_drive_status.sector == 0xFFFFFF)
        console_exit_requested = 1;
    if (console_exit_requested) {
        /* The new handler for the end of vblank does not come through here again. */
        SYS_CHGSCUIM(-1, VBLANK_INTERRUPTS);
        SYS_SETUINT(VECTOR_VBLANK_START, vblank_start_interrupt);
        SYS_SETUINT(VECTOR_VBLANK_END, vblank_end_interrupt);
        SYS_CHGSCUIM(~VBLANK_INTERRUPTS, 0);
        SYS_EXECDMP();
    }
    if ((pad_held & PAD_RESET) == PAD_RESET) {
        if (front_end_active == 1)
            console_exit_requested = 1;
        else
            reset_requested = 1;
    }
    vblank_end_interrupt();
}

/* The error callback set by file_system_start. A disc that cannot be read ends the game. */
void file_library_on_error(void) {
    file_set_error_callback(0, 0);
    console_exit_requested = 1;
}
