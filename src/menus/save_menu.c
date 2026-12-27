#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/libc.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "saves.h"
#include "sound.h"
#include "world_map.h"

#define SAVE_COUNT 3

#define CURRENT_LETTER ((s8 *)SAVE_NAME(menu_cursor_row) + save_name_letter - 1)

/* takes the player back to the previous letter. save_menu_draw has a sprite for it */
#define LETTER_BACK '~'

extern s16 D_060ABCD4; /* never read */
extern s16 D_060ABCF0; /* never read */

extern s16 save_name_letter;     /* 1 to 3 */
extern s16 save_name_last_taken; /* set with the third letter (one frame before save_name_complete) */
extern s16 save_name_may_blink;  /* no direction is held */
extern s16 save_name_blink_count;
extern s16 save_name_letter_pitch;

extern u8 save_name_start_text[4];         /* for a new game */
extern u8 save_erased_name_text[4];
extern u8 save_menu_command_first_text[4]; /* for sound_driver_command */
extern u8 save_menu_command_second_text[6];

void save_menu_begin(void) {
    menu_item_count = ACTION_START;
    menu_cursor_row = 1;
    save_menu_action = ACTION_START;
    D_060ABCD4 = usable_save_count + 1;
    NO_DIRECTION_HELD = 1;
    direction_held_frames = 0;
    direction_hold_max = 100;
    map_save_requested = 0;
    direction_repeat_delay = 12;
    cursor_repeat_period = 6;
    menu_text_x = 40;
    save_menu_done = 0;
    UNDECLARED(save_count_usable_slots)();
}

void save_menu_clear_action(void) {
    D_060ABCF0 = 0;
    save_menu_needs_clear = 0;
    current_save_slot = 0;
    save_menu_copy_source = 0;
    save_menu_picked_action = 0;
    save_name_complete = 0;
    save_name_last_taken = 0;
    save_name_may_blink = 0;
    save_name_blink_count = 0;
    save_name_letter = 1;
    UNDECLARED(save_count_usable_slots)();
}

/* The action is locked while a copy waits for its destination. */
void save_menu_read_directions(void) {
    if (pad_right(0) && !pad_up(0) && !pad_down(0) && save_menu_copy_source == 0
            && DIRECTION_ACTS(cursor_repeat_period)) {
        if (save_menu_action == menu_item_count)
            save_menu_action = 1;
        else
            save_menu_action++;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (pad_left(0) && !pad_up(0) && !pad_down(0) && save_menu_copy_source == 0
            && DIRECTION_ACTS(cursor_repeat_period)) {
        if (save_menu_action == 1)
            save_menu_action = menu_item_count;
        else
            save_menu_action--;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (pad_up(0) && !pad_left(0) && !pad_right(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        if (menu_cursor_row <= 1)
            menu_cursor_row = SAVE_COUNT;
        else
            menu_cursor_row--;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (pad_down(0) && !pad_left(0) && !pad_right(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        if (menu_cursor_row == SAVE_COUNT)
            menu_cursor_row = 1;
        else
            menu_cursor_row++;
        D_060A703C = 0;
        sound_play(SOUND_MENU_MOVES);
    }
    if (!pad_right(0) && !pad_left(0) && !pad_down(0) && !pad_up(0)) {
        NO_DIRECTION_HELD = 1;
        direction_held_frames = 0;
    } else {
        NO_DIRECTION_HELD = 0;
    }
}

/* Start picks ACTION_START wherever the cursor is. */
void save_menu_pick_action(void) {
    if (pad_a_or_c() || UNDECLARED(pad_start_flag)()) {
        if (pad_a_or_c() == 0)
            save_menu_picked_action = ACTION_START;
        else if (save_menu_action == ACTION_COPY)
            save_menu_picked_action = ACTION_COPY;
        else if (save_menu_action == ACTION_ERASE)
            save_menu_picked_action = ACTION_ERASE;
        else if (save_menu_action == ACTION_START)
            save_menu_picked_action = ACTION_START;
        sound_play(SOUND_MENU_CHOOSES);
        while (pad_a_or_c() || UNDECLARED(pad_start_flag)()) {
            MENU_WAIT_FRAME(save_menu_draw);
        }
    }
}

/* Called every frame by save_menu_draw. w is never used. The assignments inside the comma expressions are in the
   original. */
void save_menu_set_layout(void) {
    s16 w;
    s16 h;
    s16 percent;

    percent = 60;
    menu_text_x = 50;
    menu_title_y = (w = percent * 320 / 100, 38);
    save_menu_row_gap = (h = percent * 224 / 100, 16);
    save_name_letter_pitch = 21;
    save_menu_first_row_y = 83;
    menu_first_line_y = 77 + h;
}

INCLUDE_ASM(main, save_name_start_text);

/* Up steps through a to z, space and LETTER_BACK, and down goes the other way. Any button accepts the letter, or
   returns to the previous one if it is LETTER_BACK. */
void save_name_read_pad(void) {
    if (save_game_loaded == 0 && save_menu_picked_action != ACTION_COPY) {
        memcpy(SAVE_NAME(menu_cursor_row), save_name_start_text, 4);
        save_game_loaded = 1;
    }
    if (save_name_last_taken != 0)
        save_name_complete = 1;
    if (ANY_BUTTON_HELD()) {
        s8 *letter = CURRENT_LETTER;

        if (*letter == LETTER_BACK) {
            if (save_name_letter != 1) {
                *letter = 'a';
                save_name_letter--;
                sound_play(SOUND_MENU_MOVES);
            }
        } else if (save_name_letter <= 2) {
            save_name_letter++;
            sound_play(SOUND_MENU_MOVES);
        } else {
            sound_play(SOUND_MENU_CHOOSES);
            save_name_last_taken = 1;
        }
        while (ANY_BUTTON_HELD())
            UNDECLARED(pad_read_and_wait)();
    }
    if (pad_up(0) && !pad_right(0) && !pad_left(0) && DIRECTION_ACTS(3)) {
        s8 *letter = CURRENT_LETTER;

        if (*letter == 'z')
            *letter = ' ';
        else if (*letter == ' ')
            *letter = LETTER_BACK;
        else if (*letter == LETTER_BACK)
            *letter = 'a';
        else
            (*letter)++;
        sound_play(SOUND_MENU_MOVES);
    }
    if (pad_down(0) && !pad_right(0) && !pad_left(0) && DIRECTION_ACTS(3)) {
        s8 *letter = CURRENT_LETTER;

        if (*letter == 'a')
            *letter = LETTER_BACK;
        else if (*letter == LETTER_BACK)
            *letter = ' ';
        else if (*letter == ' ')
            *letter = 'z';
        else
            (*letter)--;
        sound_play(SOUND_MENU_MOVES);
    }
    if (!pad_up(0) && !pad_down(0) && !pad_right(0) && !pad_left(0) && !save_name_last_taken &&
        !save_name_complete) {
        NO_DIRECTION_HELD = 1;
        save_name_may_blink = 1;
        direction_held_frames = 0;
    } else {
        NO_DIRECTION_HELD = 0;
        save_name_may_blink = 0;
    }
}

INCLUDE_ASM(main, save_erased_name_text);

/* A copy takes two picks (the source and then the destination). The copied game is loaded too, because save_menu_frame
   writes the running game into the new slot. Starting an empty slot begins a new game. */
void save_menu_do_action(void) {
    s32 state;

    switch (save_menu_picked_action) {
    case ACTION_COPY:
        if (save_menu_copy_source) {
            state = save_answers_by_slot[menu_cursor_row];
            if (state == BACKUP_DONE || state == BACKUP_NOT_FOUND) {
                UNDECLARED(sprite_fade_out_and_wait)();
                if ((u8)save_ask_write()) {
                    current_save_slot = menu_cursor_row;
                    strcpy(SAVE_NAME(menu_cursor_row), SAVE_NAME(save_menu_copy_source));
                    save_slot_summaries[current_save_slot - 1][SUMMARY_LIVES]
                        = save_slot_summaries[save_menu_copy_source - 1][SUMMARY_LIVES];
                    save_slot_summaries[current_save_slot - 1][SUMMARY_TINGS]
                        = save_slot_summaries[save_menu_copy_source - 1][SUMMARY_TINGS];
                    save_slot_summaries[current_save_slot - 1][SUMMARY_CAGES]
                        = save_slot_summaries[save_menu_copy_source - 1][SUMMARY_CAGES];
                    save_slot_summaries[current_save_slot - 1][SUMMARY_CONTINUES]
                        = save_slot_summaries[save_menu_copy_source - 1][SUMMARY_CONTINUES];
                    UNDECLARED(save_read)(save_menu_copy_source);
                    save_menu_needs_clear = 1;
                    save_answers_by_slot[menu_cursor_row] = BACKUP_DONE;
                } else {
                    save_menu_needs_clear = 1;
                }
                UNDECLARED(sprite_fade_out_and_wait)();
                save_menu_draw_empty();
            }
        } else if (save_answers_by_slot[menu_cursor_row] == BACKUP_DONE) {
            save_menu_copy_source = menu_cursor_row;
        }
        break;
    case ACTION_ERASE:
        state = save_answers_by_slot[menu_cursor_row];
        if (state == BACKUP_DONE || state == BACKUP_BROKEN) {
            save_ask_erase();
            if (question_choice == 1) {
                current_save_slot = menu_cursor_row;
                UNDECLARED(save_erase_slot)();
                *SAVE_NAME(current_save_slot) = save_erased_name_text[0];
            }
            save_menu_needs_clear = 1;
            save_menu_draw_empty();
            UNDECLARED(save_count_usable_slots)();
        }
        break;
    case ACTION_START:
        state = save_answers_by_slot[menu_cursor_row];
        if (state == BACKUP_NOT_FOUND) {
            current_save_slot = menu_cursor_row;
            save_game_loaded = 0;
            map_save_requested = 1;
            game_reset_progress();
            save_answers_by_slot[menu_cursor_row] = BACKUP_DONE;
        } else if (state == BACKUP_DONE) {
            current_save_slot = menu_cursor_row;
            save_game_loaded = 1;
            UNDECLARED(save_read)(menu_cursor_row);
            sound_apply_volume_setting(button_config.effects_volume);
            sound_apply_stereo_setting(button_config.stereo);
            music_apply_volume_setting(button_config.music_volume);
            sound_driver_command(save_menu_command_first_text, 0, 0, 0, save_menu_command_second_text, DRIVER_MIDI,
                                 1, 1, 0, 0);
            save_menu_done = 1;
            world_exit_requested = 1;
        }
        break;
    }
}
