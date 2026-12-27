#include "common.h"
#include "graphics.h"
#include "lib/libc.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"

#define START_LINE_Y 67
#define OPTIONS_LINE_Y 188

extern u8 start_menu_start_text[8];
extern u8 start_menu_options_text[10];

INCLUDE_ASM(main, start_menu_start_text);

/* The text boxes are set up, but start_menu_draw does not use them. */
void start_menu_begin(void) {
    memcpy(text_lines[1].text, start_menu_start_text, 48);
    text_lines[1].text_x = 160;
    text_lines[1].text_y = START_LINE_Y;
    text_lines[1].font = 0;
    text_lines[1].boxed_empty = 1;
    text_lines[1].boxed = 1;
    text_lines[1].color = 11;
    text_box_measure(&text_lines[1]);
    memcpy(text_lines[2].text, start_menu_options_text, 48);
    text_lines[2].text_x = 160;
    text_lines[2].text_y = OPTIONS_LINE_Y;
    text_lines[2].font = 0;
    text_lines[2].boxed_empty = 1;
    text_lines[2].boxed = 1;
    text_lines[2].color = 11;
    text_box_measure(&text_lines[2]);
    menu_cursor_row = 1;
    NO_DIRECTION_HELD = 1;
    direction_held_frames = 0;
    direction_hold_max = 100;
    direction_repeat_delay = 12;
    cursor_repeat_period = 6;
    start_menu_choice = 0;
}

/* Start always means the first line. A and C take the one under the cursor. */
void start_menu_read_pad(void) {
    if (pad_up(0) && !pad_left(0) && !pad_right(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        if (menu_cursor_row > 1)
            menu_cursor_row--;
        else
            menu_cursor_row = 2;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (pad_down(0) && !pad_left(0) && !pad_right(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        if (menu_cursor_row <= 1)
            menu_cursor_row++;
        else
            menu_cursor_row = 1;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (!pad_down(0) && !pad_up(0) && !pad_right(0) && !pad_left(0)) {
        NO_DIRECTION_HELD = 1;
        direction_held_frames = 0;
    } else {
        NO_DIRECTION_HELD = 0;
    }
    if (UNDECLARED(pad_start_flag)()) {
        D_060A703C = 0;
        start_menu_choice = 1;
        sound_play(SOUND_MENU_CHOOSES);
    }
    if (pad_a_or_c()) {
        if (menu_cursor_row == 1) {
            D_060A703C = 0;
            start_menu_choice = 1;
            sound_play(SOUND_MENU_CHOOSES);
        } else if (menu_cursor_row == 2) {
            D_060A703C = 0;
            start_menu_choice = 2;
            sound_play(SOUND_MENU_CHOOSES);
        }
    }
    while (pad_a_or_c() || UNDECLARED(pad_b_live)() || UNDECLARED(pad_start_flag)()) {
        MENU_WAIT_FRAME(start_menu_draw);
    }
}

void start_menu_draw(void) {
    COUNT_HELD_DIRECTION();
    D_0608FB2C = 1;
    switch (menu_cursor_row) {
    case 1:
        UNDECLARED(text_draw_running_colors)(start_menu_start_text, 160, START_LINE_Y, 0, 16);
        UNDECLARED(text_draw)(start_menu_options_text, 160, OPTIONS_LINE_Y, 0, 11);
        break;
    case 2:
        UNDECLARED(text_draw)(start_menu_start_text, 160, START_LINE_Y, 0, 11);
        UNDECLARED(text_draw_running_colors)(start_menu_options_text, 160, OPTIONS_LINE_Y, 0, 16);
        break;
    }
}
