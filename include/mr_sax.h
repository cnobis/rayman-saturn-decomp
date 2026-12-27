/* The player meets Mr Sax three times. TYPE_MR_SAX_PASSING blows one note and walks away, TYPE_MR_SAX_CHASING hunts
   the player through a level, and TYPE_MR_SAX is the fight at the end of the world. He can only be hurt by his own
   notes, once the player has struck them back. */
#ifndef MR_SAX_H
#define MR_SAX_H

#include "object.h"
#include "types.h"

typedef struct {
    u8 launch_type; /* a row of launch_type_table, or a LAUNCH_ value for a move */
    u8 pause;       /* one less than the rests before the next entry. 255 launches the next one in the same blow */
    s16 ends_row;   /* nonzero in the last entry of a row */
} LaunchPlanEntry;

/* Every hit advances to the next row. The last one repeats. */
#define LAUNCH_PLAN_ROWS 4

/* launch_type values that move him instead */
enum {
    LAUNCH_THREE_HOPS = 7,
    LAUNCH_TWO_HOPS = 8,
    LAUNCH_HOPS_AT_PLAYER = 9
};

/* hit_status */
enum {
    HIT_NONE = 0,
    HIT_LANDED = 1,  /* a blue note has struck him in this frame */
    HIT_ANSWERED = 2 /* playing the step for a hit */
};

/* Survives the change from one type to the next. */
typedef struct {
    s16 x; /* never read */
    s16 y;
    s16 hit_x; /* upper left corner of the box that a blue note has to touch */
    s16 hit_y;
    s16 launch_x; /* where a note comes out */
    s16 launch_y;
    s8 hit_status;
    u8 saved_hit_points; /* carried over from the chase to the last fight */
    u8 return_state;     /* restored after a hit */
    u8 return_step;
    s16 countdown; /* hops left, frames until the level ends, or the walking speed in the chase */
} MrSaxState;

extern u8 launch_type;
extern LaunchPlanEntry launch_plan_entry;
extern s16 launch_plan_row;
extern s16 launch_plan_index;
extern MrSaxState mr_sax_state;

/* bosses/mr_sax_notes.c */
void mr_sax_init(Object *o);
void note_update(Object *o);
void note_bomb_burst(Object *src);
void launched_object_take_hit(Object *o);
void launched_object_land(Object *o);
u8 mr_sax_next_plan_entry(void);
void mr_sax_launch(Object *o);

/* bosses/mr_sax.c */
void mr_sax_update(Object *o);
void mr_sax_land(Object *o);
void mr_sax_chasing_update(Object *o);
void mr_sax_chasing_land(Object *o);
void mr_sax_chasing_set_walk_speed(s16 count);
void mr_sax_passing_update(Object *o);
void mr_sax_passing_start(Object *o);
s32 mr_sax_chasing_hit_direction(void);

#endif
