#ifndef MENUS_H
#define MENUS_H

#include "calls.h"
#include "object.h"
#include "types.h"

enum {
    ACTION_COPY = 1,
    ACTION_ERASE,
    ACTION_START
};

/* The first six also index options_settings. 6 is unused. */
enum {
    OPTION_JUMP,
    OPTION_FIST,
    OPTION_ACTION,
    OPTION_MUSIC,
    OPTION_EFFECTS,
    OPTION_STEREO, /* 1 stereo, 0 mono */
    OPTION_CLOSE = 7
};

#define OPTION_LINE_PITCH (options_line_gap + 15)
#define OPTION_LINE_Y(line) (menu_first_line_y + (line) * OPTION_LINE_PITCH)

/* Positions of the title strip for menu_slide_set_target */
enum {
    TITLE_FOR_OPTIONS,
    TITLE_FOR_START_MENU,
    TITLE_FOR_SAVES,
    TITLE_FOR_START_SCREEN,
    TITLE_FOR_QUESTIONS
};

/* countdown_seconds when no continue is left */
#define COUNTDOWN_NONE 255

/* Auto-repeat. The menus reuse the jump button's variable for "no direction held". A direction acts on its first
   frame, and again every PERIOD frames once it has been held for longer than direction_repeat_delay. */
#define NO_DIRECTION_HELD jump_button_phase
#define DIRECTION_ACTS(PERIOD) \
    (NO_DIRECTION_HELD != 0 || (direction_held_frames > direction_repeat_delay \
                                && direction_held_frames % (PERIOD) == 0))

/* Wraps around to just past the delay, so that the count never overflows. */
#define COUNT_HELD_DIRECTION() \
    if (direction_held_frames < direction_hold_max && NO_DIRECTION_HELD == 0) \
        direction_held_frames++; \
    else if (NO_DIRECTION_HELD == 0) \
        direction_held_frames = direction_repeat_delay + 1; \
    else \
        direction_held_frames = 0

#define ANY_BUTTON_HELD() (pad_a(0) || pad_b(0) || pad_c(0) || pad_x(0) || pad_y(0) || (s16)pad_z(0))

/* One frame of waiting for a button to be released. */
#define MENU_WAIT_FRAME(DRAW) \
    pad_read(); \
    UNDECLARED(draw_list_begin)(); \
    DRAW(); \
    draw_list_end(); \
    UNDECLARED(menu_slide_step)(); \
    frame_change_wait()

extern u8 menu_background_loaded;
extern u8 menu_music_started;

extern s16 menu_cursor_row;
extern s16 menu_item_count;
extern s16 button_wait_frames;     /* until buttons are accepted */
extern s16 direction_held_frames;
extern s16 direction_repeat_delay; /* in frames */
extern s16 cursor_repeat_period;   /* in frames */
extern s16 direction_hold_max;     /* where direction_held_frames wraps around */
extern s16 menu_repeat_frames;     /* repeat counter of the questions, which do not use DIRECTION_ACTS */

extern s16 menu_title_y;
extern s16 menu_first_line_y;
extern s16 menu_text_x;

extern Object title_object;   /* walks across the start screen */
extern s16 start_menu_choice; /* 1 start, 2 options, 0 none yet */
extern u8 question_choice;    /* 1 or 2 */

extern s16 save_game_loaded;      /* 0 for a new game */
extern s16 save_menu_action;      /* under the cursor */
extern s16 save_menu_picked_action;
extern s16 save_menu_copy_source; /* row (0 while no copy is under way) */
extern s16 save_menu_done;
extern s16 save_menu_needs_clear; /* the action is over, reset its state */
extern s16 save_menu_first_row_y;
extern s16 save_menu_row_gap;
extern s16 save_name_complete;

extern s16 options_cursor;
extern s16 options_closed;
extern s16 options_settings[6]; /* working copy (options_store writes it back) */
extern u8 *options_line_texts[10];
extern s16 options_line_gap;
extern s16 options_close_line_y;
extern s16 options_bar_mark_pitch;
extern s16 music_volume_max;
extern s16 sound_volume_max;

extern Object continue_screen_object;
extern u8 continue_screen_over;

/* never read */
extern u8 D_0608FB2C;
extern u8 D_060A4B5F;
extern s32 D_060A703C;

/* menus/front_end_screens.c */
void sprite_fade_out_and_wait(void);
void logo_show(void);
void title_sound_fade_run(void);
void menu_music_start(void);
void options_screen_run(void);
void sega_picture_show(void);
void save_device_question_run(void);

/* menus/screen_details.c */
void save_question_mark_draw(void);
void save_device_mark_draw(void);
void time_limit_draw(s16 frames);
void continue_screen_draw(void);
void options_mark_draw(void);
void message_stub(void);

/* menus/background_slide.c */
void menu_slide_step(void);
void menu_slide_start(void);
void menu_slide_set_target(u8 place);
void menu_slide_stop(void);

/* menus/continue_screen.c */
void continue_screen_run(void);

/* menus/start_screen.c */
void start_screen_show(void);
void game_clear_demo_flags(void);

/* menus/title_screen.c */
void title_screen_show(void);

/* menus/menu_screens.c */
void menu_run_before_game(void);
void save_menu_draw(void);
s16 options_frame(void);
void options_draw(void);

/* menus/start_menu.c */
void start_menu_begin(void);
void start_menu_read_pad(void);
void start_menu_draw(void);

/* menus/save_menu.c */
void save_menu_begin(void);
void save_menu_clear_action(void);
void save_menu_read_directions(void);
void save_menu_pick_action(void);
void save_name_read_pad(void);
void save_menu_do_action(void);

/* menus/options_menu.c */
void options_begin(void);
void options_store(void);
void game_start_without_saves(void);
void options_read_pad(void);
void options_place_texts(void);
void save_menu_draw_empty(void);

/* menus/button_config.c */
void buttons_bind(void);
void text_draw_button_name(s16 button, s16 x, s16 y, u8 font);

/* menus/continue_countdown.c */
void countdown_screen_init(void);
void countdown_screen_update(void);
void countdown_screen_finish(void);

/* menus/start_screen_object.c */
void start_screen_object_init(void);
void start_screen_object_update(void);

#endif
