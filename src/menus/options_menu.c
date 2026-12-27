/* game_start_without_saves and save_menu_draw_empty belong to the save menu. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

extern s16 switch_repeat_period; /* on the stereo line */
extern s16 volume_repeat_period; /* on the volume lines */
extern s16 D_060AB75C;           /* never read */

void options_begin(void) {
    options_cursor = OPTION_CLOSE;
    music_volume_max = 15;
    sound_volume_max = 15;
    menu_item_count = 6;
    options_bar_mark_pitch = 4;
    NO_DIRECTION_HELD = 1;
    direction_held_frames = 0;
    direction_hold_max = 100;
    direction_repeat_delay = 12;
    cursor_repeat_period = 6;
    switch_repeat_period = 8;
    volume_repeat_period = 3;
    D_060AB75C = 55;
    menu_text_x = 50;
    menu_title_y = 40;
    options_line_gap = 5;
    menu_first_line_y = 69;
    options_close_line_y = 197;
    options_settings[OPTION_JUMP] = button_config.jump_choice;
    options_settings[OPTION_FIST] = button_config.fist_choice;
    options_settings[OPTION_ACTION] = button_config.action_choice;
    options_settings[OPTION_MUSIC] = button_config.music_volume;
    options_settings[OPTION_EFFECTS] = button_config.effects_volume;
    options_settings[OPTION_STEREO] = button_config.stereo;
    screen_finished = 0;
    options_closed = 0;
}

void options_store(void) {
    button_config.jump_choice = options_settings[OPTION_JUMP];
    button_config.fist_choice = options_settings[OPTION_FIST];
    button_config.action_choice = options_settings[OPTION_ACTION];
    button_config.music_volume = options_settings[OPTION_MUSIC];
    button_config.effects_volume = options_settings[OPTION_EFFECTS];
    button_config.stereo = options_settings[OPTION_STEREO];
    buttons_bind();
}

/* Replaces the save menu when usable_save_count is 0. */
void game_start_without_saves(void) {
    save_game_loaded = 0;
    D_060A703C = 0;
    map_save_requested = 1;
    game_reset_progress();
    while (pad_held != 0)
        pad_read_and_wait();
}

#define SWITCH_STEREO() \
    if (options_settings[OPTION_STEREO] == 1) \
        options_settings[OPTION_STEREO] = 0; \
    else \
        options_settings[OPTION_STEREO] = 1

/* On an action's line, a button press assigns that button. If another action had it, the two swap. */
#define GIVE_BUTTON(query, button) \
    if ((u16)options_cursor <= OPTION_ACTION && (s16)query(0) && options_settings[options_cursor] != button) { \
        sound_play(SOUND_MENU_MOVES); \
        other = 0; \
        while (options_settings[other] != button && other <= OPTION_ACTION) \
            other++; \
        if (other <= OPTION_ACTION) \
            options_settings[other] = options_settings[options_cursor]; \
        options_settings[options_cursor] = button; \
    }

/* Up and down skip the missing line 6. On the stereo line any of the six buttons toggles the setting too. */
void options_read_pad(void) {
    s16 other;

    if (pad_up(0) && !pad_right(0) && !pad_left(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        sound_play(SOUND_MENU_MOVES);
        if (options_cursor == OPTION_JUMP)
            options_cursor = OPTION_CLOSE;
        else if (options_cursor == OPTION_CLOSE)
            options_cursor -= 2;
        else
            options_cursor--;
    }
    if (pad_down(0) && !pad_right(0) && !pad_left(0) && DIRECTION_ACTS(cursor_repeat_period)) {
        sound_play(SOUND_MENU_MOVES);
        if (options_cursor == OPTION_CLOSE)
            options_cursor = OPTION_JUMP;
        else if (options_cursor == OPTION_STEREO)
            options_cursor += 2;
        else
            options_cursor++;
    }
    if (pad_right(0) && !pad_down(0) && !pad_up(0)) {
        if (options_cursor == OPTION_STEREO && DIRECTION_ACTS(switch_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            SWITCH_STEREO();
        }
        if (options_cursor == OPTION_MUSIC && options_settings[OPTION_MUSIC] < music_volume_max
                && DIRECTION_ACTS(volume_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            options_settings[OPTION_MUSIC]++;
        }
        if (options_cursor == OPTION_EFFECTS && options_settings[OPTION_EFFECTS] < sound_volume_max
                && DIRECTION_ACTS(volume_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            options_settings[OPTION_EFFECTS]++;
        }
    }
    if (pad_left(0) && !pad_down(0) && !pad_up(0)) {
        if (options_cursor == OPTION_STEREO && DIRECTION_ACTS(switch_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            SWITCH_STEREO();
        }
        if (options_cursor == OPTION_MUSIC && options_settings[OPTION_MUSIC] > 0
                && DIRECTION_ACTS(volume_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            options_settings[OPTION_MUSIC]--;
        }
        if (options_cursor == OPTION_EFFECTS && options_settings[OPTION_EFFECTS] > 0
                && DIRECTION_ACTS(volume_repeat_period)) {
            sound_play(SOUND_MENU_MOVES);
            options_settings[OPTION_EFFECTS]--;
        }
    }
    if (!pad_up(0) && !pad_down(0) && !pad_right(0) && !pad_left(0)) {
        NO_DIRECTION_HELD = 1;
        direction_held_frames = 0;
    } else {
        NO_DIRECTION_HELD = 0;
    }
    if (options_cursor == OPTION_STEREO && ANY_BUTTON_HELD()) {
        sound_play(SOUND_MENU_MOVES);
        SWITCH_STEREO();
        while (ANY_BUTTON_HELD())
            UNDECLARED(pad_read_and_wait)();
    }
    GIVE_BUTTON(pad_a, BUTTON_A)
    GIVE_BUTTON(pad_b, BUTTON_B)
    GIVE_BUTTON(pad_c, BUTTON_C)
    GIVE_BUTTON(pad_x, BUTTON_X)
    GIVE_BUTTON(pad_y, BUTTON_Y)
    GIVE_BUTTON(pad_z, BUTTON_Z)
}

/* options_draw ignores these boxes and draws straight from options_line_texts. */
void options_place_texts(void) {
    s16 i;

    for (i = 0; i < menu_item_count + 2; i++) {
        u8 *name = options_line_texts[i];

        strcpy(text_lines[i].text, name);
        if (i == OPTION_CLOSE) {
            text_lines[i].text_x = 160;
            text_lines[i].text_y = options_close_line_y;
            text_lines[i].font = 1;
        } else {
            text_lines[i].text_x = menu_text_x;
            if (i > OPTION_STEREO)
                text_lines[i].text_y = menu_first_line_y + OPTION_LINE_PITCH * (i - 1);
            else
                text_lines[i].text_y = menu_first_line_y + OPTION_LINE_PITCH * i;
            text_lines[i].font = 2;
        }
        text_lines[i].boxed_empty = 1;
        text_lines[i].boxed = 0;
        text_box_measure(&text_lines[i]);
    }
}

void save_menu_draw_empty(void) {
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    frame_change_wait();
    frame_change_wait();
}
