/* The save menu, the start menu and the options. Each has a run function, a frame function for run_screen and a draw
   function. Setup and pad handling are in save_menu.c, start_menu.c and options_menu.c. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "saves.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

extern u8 options_title_text[8];
extern u8 options_close_text[8];
extern u8 options_bar_mark_text[2]; /* one segment of a volume bar */

void save_menu_run(void);
void start_menu_run(void);
void options_run(void);

void menu_run_before_game(void) {
    s16 done = 0;

    on_map_screen = 0;
    start_menu_choice = 0;
    game_over = 0;
    screen_finished = 0;
    UNDECLARED(menu_slide_start)();
    if (usable_save_count)
        save_menu_run();
    else
        game_start_without_saves();
    if (demo_playing)
        done = 1;
    while (!done && !game_over) {
        start_menu_run();
        if (start_menu_choice == 1 || demo_playing)
            done = 1;
        if (start_menu_choice == 2) {
            UNDECLARED(menu_slide_set_target)(TITLE_FOR_OPTIONS);
            options_run();
            sound_apply_volume_setting(button_config.effects_volume);
            sound_apply_stereo_setting(button_config.stereo);
            music_apply_volume_setting(button_config.music_volume);
        }
    }
    music_play_nothing();
}

s16 start_menu_frame(void) {
    s16 done = 0;

    UNDECLARED(fade_update)();
    start_menu_draw();
    if (fade_frames_left == 0) {
        start_menu_read_pad();
    }
    pad_read();
    UNDECLARED(start_screen_update)();
    screen_finished = pad_b_live();
    if (screen_finished == 1) {
        game_over = 1;
        game_requested = 0;
        while (UNDECLARED(pad_b_live)()) {
            MENU_WAIT_FRAME(start_menu_draw);
        }
    }
    if (game_over || start_menu_choice || demo_playing) {
        done = 1;
    }
    return done;
}

/* If the options or the title come next, the still stays up and only the sprites fade out. */
void start_menu_run(void) {
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_START_MENU);
    start_menu_begin();
    UNDECLARED(run_screen)(start_menu_frame);
    while (pad_held)
        pad_read_and_wait();
    if (start_menu_choice != 2 && game_over == 0)
        UNDECLARED(fade_out_and_wait)();
    else
        UNDECLARED(sprite_fade_out_and_wait)();
}

s16 save_name_frame(void) {
    pad_read();
    save_name_read_pad();
    pad_read();
    save_menu_draw();
    if (save_menu_picked_action == ACTION_START)
        save_menu_done = 1;
    return save_name_complete;
}

s32 save_menu_frame(void) {
    s16 done;

    pad_read();
    save_menu_read_directions();
    save_menu_draw();
    pad_read();
    save_menu_pick_action();
    save_menu_do_action();
    UNDECLARED(start_screen_update)();
    if ((screen_finished = pad_b_live()) == 1) {
        game_over = 1;
    }
    if ((save_menu_picked_action == ACTION_COPY || (save_menu_picked_action == ACTION_START && save_game_loaded == 0))
        && current_save_slot != 0) {
        if (save_name_complete == 0) {
            UNDECLARED(run_screen)(save_name_frame);
        }
        UNDECLARED(save_write)(current_save_slot);
    }
    while (ANY_BUTTON_HELD()) {
        UNDECLARED(pad_read_and_wait)();
    }
    if (save_menu_needs_clear != 0) {
        save_menu_clear_action();
    }
    save_menu_picked_action = 0;
    done = game_over != 0 || save_menu_done != 0;
    return done;
}

void save_menu_run(void) {
    D_0608FB2C = 1;
    UNDECLARED(menu_slide_set_target)(TITLE_FOR_SAVES);
    save_menu_begin();
    save_menu_clear_action();
    D_060A703C = 0;
    UNDECLARED(run_screen)(save_menu_frame);
    while (pad_held)
        pad_read_and_wait();
    UNDECLARED(sprite_fade_out_and_wait)();
}

/* Not decompiled. A slot shows its name and the figures from save_menu_game_draw, or that it is empty, damaged or
   without room. The letter being edited blinks. */
INCLUDE_ASM(main, save_menu_draw);

/* The volumes are applied every frame, so changes can be heard at once. */
s16 options_frame(void) {
    s16 done;

    options_draw();
    options_read_pad();
    sound_apply_volume_setting(options_settings[OPTION_EFFECTS]);
    sound_apply_stereo_setting(options_settings[OPTION_STEREO]);
    music_apply_volume_setting(options_settings[OPTION_MUSIC]);
    pad_read();
    if ((pad_a_or_c() && options_cursor == OPTION_CLOSE) || UNDECLARED(pad_start_flag)()) {
        options_closed = 1;
        sound_play(SOUND_MENU_CHOOSES);
    }
    UNDECLARED(menu_slide_step)();
    done = game_over || options_closed;
    return done;
}

void options_run(void) {
    options_begin();
    options_place_texts();
    UNDECLARED(run_screen)(options_frame);
    options_store();
    while (UNDECLARED(pad_start_flag)() || UNDECLARED(pad_b_live)() || pad_a_or_c()) {
        MENU_WAIT_FRAME(options_draw);
    }
    UNDECLARED(sprite_fade_out_and_wait)();
}

INCLUDE_ASM(main, options_title_text);

#define TEXT_DRAW UNDECLARED(text_draw)
#define TEXT_DRAW_RUNNING_COLORS UNDECLARED(text_draw_running_colors)
#define DRAW_BUTTON_NAME(line) \
    CALLED_AS(s32 (*)(s16, s16, s16, s32, s32), text_draw_button_name) \
        (options_settings[line], 150, OPTION_LINE_Y(line), 2, 0)

/* One mark per volume step in three colors. */
#define DRAW_BAR_MARK(line, color) \
    TEXT_DRAW(options_bar_mark_text, menu_text_x + i * options_bar_mark_pitch + 100, OPTION_LINE_Y(line), 2, color)
#define DRAW_BAR(line, volume_max) \
    for (i = 0; i < options_settings[line]; i++) { \
        if (i < volume_max / 3) \
            DRAW_BAR_MARK(line, 6); \
        if (i < volume_max * 2 / 3 && i >= volume_max / 3) \
            DRAW_BAR_MARK(line, 4); \
        if (i < volume_max && i >= volume_max * 2 / 3) \
            DRAW_BAR_MARK(line, 1); \
    }

/* options_line_texts 5 and 6 are both for the stereo line. The line under the cursor is drawn a second time in running
   colors. */
void options_draw(void) {
    s16 i;

    UNDECLARED(fade_update)();
    UNDECLARED(options_mark_draw)();
    COUNT_HELD_DIRECTION();
    TEXT_DRAW(options_title_text, 118, menu_title_y, 1, 11);
    TEXT_DRAW(options_close_text, 135, options_close_line_y + 9, 1, 8);
    TEXT_DRAW(options_line_texts[0], menu_text_x, OPTION_LINE_Y(0), 2, 7);
    TEXT_DRAW(options_line_texts[1], menu_text_x, OPTION_LINE_Y(1), 2, 8);
    TEXT_DRAW(options_line_texts[2], menu_text_x, OPTION_LINE_Y(2), 2, 9);
    TEXT_DRAW(options_line_texts[3], menu_text_x, OPTION_LINE_Y(3), 2, 10);
    TEXT_DRAW(options_line_texts[4], menu_text_x, OPTION_LINE_Y(4), 2, 11);
    if (options_settings[OPTION_STEREO] == 1)
        TEXT_DRAW(options_line_texts[5], menu_text_x, OPTION_LINE_Y(5), 2, 12);
    else
        TEXT_DRAW(options_line_texts[6], menu_text_x, OPTION_LINE_Y(5), 2, 12);
    if (options_settings[OPTION_STEREO] == 0 && options_cursor == OPTION_STEREO)
        TEXT_DRAW_RUNNING_COLORS(options_line_texts[6], menu_text_x, OPTION_LINE_Y(5), 2, 16);
    else if (options_cursor == OPTION_CLOSE)
        TEXT_DRAW_RUNNING_COLORS(options_close_text, 135, options_close_line_y + 9, 1, 16);
    else
        TEXT_DRAW_RUNNING_COLORS(options_line_texts[options_cursor], menu_text_x, OPTION_LINE_Y(options_cursor), 2, 16);
    DRAW_BUTTON_NAME(OPTION_JUMP);
    DRAW_BUTTON_NAME(OPTION_FIST);
    DRAW_BUTTON_NAME(OPTION_ACTION);
    DRAW_BAR(OPTION_MUSIC, music_volume_max)
    DRAW_BAR(OPTION_EFFECTS, sound_volume_max)
}
