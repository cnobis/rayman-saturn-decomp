#ifndef PLAYER_H
#define PLAYER_H

#include "object.h"
#include "player_steps.h"
#include "types.h"

/* player.state. The steps of each state are in player_steps.h. */
enum {
    PLAYER_STANDING,
    PLAYER_WALKING,
    PLAYER_IN_AIR,
    PLAYER_SPECIAL, /* the pad is not read: deaths, gifts, end of a level */
    PLAYER_CLIMBING,
    PLAYER_HANGING,
    PLAYER_FLYING,
    PLAYER_SWINGING
};

/* player_mode */
enum {
    MODE_FREE,   /* no collisions */
    MODE_NORMAL,
    MODE_FLYING, /* on the Moskito */
    MODE_DYING,
    MODE_DYING_IN_FLIGHT
};

/* level_objects.list[fist_id] is the object that shows it. */
typedef struct {
    s32 y_fine;           /* 1/16 pixel */
    s16 launch_range;     /* never read */
    s16 speed;
    s16 charge;           /* 5 to 63 while charging. In flight the remaining range (256 per unit) */
    s16 range_step;       /* range used up per frame */
    u8 power;             /* FIST_POWER_1 to FIST_STRONG_3 */
    u8 returning;
    u8 flying;
    u8 damage;
    u8 charging;
    u8 hit_something;
} Fist;

/* The power is the step in which the fist object flies out. The strong ones take two more hit points. The step after
   each of these is the way back. */
enum {
    FIST_POWER_1 = 1,
    FIST_POWER_2 = 3,
    FIST_POWER_3 = 5,
    FIST_STRONG_1 = 8,
    FIST_STRONG_2 = 10,
    FIST_STRONG_3 = 12
};

typedef struct {
    s16 lives;            /* at most 99 */
    u8 shown_digits[4];   /* lives in two digits, hit points above 2, the first 2 hit points */
    u8 ting_count;
    u8 ting_digits[2];
    u8 max_hit_points;
    u8 unk_A[6];
} PlayerCounters;

/* One frame of the player and the fist (enemies/player_echo.c replays it) */
typedef struct {
    s16 x;
    s16 y;
    s16 fist_x;
    s16 fist_y;
    u8 state;
    u8 step;
    u8 anim;
    u8 frame;
    u8 flip;
    u8 fist_anim;
    u8 fist_frame;
    u8 fist_flip;
    u8 fist_flying;
    u8 scale;
} PlayerFrame;

#define PLAYER_FLAGS ((ObjectFlags *)&player.flags_base)

/* death_countdown in play */
#define DEATH_COUNTDOWN_IDLE 64

#define FULL_HIT_POINTS 4

/* hit_points is a byte and wraps below 0. */
#define NO_HIT_POINTS_LEFT 255

/* Needs button_config from pad.h */
#define JUMP_HELD() button_config.queries[0](button_config.jump_argument)

/* The player gives these fields of Object a meaning of his own:

   script_arg  1 while the x speed is kept in the air, see player_decide_keep_speed
   own_3C      at an edge 0 if he faces the drop and 1 if it is behind him, else -1
   own_3E      pixels fallen, or -1 while the fall is not measured
   own_40      map cell at the feet
   own_5E[0]   top of the body, relative to y
   own_69      set when a hammer clown shakes the ground, cleared by player_sit_dazed
   own_6B      frames in the air before he can climb again
   counts      gravity counters. On the Moskito counts[0] runs from 0 to 3, and the pad changes the speed only at 0 */
extern Object player;
extern s16 player_mode;
extern PlayerCounters player_counters;
extern u8 player_life_lost; /* until the level begins again */
extern u8 death_countdown;  /* the level loop ends at 0 */
extern u8 died_in_water;    /* leaves out the burst of walkers */

extern s16 player_fine_speed_x;  /* 1/256 pixel per frame. player.speed_x is derived from it */
extern u8 player_step_speed_off; /* the fairy stops him in the air with it */
extern s16 push_x;               /* wind and trumpets (in pixels per frame) */
extern s16 wanted_push_x;        /* push_x of the next frame (from the speed of the drifting dots) */
extern u8 on_firm_ground;        /* 0 on slippery ground */
extern u8 direction_inputs;      /* directions of the pad handled this frame */
extern s16 idle_frames;
extern s16 player_target_x;      /* where he walks without the pad, or NO_TARGET */
extern u8 free_move_speed;       /* pixels per frame in MODE_FREE */

extern s16 player_prev_x;
extern s16 player_prev_y;
extern s16 player_prev_state;
extern s16 player_prev_step;
extern s16 player_x_history[10]; /* newest first */

/* For hit tests. Updated after the player has moved. */
extern s16 player_box_x;
extern s16 player_box_y;
extern s16 player_box_w;
extern s16 player_box_h;

/* Tile types at the player's hands and 8 pixels to each side */
extern u8 climb_tile;
extern u8 climb_tile_left;
extern u8 climb_tile_right;

extern s16 air_frames;
extern s16 player_takeoff_x;        /* start of the last jump */
extern s16 player_takeoff_y;
extern u8 jump_button_phase;           /* even while the button is held (see player/helicopter.c) */
extern s16 air_move_timer;             /* frames left of the helicopter (-1 when it is off) */
extern s16 quick_press_frames_left;    /* for a double press during the super helicopter */
extern u8 super_helicopter_was_lifted; /* by a further press. The camera then treats him as standing */
extern u8 was_hit_in_air;              /* until the next landing or jump */
extern u8 hard_landing_off;            /* no burst after a long fall (for the end of a level) */

extern Fist player_fist;
extern s16 fist_id;
extern s16 fist_holder_id;   /* keeps the fist out of reach in the last fight */
extern s16 swing_pivot_id;   /* the ring he swings from */
extern u8 player_draw_angle; /* 256 to a turn (0 is upright) */

extern Object player_other_form;      /* the form that is not in use (see player/forms.c) */
extern Object player_form_scratch;    /* for the swap */
extern s16 small_form_object_id;      /* the TYPE_SMALL_FORM object (-1 if the level has none) */
extern u8 player_rides_pan;
/* Any value but 0 replaces player_update by player_run_override: 1 while the seal runs, 2 at the end of a level,
   3 for a pause that nothing uses. */
extern u8 player_override;
extern Object *player_follower_first; /* the lights that follow him while left and right are swapped, or 0 */
extern Object *player_follower_second;

extern s16 player_echo_id;
extern s16 fist_echo_id;
extern PlayerFrame player_record[101]; /* ring buffer */
extern u8 player_record_index;         /* next entry to write */
extern u8 player_record_full;          /* set once the buffer has wrapped around */
extern u8 player_replay_pos;           /* next entry to replay */

extern u8 cage_done_count;
/* A hundred Tings gave a life in this level. The start-again sign takes it back. */
extern u8 life_from_hundred_given;

/* player/swing_line.c */
void swing_line_draw(void);

/* player/abilities.c */
void player_swap_standing_anim(void);
void player_abilities_back_up(void);
void player_abilities_restore(void);

/* player/fist_hits.c */
void fist_check_hits(void);

/* player/hurt.c */
s16 player_touches_hurting_tile(void);
void player_check_special_tile(void);
void player_sit_dazed(void);
void player_take_hit(u8 lose_point, Object *by);

/* player/touch_objects.c */
void player_check_object_hits(void);

/* player/move.c */
void player_move_up(void);
void player_move_down(void);
void camera_follow_player(void);
void player_move_right(void);
void player_move_left(void);
void player_slip_while_climbing(void);
void player_follow_platform(void);

/* player/start.c */
void player_clear_abilities(void);
void player_init_level(u8 new_level);

/* player/modes.c */
void player_check_wall(void);
void player_update_normal(void);
void player_update_flying(void);
void player_update_free_move(void);

/* player/update.c */
void level_frame_begin(void);
void player_update(void);

/* player/forms.c */
void player_toggle_followers(void);
void player_toggle_small_form(void);
void player_toggle_drumstick_form(void);
void player_run_override(void);

/* player/fist.c */
void fist_turn_round(Object *o, u8 at_frame_7);
void fist_launch(void);
void fist_begin_charge(void);
void fist_charge_more(void);
void fist_drop_carried(Object *o, u8 to_player);
void fist_take_back(Object *o);
void fist_update_flight(Object *o);
void hit_flash_show_at_fist(void);

/* player/climb.c */
void player_leave_pan_mode(void);
void player_show_hard_landing(void);
void player_read_climb_tiles(Object *o);
void player_try_climb(void);

/* player/platform.c */
void player_find_platform(u8 *falling, s16 current);

/* player/jump.c */
void player_set_air_speeds(u8 fast);
void player_decide_keep_speed(void);
void player_start_jump(void);

/* player/ground.c */
void player_accelerate_x(u8 accel, s16 slope, s16 target, s16 push);
void player_ground_physics(void);
void player_stop_moving(void);

/* player/helicopter.c */
void player_update_air_move(void);

/* player/ledge.c */
void player_try_ledge(void);
void player_start_fall(void);

/* player/pad.c */
void player_on_down(void);
void player_on_up(void);
void player_on_left_right(s16 right);
void player_on_no_direction(void);
void player_on_r(void);
void player_on_l(void);
void player_on_third_button(void);
void player_on_action_button(void);
void player_on_fist_button(void);
void player_on_jump_button(void);

/* player/swing.c */
void player_enter_swing(void);
void player_update_swing(void);
void player_leave_swing(void);

/* player/air.c */
void player_walk_to_target_x(void);
void player_update_air(void);

/* player/death.c */
void player_lose_life(Object *object);
s32 player_check_bounds_and_death(void);
void player_lose_hit_point(void);

/* player/blocked_by_objects.c */
void player_pushed_down_by_object(void);
s16 player_blocked_by_object(void);

/* player/record_and_slide.c */
void player_record_frame(void);
void player_update_slide_step(void);
void player_update_slide_anim(void);
void bud_update_stub(void);
void player_update_dying(void);

/* player/pending_gains.c */
void player_take_pending_gains(void);

#endif
