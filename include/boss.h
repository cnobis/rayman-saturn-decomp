/* Shared by the fights against the large bosses. */
#ifndef BOSS_H
#define BOSS_H

#include "object.h"
#include "types.h"

/* An animation frame lasts several game frames. This is true in the last of them only, so an action tied to frame n
   runs once. Needs frame_divider from game.h. */
#define LEAVES_FRAME(o, n) ((o)->frame == (n) && frame_divider[OBJECT_STEP(o).timing >> 4] == 0)

/* camera limits */
extern s16 arena_x_min;
extern s16 arena_x_max;
extern s16 arena_y_min;
extern s16 arena_y_max;
extern s16 arena_ground_y;

extern u8 fight_started;      /* the opening is done and actions may start */
extern u8 fight_phase;        /* each boss has its own enum */
extern u8 fight_action_count; /* frames or repeats left (depends on the boss) */
extern u8 boss_in_range;
extern u8 boss_defeated;
extern u8 boss_safe_frames; /* no hit counts while this is above 0 */
extern u8 hit_point_bar_on;

/* The command list the boss is running. A hit interrupts it with another list. */
extern u8 boss_list_number;
extern u8 boss_list_index;
extern u8 boss_command_due;
extern u8 interrupted_list_number; /* 255 for none */
extern u8 interrupted_list_index;

/* Input of object_steer_to_target */
extern s16 steer_target_x; /* NO_TARGET for none */
extern s16 steer_target_y;
extern u8 steer_weight_x; /* share of the new speed (of 255) */
extern u8 steer_weight_y;
extern u8 steer_frame_divider; /* steers once in this many frames */
/* The two are added. A sum of 16384 is the speed of the step. */
extern s32 steer_speed_scale;
extern s32 steer_speed_extra;

extern u8 throw_from_part; /* where the next thrown object starts (255 for none) */

/* bosses/spiked_ball_juggler.c */
void spiked_ball_juggler_update(Object *o);
void spiked_ball_juggler_notice_player(Object *o);
void spiked_ball_juggler_take_hit(Object *o);
s16 spiked_ball_juggler_push_side(Object *o);

#endif
