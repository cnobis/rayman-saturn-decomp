/* The viking throws her knives in rounds. In most rounds they stick in the ground, where the player can jump on them
   to reach her in the air, and then they rise for a second attack. */
#ifndef VIKING_H
#define VIKING_H

#include "object.h"
#include "types.h"

/* States. There is no state 1. */
enum {
    VIKING_ON_GROUND = 0,
    VIKING_IN_AIR = 2,
    KNIFE_IN_GROUND = 0,
    KNIFE_IN_AIR = 2
};

/* Step in KNIFE_IN_GROUND */
enum {
    KNIFE_STICKS = 9
};

/* Steps in KNIFE_IN_AIR. The first two have a frame for each of the 16 directions of speed_direction_frame. */
enum {
    KNIFE_FLIES_ARC = 10,
    KNIFE_FLIES_STRAIGHT = 11,
    KNIFE_PULLS_OUT = 12,
    KNIFE_SPINS = 13, /* flies to where it will attack from, and waits there */
    KNIFE_FALLS = 14  /* bounces on the ground */
};

/* knives_phase. In a rain round KNIVES_ATTACK comes twice: when the knives first drop, and after gathering. */
enum {
    KNIVES_FLY_OUT,
    KNIVES_LANDED, /* all are stuck in the ground */
    KNIVES_GATHER, /* they rise and take up positions */
    KNIVES_ATTACK,
    KNIVES_GONE /* all have left the level */
};

/* knives_mode */
enum {
    ROUND_ARC,  /* thrown in an arc across the ground. They come out and tumble down again */
    ROUND_RAIN, /* dropped from a row at the top that has a gap, then like ROUND_ARC */
    ROUND_RAIN_2,
    ROUND_FROM_SIDES, /* thrown in an arc, then across the screen from both sides */
    ROUND_FROM_SIDES_2, /* with the sides swapped */
    ROUND_AT_PLAYER /* from a row at the top straight at the player (does not stick) */
};

/* KnifeSlot.attack_type */
enum {
    ATTACK_SIDEWAYS, /* horizontally toward the player */
    ATTACK_PLAYER,   /* at the position the player had when it took aim */
    ATTACK_FALL,     /* bounces down and slightly left */
    ATTACK_DOWN,
    ATTACK_NOT_YET,
    ATTACK_NONE /* before the first round */
};

/* own_3C of a knife is the index of its slot. */
typedef struct {
    s16 x; /* target on the screen. During the attack a level position */
    s16 y;
    s16 attack_delay;   /* frames until it attacks: 1 is now, 0 already started */
    s16 arrive_delay;   /* frames until it leaves for its target */
    s16 shake_count;    /* SHAKE_BEGINS until it has aimed, then counts down while it shakes */
    s16 launch_speed_x; /* speed after shaking */
    s16 launch_speed_y;
    u8 direction_frame; /* frame that shows this direction */
    u8 arrived;         /* done with the current phase */
    u8 attack_type;
    u8 object_id;
} KnifeSlot;

#define SHAKE_BEGINS 15

/* Patches the timing of the step, so every knife in that step is affected. */
#define START_TUMBLING(o) OBJECT_STEP(o).timing = (OBJECT_STEP(o).timing & 15) | (2 << 4)
#define STOP_TUMBLING(o) OBJECT_STEP(o).timing &= 15

#define KNIFE_OF_SLOT(slot) level_objects.list[object_slots[slot].object_id]

#define NO_SLOT 255

extern KnifeSlot object_slots[5];
extern u8 knives_in_round; /* slots from here on stay unused */
extern u8 knives_phase;
extern s16 knife_attack_delay; /* frames before the first one attacks from above */
extern u8 knife_gap_index;     /* which gap the rain leaves */

extern u8 knives_mode;
extern u8 knife_modes_by_round[5][2]; /* the last row is unused */
extern u8 knives_mode_row;
extern u8 knives_mode_column;
extern u8 knife_counts_by_mode[6];

extern s16 viking_id;            /* -1 for none */
extern s16 viking_wait_frames;   /* how long she hovers after the last knife has landed */
extern u8 viking_hit_this_round; /* she can only be hit once per round */

/* bosses/viking_rounds.c */
void viking_follow_ship(Object *o);
void knives_assign_slots(Object *viking);
void knives_clear_arrived(void);
u8 knives_all_arrived(void);
u8 knife_slot_number(Object *o);
s16 ground_y_below(s16 x, s16 y);
void knife_set_target(Object *self);
void knife_send(u8 slot);
u8 speed_direction_frame(s16 speed_x, s16 speed_y);
void object_show_speed_direction(Object *o);
void knife_hit_box(Object *o, s16 *ox, s16 *oy, s16 *pw, s16 *ph);
void knives_begin_round(void);

/* bosses/viking_knives.c */
void knife_update(Object *o);

/* bosses/viking.c */
void viking_update(Object *o);
void viking_start_fight(Object *o);
void viking_take_hit(Object *o);
s32 viking_hit_player(void);
void knife_land(Object *o);
void viking_land(Object *o);

#endif
