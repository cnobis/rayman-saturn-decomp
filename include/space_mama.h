/* Space Mama. The course of the fight is described in space_mama_commands.c. */
#ifndef SPACE_MAMA_H
#define SPACE_MAMA_H

#include "object.h"
#include "types.h"

/* Object ids (-1 for none). While she crouches behind the washing machine she is split over two objects with the
   machine drawn in between: her own shows the body, and the front object shows her head and the rolling pin. */
extern s16 space_mama_front_id;
extern s16 washing_machine_id;

extern u8 *space_mama_lists[11];

enum {
    MAMA_LIST_ARRIVES = 0,
    MAMA_LIST_WALKS = 1, /* and shoots */
    MAMA_LIST_JUMPS = 2, /* onto the player, and shoots */
    MAMA_LIST_LAYS_POTS = 3,
    MAMA_LIST_GOES_TO_MACHINE = 4,
    MAMA_LIST_BEHIND_MACHINE = 5, /* shoots until the machine is broken */
    MAMA_LIST_AFTER_MACHINE = 6,
    MAMA_LIST_LAST = 7,      /* jumps, shoots and lays pots to the end */
    MAMA_LIST_HIT_START = 8, /* hit as TYPE_SPACE_MAMA_START */
    MAMA_LIST_HIT = 9,       /* hit as TYPE_SPACE_MAMA */
    MAMA_LIST_DEFEATED = 10,
    MAMA_NO_LIST = 255
};

/* The commands. Those with an argument take it from the next bytes of the list. */
enum {
    MAMA_NEXT_LIST = 0,
    MAMA_REPEAT_LIST = 1,
    MAMA_RETURN = 2, /* to the list that a hit interrupted */
    MAMA_LEAVE_LEVEL = 5,
    MAMA_FLY_IN = 7, /* this one, the next two and MAMA_DROP: inside the machine */
    MAMA_CIRCLE = 8,
    MAMA_FLY_UP = 12,
    MAMA_CLIMB_OUT = 13,
    MAMA_SHOW_MACHINE = 14,
    MAMA_REST = 15,
    MAMA_WALK = 16,
    MAMA_SHOOT = 18,
    MAMA_LOWER_PIN = 19,
    MAMA_BEGIN_JUMP = 21,
    MAMA_JUMP_FORWARD = 22,
    MAMA_COME_DOWN_AT_EDGE = 23,
    MAMA_LAND = 24,
    MAMA_COME_DOWN_AT_MACHINE = 25,
    MAMA_AIM = 26,
    MAMA_FLY_AWAY = 27,
    MAMA_LAY_POTS = 28, /* arguments: height, pattern */
    MAMA_TURN_AND_BREAK_POTS = 29,
    MAMA_COME_DOWN_TURNED = 30,
    MAMA_LAND_BEHIND_MACHINE = 31,
    MAMA_SHOOT_MIDDLE = 32, /* the three shots from behind the machine. Argument: space_mama_beam_choice */
    MAMA_SHOOT_HIGH = 33,
    MAMA_AIM_HIGHER = 34, /* one level up: low, middle, high */
    MAMA_AIM_LOWER = 35,
    MAMA_WAIT_BEHIND_MACHINE = 36,
    MAMA_JUMP_FROM_MACHINE = 37,
    MAMA_DROP = 38,
    MAMA_LEAVE_MACHINE = 39,
    MAMA_AVOID_FIST = 40,
    MAMA_FACE_PLAYER = 41,
    MAMA_FALL_DOWN_DEFEATED = 42,
    MAMA_SHOOT_LOW = 43,
    MAMA_HIT_BEHIND_MACHINE = 44, /* the machine takes the damage */
    MAMA_COME_DOWN_ON_PLAYER = 45,
    MAMA_END_LEVEL = 46
};

/* Steps in state 0. From MAMA_STEP_HIDDEN_HIT to MAMA_STEP_HIDDEN_SHOOTS_LOW her object only shows the body behind
   the machine, except while she lands there. Outside of this list, step 1 of state 1 is her walk and step 1 of state
   2 the fall of the machine. */
enum {
    MAMA_STEP_STANDS = 0,
    MAMA_STEP_LANDS = 1,
    MAMA_STEP_LEAPS = 2,
    MAMA_STEP_DEFEATED = 3,
    MAMA_STEP_TURNS = 4,
    MAMA_STEP_RAISES_PIN = 5, /* followed by MAMA_STEP_AIMS */
    MAMA_STEP_JUMPS_FROM_MACHINE = 6,
    MAMA_STEP_AIMS = 7,
    MAMA_STEP_LOWERS_PIN = 8,
    MAMA_STEP_STANDS_2 = 9,
    MAMA_STEP_CLIMBS_OUT = 10,
    MAMA_STEP_BEGINS_JUMP = 11,
    MAMA_STEP_JUMPS = 13,
    MAMA_STEP_SPINS = 14, /* on the way up or down */
    MAMA_STEP_FLIES = 15, /* carried by the spinning pin. She lays the pots in this step */
    MAMA_STEP_HIDDEN_HIT = 16,
    MAMA_STEP_HIDDEN_WAITS = 19,
    MAMA_STEP_LANDS_BEHIND_MACHINE = 20,
    MAMA_STEP_HIDDEN_SHOOTS_MIDDLE = 21,
    MAMA_STEP_HIDDEN_SHOOTS_HIGH = 22,
    MAMA_STEP_HIDDEN_HIGH_TO_MIDDLE = 23,
    MAMA_STEP_HIDDEN_MIDDLE_TO_HIGH = 24,
    MAMA_STEP_HIDDEN_MIDDLE_TO_LOW = 30,
    MAMA_STEP_HIDDEN_LOW_TO_MIDDLE = 31,
    MAMA_STEP_HIDDEN_SHOOTS_LOW = 34,
    MAMA_STEP_START = 37, /* before the fight, shows only the machine */
    MAMA_STEP_IN_MACHINE = 44
};

/* Steps of the front object in state 0 */
enum {
    FRONT_STEP_SHOOTS_MIDDLE = 17,
    FRONT_STEP_SHOOTS_HIGH = 18,
    FRONT_STEP_MIDDLE_TO_HIGH = 25,
    FRONT_STEP_HIGH_TO_MIDDLE = 26,
    FRONT_STEP_MIDDLE_TO_LOW = 32,
    FRONT_STEP_LOW_TO_MIDDLE = 33,
    FRONT_STEP_SHOOTS_LOW = 35,
    FRONT_STEP_WAITS = 36,
    FRONT_STEP_HIT = 43
};

extern s32 space_mama_pause_frames; /* she does nothing while this counts down */
extern u8 space_mama_hit_count;     /* since the current list began */
extern u8 space_mama_advance_count; /* number of MAMA_WALK commands */
/* 1 to 3 from short to long, 4 for the shot without the machine */
extern u8 space_mama_beam_choice;
#define NO_THROW 255 /* for throw_from_part */

/* The circle she flies in the machine when she arrives */
extern s16 space_mama_circle_angle; /* 512 to a turn */
#define NO_CIRCLE -32000
extern s16 space_mama_circle_middle_x;
extern s16 space_mama_circle_middle_y;

extern u8 laid_pattern_number;
#define NO_PATTERN 255
#define PATTERN_ONE_ON_PLAYER 254 /* a single pot above the player */
extern u8 laid_pattern_delay;     /* frames until the first pot */
extern s16 laid_pot_ids[8][8];    /* by row and column, -1 for none */

/* bosses/space_mama_arena.c */
void space_mama_find_companions(void);
void space_mama_set_arena(Object *o);
u8 space_mama_arena_ready(Object *o);
s16 space_mama_put_on_edge(Object *o, u8 side);
void space_mama_circle_step(void);
void space_pot_break_up(Object *whole);
void space_pot_start_countdowns(void);

/* bosses/space_mama_commands.c */
void space_mama_lay_pots(Object *o);
void space_mama_set_type(Object *o, u8 as_space_mama);
u8 space_mama_read_commands(Object *o);

/* bosses/space_mama.c */
void space_mama_update(Object *o);
void space_mama_take_hit(Object *o, s16 part);
void space_shot_update(Object *o);
void space_pot_count_down(Object *o);

#endif
