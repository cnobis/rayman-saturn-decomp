#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/sega_vdp.h"

void run_screen(s16 (*frame)(void)) {
    s16 done;

    do {
        draw_list_begin();
        done = frame();
        draw_list_end();
        frame_change_wait();
    } while (done == 0 && reset_requested == 0);
}

/* For ending_pictures_show. The second command list is at its far address. A reset does not end this loop. */
void run_screen_far_list(s16 (*frame)(void)) {
    s16 done;

    do {
        draw_list_begin_far();
        done = frame();
        draw_list_end_far();
        frame_change_wait();
    } while (done == 0);
}
