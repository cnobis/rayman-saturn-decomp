/* Four object types share the sprites and steps of Mr Stone: the one in the fight, and three in the levels before it
   that walk, jump and shoot. */
#ifndef MR_STONE_H
#define MR_STONE_H

#include "boss.h"
#include "object.h"
#include "types.h"

enum {
    MR_STONE_STANDING,
    MR_STONE_WALKING,
    MR_STONE_IN_AIR
};

enum {
    MR_STONE_REST = 0,
    MR_STONE_STAND = 1,           /* between two moves */
    MR_STONE_STRIKE = 2,          /* shakes the ground, or sends a cloud shot */
    MR_STONE_SHAKE_AND_CATCH = 3, /* a boulder falls into his arms, continues with HOLD and THROW */
    MR_STONE_SHAKE = 4,           /* the screen shakes and a boulder falls on the player */
    MR_STONE_TURN = 5,
    MR_STONE_SEND_CAPS = 6,
    MR_STONE_FIRE = 7,         /* two sparks */
    MR_STONE_LOSE_BOULDER = 8, /* the fist has struck the boulder he held */
    MR_STONE_HIT = 9,
    MR_STONE_HOLD = 10,
    MR_STONE_THROW = 11,
    MR_STONE_LOOK_UP = 16, /* at the player above him */
    MR_STONE_IS_DEFEATED = 20,
    MR_STONE_CATCH_AND_THROW = 22 /* steps 3, 10 and 11 in one animation */
};

enum {
    MR_STONE_WALK_SLOW = 0,
    MR_STONE_WALK_FASTER = 1,
    MR_STONE_WALK_FASTEST = 2
};

enum {
    MR_STONE_KEEP_RISING = 0, /* follows MR_STONE_RISE */
    MR_STONE_DROP = 1,        /* walked off a ledge */
    MR_STONE_LANDED = 2,
    MR_STONE_RISE = 3,
    MR_STONE_FALL = 4,
    MR_STONE_LAND_HARD = 6 /* after a jump in the fight */
};

typedef struct {
    s16 unused[2];
    u8 hit_phase;   /* BLOW_NONE and so on */
    u8 saved_state; /* restored after a hit */
    u8 saved_step;
    s16 saved_command;
    s16 body_x; /* his head (for the collision with the stone pendulum) */
    s16 body_y;
    /* Next boulder of a row (3 once the row is complete). During the opening it is nonzero until the first boulder has
       been sent. A jump sets it to 1, and at the next wall he then continues his row of actions instead of restarting
       it. */
    u8 next_slot;
} MrStoneFight;

typedef struct {
    s16 pace;      /* 1 to 3 pixels per frame (0 or -1 if not set) */
    s16 countdown; /* WAITS_FOR_PLAYER, or the shake at the end counting up from SHAKE_BEGINS_AT to 0 */
    u8 unused[4];
    s16 pushes_camera; /* the right limit of the camera moves with him */
    s16 turns;         /* at the ends of the last ground */
    s16 limit_y;       /* the lower limit of the camera */
} MrStoneWalk;

#define WAITS_FOR_PLAYER -1 /* below the second drop, until the player has passed him */
#define SHAKE_BEGINS_AT -30

typedef union {
    MrStoneFight fight;
    MrStoneWalk walk;
} FightRecord;

/* Progress of a hit by the stone pendulum (in hit_phase) */
enum {
    BLOW_NONE,
    BLOW_LANDED,
    BLOW_SHOWN,   /* playing MR_STONE_HIT */
    BLOW_WAS_LAST /* no hit points left */
};

/* How a boulder comes into the level, and how it behaves after that. */
enum {
    BOULDER_LOBBED,      /* hops a short way ahead after he lost it, and he walks after it */
    BOULDER_THROWN,      /* bounces between the walls. The player can ride on it */
    BOULDER_IN_PLACE,    /* bounces on the spot until he comes. The first boulder, and a lobbed one that met a wall */
    BOULDER_TO_MR_STONE, /* falls to him and disappears when he holds it */
    BOULDER_ON_PLAYER,   /* falls from above the player and bursts on the ground */
    BOULDER_IN_ROW = 10  /* 10 to 12: fall like BOULDER_ON_PLAYER, but in a row 50 pixels apart */
};

#define NO_WALK_TARGET 9999

extern FightRecord fight_record;
/* Never set. At 0 the stone caps have one hit point and come in smaller groups, and he holds a boulder longer. */
extern s16 mr_stone_is_harder;
extern s16 mr_stone_action_row; /* advances with each hit */
extern s16 mr_stone_action_index;
extern s16 mr_stone_walk_target_x; /* NO_WALK_TARGET for none */
extern s16 mr_stone_strike_lands;  /* tells boulder_update to break a boulder */
extern u8 anim_ends_now;           /* 1 on the last frame of the current animation */

extern s16 stone_caps_left_to_send;
extern s16 boulder_ids[100]; /* object ids (including those of other types) */
extern s16 boulder_count;

/* bosses/mr_stone_pendulum.c */
void stone_pendulum_take_hit(Object *o, s16 zone);
void stone_pendulum_update(Object *o);
void pendulum_piece_bounce(Object *o);

/* bosses/mr_stone_shots.c */
void boulder_land(Object *o);
void stone_cap_send(Object *sender);
void boulder_send(Object *sender, s16 way);
void boulder_send_from_left(void);
void mr_stone_reset(Object *o);
void boulder_update(Object *o);
void cloud_shot_send(Object *sender);
void spark_shot_send_pair(Object *sender);

/* bosses/mr_stone.c */
void mr_stone_land(Object *o);
void mr_stone_update(Object *o);
void mr_stone_lose_boulder(Object *o);

/* bosses/mr_stone_walking.c */
void mr_stone_walking_update(Object *o);
void mr_stone_walking_set_pace(s16 pace);
void mr_stone_walking_land(Object *o);
void mr_stone_jumping_update(Object *o);
void mr_stone_jumping_land(Object *o);
void mr_stone_shooting_update(Object *o);

#endif
