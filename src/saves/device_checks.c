/* Checks of the save device and the questions and messages that go with them. The internal memory is device 0 and a
   cartridge device 1. save_check_all runs before the save menu.

   Each question or message is a separate screen. Its frame function is a callback for run_screen and returns 1 when the
   screen is done. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "menus.h"
#include "pad.h"
#include "saves.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

enum {
    DEVICE_CONSOLE = 0,
    DEVICE_CARTRIDGE = 1
};

/* question_choice */
enum {
    ANSWER_YES = 1,
    ANSWER_NO = 2
};

/* Indices of save_message_texts. Texts 2 and 7 are never shown. */
enum {
    ASK_CARTRIDGE = 0,
    MESSAGE_INSERT_CARTRIDGE = 1,
    ASK_FORMAT = 3,
    MESSAGE_NOT_FORMATTED = 4,
    MESSAGE_ONE_FITS = 5,
    MESSAGE_NONE_FITS = 6,
    MESSAGE_CARTRIDGE_CHANGED = 8,
    ASK_ERASE = 9,
    ASK_OVERWRITE = 10,
    ASK_LEAVE_GAME = 11,
    MESSAGE_PLUG_IN_PAD = 12, /* the text names another console's pad */
    MESSAGE_SAVE_LOST = 13,
    MESSAGE_SAVE_FAILED = 14,
    MESSAGE_TWO_FIT = 15
};

/* in frames, so that a button held from the last screen does not count */
#define FRAMES_BEFORE_BUTTONS 10

#define SMALL_FONT 2

extern s8 *save_message_texts[16];
extern u8 save_message_number;
extern u8 save_message_bottom_shown; /* the line that asks for a button */
extern u8 save_check_again;          /* set by a check to start over with the first one */
extern u8 save_check_again_copy;     /* never read */
extern s8 save_question_first_answer[];
extern s8 save_question_second_answer[];
extern s8 save_message_bottom_text[];

#define SHOW(FRAME) UNDECLARED(run_screen)(FRAME)

/* A held direction repeats every six frames. */
void save_question_move_choice(void) {
    if (pad_down(0) && menu_repeat_frames == 0) {
        if (++question_choice <= ANSWER_NO)
            sound_play(SOUND_MENU_MOVES);
    } else if (pad_up(0) && menu_repeat_frames == 0) {
        if (--question_choice != 0)
            sound_play(SOUND_MENU_MOVES);
    }
    if (question_choice > ANSWER_NO)
        question_choice = ANSWER_NO;
    if (question_choice == 0)
        question_choice = ANSWER_YES;
    if (++menu_repeat_frames > 5)
        menu_repeat_frames = 0;
}

INCLUDE_ASM(main, save_question_first_answer);

s16 save_question_frame(void) {
    s16 done = 0;

    UNDECLARED(fade_update)();
    UNDECLARED(menu_stub)();
    UNDECLARED(menu_slide_step)();
    text_draw(save_message_texts[save_message_number], 160, 124, SMALL_FONT, 0);
    text_draw(save_question_first_answer, 160, 157, SMALL_FONT, 0);
    text_draw(save_question_second_answer, 160, 179, SMALL_FONT, 0);
    UNDECLARED(save_question_mark_draw)();
    save_question_move_choice();
    pad_read();
    if (button_wait_frames != 0)
        button_wait_frames--;
    done = pad_a_or_c() && button_wait_frames == 0;
    if (done)
        sound_play(SOUND_MENU_CHOOSES);
    return done;
}

INCLUDE_ASM(main, save_message_bottom_text);

s16 save_message_frame(void) {
    s16 done = 0;

    UNDECLARED(fade_update)();
    UNDECLARED(menu_stub)();
    UNDECLARED(menu_slide_step)();
    text_draw(save_message_texts[save_message_number], 160, 119, SMALL_FONT, 0);
    if (save_message_bottom_shown)
        text_draw(save_message_bottom_text, 160, 199, SMALL_FONT, 0);
    pad_read();
    if (button_wait_frames != 0)
        button_wait_frames--;
    done = pad_a_or_c() && button_wait_frames == 0;
    return done;
}

/* For a message that closes by itself after button_wait_frames */
s16 save_timed_message_frame(void) {
    s16 done = 0;

    UNDECLARED(fade_update)();
    UNDECLARED(menu_stub)();
    UNDECLARED(text_draw)(save_message_texts[save_message_number], 160, 129, SMALL_FONT, 0);
    pad_read();
    if (button_wait_frames)
        button_wait_frames--;
    if (always_one_first()) {
        done = 0;
        if (button_wait_frames == 0)
            done = 1;
    }
    return done;
}

/* A stub. The message about a changed cartridge never comes up. */
s16 save_cartridge_changed(void) {
    return 0;
}

s16 save_check_device_missing(void) {
    return save_device_is_absent();
}

s16 save_check_device_unformatted(void) {
    return save_device_is_unusable();
}

/* Never called. */
s32 save_always_three(void) {
    return 3;
}

s16 save_cartridge_still_changed(void) {
    return 0;
}

void save_check_format_device(void) {
    UNDECLARED(save_device_format)();
}

/* Never called. */
void save_show_cartridge_changed(void) {
    if (save_cartridge_changed()) {
        UNDECLARED(fade_out_and_wait)();
        UNDECLARED(fade_in_begin)();
        while (save_cartridge_still_changed()) {
            save_message_number = MESSAGE_CARTRIDGE_CHANGED;
            save_message_bottom_shown = 0;
            SHOW(save_message_frame);
        }
        UNDECLARED(fade_out_and_wait)();
        UNDECLARED(fade_in_begin)();
    }
}

void save_check_after_screen(void) {
}

/* Never called. */
void save_check_note_missing(void) {
    if (save_check_device_missing())
        save_check_again = 1;
    else
        save_check_again = 0;
}

/* A player who says that there is a cartridge is asked to insert it, and the checks start over. Without one the game
   uses the internal memory. */
void save_check_device(void) {
    if (!save_check_device_missing())
        return;
    save_message_number = ASK_CARTRIDGE;
    menu_repeat_frames = 0;
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    question_choice = ANSWER_NO;
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_QUESTIONS);
    SHOW(save_question_frame);
    while (pad_held)
        pad_read();
    save_check_after_screen();
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    if (save_check_again)
        return;
    if (question_choice == ANSWER_YES) {
        save_message_number = MESSAGE_INSERT_CARTRIDGE;
        save_message_bottom_shown = 0;
        SHOW(save_message_frame);
        while (pad_held)
            pad_read();
        save_check_again = 1;
        save_check_after_screen();
    } else
        save_device = DEVICE_CONSOLE;
}

/* After formatting, the checks start over. If the player refuses, usable_save_count becomes 0 and saving is off. */
void save_check_format(void) {
    if (!save_check_device_unformatted())
        return;
    save_message_number = ASK_FORMAT;
    menu_repeat_frames = 0;
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    question_choice = ANSWER_NO;
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_QUESTIONS);
    SHOW(save_question_frame);
    while (pad_held)
        pad_read();
    save_check_after_screen();
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    if (save_check_again)
        return;
    if (question_choice == ANSWER_NO) {
        save_message_number = MESSAGE_NOT_FORMATTED;
        save_message_bottom_shown = 1;
        SHOW(save_message_frame);
        while (pad_held)
            pad_read();
        save_check_after_screen();
        usable_save_count = 0;
    } else {
        save_check_format_device();
        save_check_again = 1;
    }
}

/* Warns the player if the device cannot hold three games. Existing saves count towards the three. */
void save_check_space(void) {
    u8 unused[8]; /* part of the original's stack frame */

    UNDECLARED(save_count_usable_slots)();
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_QUESTIONS);
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    if (usable_save_count == 0) {
        save_message_number = MESSAGE_NONE_FITS;
        save_message_bottom_shown = 1;
        SHOW(save_message_frame);
        while (pad_held)
            pad_read();
    } else {
        if (usable_save_count > 2)
            return;
        if (usable_save_count == 1)
            save_message_number = MESSAGE_ONE_FITS;
        else
            save_message_number = MESSAGE_TWO_FIT;
        save_message_bottom_shown = 1;
        SHOW(save_message_frame);
        while (pad_held)
            pad_read();
    }
    save_check_after_screen();
}

/* Never called. */
void save_stub(void) {
}

/* If a cartridge is inserted, the player first chooses between the two devices. */
void save_check_all(void) {
    save_device = DEVICE_CARTRIDGE;
    if (!save_device_is_absent())
        UNDECLARED(save_device_question_run)();
    else
        save_device = DEVICE_CONSOLE;
    do {
        usable_save_count = 3;
        save_check_again = 0;
        save_check_device();
        if (reset_requested)
            return;
        if (!save_check_again && usable_save_count)
            save_check_format();
        if (!save_check_again && usable_save_count)
            save_check_after_screen();
        save_check_again_copy = save_check_again;
        if (!save_check_again && usable_save_count)
            save_check_space();
        if (!save_check_again && usable_save_count)
            save_check_after_screen();
    } while (save_check_again);
}

/* Called after a failed save. The free space is not checked again. */
void save_check_after_failure(void) {
    while (!reset_requested) {
        save_check_again = 0;
        save_check_device();
        if (!save_check_again && usable_save_count)
            save_check_format();
        if (!save_check_again && usable_save_count)
            save_check_after_screen();
        if (!save_check_again)
            break;
    }
}

/* Never called. */
void save_show_plug_in_pad(void) {
    UNDECLARED(message_stub)();
    if (fade_frames_left == 0)
        UNDECLARED(fade_in_begin)();
    save_message_number = MESSAGE_PLUG_IN_PAD;
    save_message_bottom_shown = 1;
    SHOW(save_timed_message_frame);
    UNDECLARED(fade_out_and_wait)();
}

void save_show_failed_message(void) {
    save_message_number = MESSAGE_SAVE_FAILED;
    save_message_bottom_shown = 0;
    SHOW(save_message_frame);
    while (pad_held)
        pad_read();
}

/* The answer is left in question_choice. */
void save_ask_erase(void) {
    save_message_number = ASK_ERASE;
    menu_repeat_frames = 0;
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    question_choice = ANSWER_NO;
    UNDECLARED(sprite_fade_out_and_wait)();
    SHOW(save_question_frame);
    while (pad_held)
        pad_read();
    UNDECLARED(sprite_fade_out_and_wait)();
}

/* Asks before saving on the map or copying in the save menu overwrites a save. */
s32 save_ask_write(void) {
    save_message_number = ASK_OVERWRITE;
    menu_repeat_frames = 0;
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    question_choice = ANSWER_YES;
    if (!reset_requested)
        SHOW(save_question_frame);
    while (pad_held)
        pad_read();
    return question_choice == ANSWER_YES;
}

/* Never called. */
s32 save_ask_leave_game(void) {
    save_message_number = ASK_LEAVE_GAME;
    menu_repeat_frames = 0;
    button_wait_frames = FRAMES_BEFORE_BUTTONS;
    question_choice = ANSWER_NO;
    fade_out_and_wait();
    fade_in_begin();
    SHOW(save_question_frame);
    fade_out_and_wait();
    fade_in_begin();
    return question_choice == ANSWER_YES;
}

/* Never called. */
void save_show_save_lost(void) {
    fade_out_and_wait();
    save_message_number = MESSAGE_SAVE_LOST;
    save_message_bottom_shown = 0;
    fade_in_begin();
    SHOW(save_message_frame);
    fade_out_and_wait();
    fade_in_begin();
}
