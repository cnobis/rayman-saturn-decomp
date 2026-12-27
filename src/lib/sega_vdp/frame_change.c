/* Swaps the two frame buffers of the VDP1 at vblank. The VDP1 draws into one while the other is on the screen.

   The main loop calls frame_change_wait when a frame is complete. display_vblank_start then sends the VDP2 registers
   and display_vblank_end swaps the buffers, which keeps sprites and scroll layers in step. If the VDP1 is still
   drawing and frame_change_waits_for_drawing is set, only the swap is put off. The scroll layers are then ahead of
   the sprites until it happens. */
#include "common.h"
#include "lib/sega_vdp.h"

/* frame_change_mode */
enum {
    CHANGE_EACH_VBLANK = 0,
    CHANGE_AT_INTERVAL = 1,       /* every frame_change_interval vblanks, if requested */
    CHANGE_WHEN_ASKED = 2,
    CHANGE_WHEN_ASKED_CLEARED = 3 /* the VDP1 also erases the frame during vblank */
};

/* Special arguments of frame_change_set_interval. The last one is a flag that is added to a normal interval. */
#define INTERVAL_WHEN_ASKED 0xFFFF
#define INTERVAL_WHEN_ASKED_CLEARED 0xFFFE
#define INTERVAL_NOT_CLEARED_EARLY 0x8000

/* With FBCR at 0 the VDP1 swaps and erases by itself at every vblank. */
#define FBCR_CLEAR 2
#define FBCR_CHANGE 3
#define FBCR_EVEN_LINES 8 /* interlaced: draw only the even or only the odd lines */
#define FBCR_ODD_LINES 12
#define TVMR_CLEAR_IN_VBLANK 8
#define TVSTAT_ODD_FIELD 2

extern volatile s32 frame_change_requested;
extern volatile s32 frame_change_delayed; /* the swap waits for the VDP1 to finish drawing */
extern s32 frame_change_vblank_count;     /* counts up to frame_change_interval */
extern s32 frame_change_active_mode;      /* frame_change_mode of the swap that this vblank began (else 0) */

extern s32 frame_change_unread; /* never read */

/* The interval is in vblanks. 0 and 1 swap at every vblank, whether a frame was requested or not. */
void frame_change_set_interval(u16 interval) {
    if (interval == INTERVAL_WHEN_ASKED) {
        frame_change_mode = CHANGE_WHEN_ASKED;
        frame_change_early_write = 0;
        VDP1_FBCR = vdp1_frame_change_value | FBCR_CHANGE;
        frame_change_interval = interval;
        return;
    }
    if (interval == INTERVAL_WHEN_ASKED_CLEARED) {
        frame_change_mode = CHANGE_WHEN_ASKED_CLEARED;
        frame_change_early_write = 0;
        VDP1_FBCR = vdp1_frame_change_value | FBCR_CHANGE;
        frame_change_interval = interval;
        return;
    }
    if (interval & INTERVAL_NOT_CLEARED_EARLY)
        frame_change_early_write = 0;
    else
        frame_change_early_write = 1;
    interval &= 0x7FFF;
    /* 0 and 1 are separate cases in the original. */
    switch (interval) {
    default:
        frame_change_mode = CHANGE_AT_INTERVAL;
        break;
    case 0:
        frame_change_mode = CHANGE_EACH_VBLANK;
        break;
    case 1:
        frame_change_mode = CHANGE_EACH_VBLANK;
        break;
    }
    frame_change_interval = interval;
    if (frame_change_mode == CHANGE_EACH_VBLANK)
        VDP1_FBCR = vdp1_frame_change_value;
    else
        VDP1_FBCR = vdp1_frame_change_value | FBCR_CHANGE;
}

/* Main loops call this at the end of each frame. It returns at once if the interval is 0. */
void frame_change_wait(void) {
    if (frame_change_interval != 0) {
        frame_change_requested = 1;
        while (frame_change_requested != 0)
            ;
        while (frame_change_delayed != 0)
            ;
    }
}

void frame_change_init(void) {
    frame_change_mode = CHANGE_EACH_VBLANK;
    frame_change_early_write = 1;
    frame_change_interval = 0;
    frame_change_vblank_count = 0;
    frame_change_requested = 0;
    frame_change_delayed = 0;
    frame_change_unread = 0;
    frame_change_active_mode = 0;
}

/* Called at the start of vblank. In CHANGE_AT_INTERVAL the count restarts even if no frame was requested, so a frame
   that comes one vblank too late waits for another full interval. */
void display_vblank_start(void) {
    if (frame_change_mode == CHANGE_WHEN_ASKED) {
        if (frame_change_requested != 0) {
            vdp2_write_pending();
            frame_change_active_mode = CHANGE_WHEN_ASKED;
        }
    } else if (frame_change_mode == CHANGE_WHEN_ASKED_CLEARED) {
        if (frame_change_requested != 0) {
            VDP1_TVMR = vdp1_mode_value | TVMR_CLEAR_IN_VBLANK;
            VDP1_FBCR = vdp1_frame_change_value | FBCR_CHANGE;
            vdp2_write_pending();
            frame_change_active_mode = CHANGE_WHEN_ASKED_CLEARED;
        }
    } else if (frame_change_mode == CHANGE_EACH_VBLANK) {
        vdp2_write_pending();
        frame_change_requested = 0;
    } else {
        frame_change_vblank_count++;
        if (frame_change_early_write == 1 && frame_change_interval - 1 <= frame_change_vblank_count)
            VDP1_FBCR = vdp1_frame_change_value | FBCR_CLEAR;
        if (frame_change_interval <= frame_change_vblank_count) {
            if (frame_change_requested != 0) {
                vdp2_write_pending();
                frame_change_active_mode = CHANGE_AT_INTERVAL;
            }
            frame_change_vblank_count = 0;
        }
    }
}

/* Called at the end of vblank. A swap that waits for the VDP1 keeps frame_change_active_mode and is tried again at
   the next vblank. An interlaced frame isn't swapped here, only its next set of lines is chosen. */
void display_vblank_end(void) {
    if (vdp1_interlace_bits != 0) {
        if (VDP2_TVSTAT & TVSTAT_ODD_FIELD)
            VDP1_FBCR = vdp1_frame_change_value | FBCR_ODD_LINES;
        else
            VDP1_FBCR = vdp1_frame_change_value | FBCR_EVEN_LINES;
        frame_change_active_mode = 0;
        frame_change_requested = 0;
    } else if (frame_change_active_mode != 0) {
        if (frame_change_active_mode == CHANGE_WHEN_ASKED && frame_change_waits_for_drawing != 0
            && (VDP1_EDSR & EDSR_DRAWING_ENDED) == 0) {
            frame_change_delayed = 1;
        } else {
            if (frame_change_active_mode == CHANGE_WHEN_ASKED_CLEARED)
                VDP1_TVMR = vdp1_mode_value;
            else
                VDP1_FBCR = vdp1_frame_change_value | FBCR_CHANGE;
            frame_change_active_mode = 0;
            frame_change_delayed = 0;
        }
        frame_change_requested = 0;
    }
}
