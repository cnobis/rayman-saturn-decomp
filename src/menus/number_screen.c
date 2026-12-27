/* Never called. Picks a number from 1 to 30, which the label calls a level. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "menus.h"
#include "pad.h"
#include "text.h"

#define NUMBER_MAX 30

extern s8 number_screen_label[8];
extern u8 number_screen_color;
extern s16 chosen_number;

INCLUDE_ASM(main, number_screen_label);

s16 number_screen_frame(void) {
    u8 digits[12];
    s16 done;

    pad_read();
    UNDECLARED(vdp2_hide_nbg0)();
    UNDECLARED(vdp2_hide_nbg1)();
    text_draw(number_screen_label, 100, 100, 0, number_screen_color);
    UNDECLARED(number_to_text)(chosen_number, digits, 10);
    text_draw((s8 *)digits, 200, 100, 0, number_screen_color);
    if (pad_right(0) && menu_repeat_frames == 0)
        chosen_number++;
    else if (pad_left(0) && menu_repeat_frames == 0)
        chosen_number--;
    if (chosen_number > NUMBER_MAX)
        chosen_number = NUMBER_MAX;
    if (chosen_number <= 0)
        chosen_number = 1;
    if (++menu_repeat_frames >= 4)
        menu_repeat_frames = 0;
    done = pad_a(0) || pad_b(0);
    return done;
}

s16 number_screen_run(s16 number) {
    chosen_number = number;
    menu_repeat_frames = 0;
    UNDECLARED(run_screen)(number_screen_frame);
    return chosen_number;
}
