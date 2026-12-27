#ifndef GAME_H
#define GAME_H

#include "progress.h"
#include "types.h"

/* A demo starts with the button state of the first frame. Pairs of a run length in frames and the next button state
   follow. The recording half of the code works but is never switched on. */
typedef struct {
    u32 position;    /* the next free byte when recording, the current run length when playing */
    u32 run_length;
    u32 held_frames; /* how much of the run has passed */
    u32 size;        /* in bytes */
    u8 *buttons;
    u8 recording;
    u8 playing;
    u8 last;         /* set to 1 to stop at the next change of buttons */
} DemoState;

extern s16 current_world;     /* from 1 (0 outside of a world) */
extern s16 current_level;     /* from 1 */
extern s16 requested_level;
extern s16 current_map_place; /* saved here because map_place holds the world while a level runs */
extern s16 current_save_slot; /* 1 to 3, or 0 for a game that is not saved */
extern u8 continues_left;
extern u8 game_completed;     /* the last fight is won */

/* progress.h names the bits */
extern u8 player_abilities[3];
#define ABILITIES ((AbilityBits *)player_abilities)
extern u8 progress_flags[2];

/* Exit flags of the nested loops in game_run and world_run. An inner loop also tests the flags of the loops around
   it. */
extern u8 reset_requested;       /* ends every loop */
extern u8 title_loop_exit;       /* like reset_requested, but never set */
extern u8 game_requested;        /* Start was pressed at the title */
extern u8 game_over;
extern s16 world_exit_requested; /* back to the map */
extern u8 screen_finished;       /* a menu or a still is done */

extern u8 frame_divider[25];   /* [n] is 0 on every n-th frame */
extern s16 second_frame_count; /* 0 to 59 */
extern u8 game_paused;

extern DemoState demo_state;
extern s16 demo_number;        /* the next one to play */
extern u8 demo_playing;        /* 2 once it has ended */
extern u8 demos_left_count;    /* until the title comes back */
extern u8 button_config_saved; /* would protect button_config from the defaults (never set) */
extern s16 D_060AB638;         /* never read */

/* Cheats entered while the game is paused. These are the return values of button_sequence_update. */
enum {
    SEQUENCE_NONE = -1,
    SEQUENCE_5_LIVES = 1,
    SEQUENCE_99_LIVES = 2,
    SEQUENCE_10_CONTINUES = 3,
    SEQUENCE_20_LIVES = 4,
    SEQUENCE_UNUSED_5 = 5, /* 5, 6 and 8 are recognized but do nothing */
    SEQUENCE_UNUSED_6 = 6,
    SEQUENCE_FULL_HEALTH = 7,
    SEQUENCE_UNUSED_8 = 8
};
extern s16 button_sequence_index; /* the one in progress, from 0, or -1 */

extern u8 front_end_active;        /* 1 in the menus and during demos */
extern u8 flashes_allowed;         /* see level_run_flashes */
extern s16 second_track_started;   /* the track of the Moskito fight in Dream Forest 6 */
extern s16 background_page_loaded; /* -1 for none */
extern const char pictures_directory_name[8];

/* A shuffled list of vignette transitions. None repeats until all were shown. */
extern u8 vignette_transitions_left;       /* not shown yet */
extern u8 vignette_transitions_full_count; /* what vignette_transitions_left restarts from */

/* game/play_movie.c */
void movie_play_game_start(void);
void movie_play_startup(void);
void movie_play_ending(void);

/* game/run_screen.c */
void run_screen(s16 (*frame)(void));
void run_screen_far_list(s16 (*frame)(void));

/* game/button_sequences.c */
s16 button_sequence_update(void);
int always_one_first(void);
int always_one_second(void);

/* game/level_loop.c */
void world_run(void);

/* game/main_loop.c */
void game_run(void);

/* game/demo_texts.c */
void demo_text_draw(void);
void demo_draw_notice(void);

/* game/new_game_defaults.c */
void button_config_set_defaults(void);
void progress_flags_clear(void);

/* game/ending.c */
void credits_draw(void);
void ending_run(void);

/* game/demo.c */
void demo_setup(void);
void demo_end(void);

/* game/ending_pictures.c */
void ending_pictures_show(void);
void ending_save_picture_show(void);

/* game/new_game.c */
void game_reset_progress(void);

/* not decompiled (see docs/compiler.md) */
s32 machine_init(void);

#endif
