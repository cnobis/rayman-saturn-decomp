/* Everything that moves in a level is an Object of 112 bytes (the player too). The sprites, animations and steps come
   from the world's files. */
#ifndef OBJECT_H
#define OBJECT_H

#include "types.h"

typedef struct {
    u32 pixels;
    s16 has_pixels;
    u16 color_type;
    s16 width;
    s16 height;
    u8 palette;
    u8 stored_flipped;
    u8 unk_E;
    u8 stored_width;
} SpriteInfo;

typedef struct {
    s8 flip;
    u8 x;
    u8 y;
    u8 sprite;
} FramePart;

/* Relative to the object */
typedef struct {
    u8 x;
    u8 y;
    u8 w;
    u8 h;
} FrameBox;

typedef struct {
    FramePart *parts;
    FrameBox *boxes; /* one per frame */
    u16 count;       /* parts per frame in the low 14 bits (see object_speed_from_step for the others) */
    u16 frame_count;
} Anim;

#define PART_COUNT(anim) ((anim)->count & 0x3FFF)

typedef struct {
    s8 speed_right; /* facing right */
    s8 speed_left;  /* facing left */
    u8 anim;
    u8 next_state;  /* follows when the animation ends */
    u8 next_step;
    u8 timing;      /* high nibble: game frames per animation frame, low nibble: GRAVITY_ */
    u8 sound;
    u8 flags;       /* STEP_ */
} Step;

/* Flags of a step. The upper three have other meanings for other types than the player. */
enum {
    STEP_LOW = 2,         /* low posture with the small box */
    STEP_TOUCHES = 4,     /* can touch the player */
    STEP_BACKWARD = 8,    /* plays the animation in reverse */
    STEP_VULNERABLE = 16, /* can be hit */
    STEP_CAN_ACT_IN_AIR = 32,
    STEP_CAN_ATTACK = 64,
    STEP_CAN_JUMP = 128
};

/* The same record with timing and flags as bit fields */
typedef struct {
    u8 unk_0[5];
    u8 pace : 4;
    u8 gravity : 4;
    u8 sound;
    u8 can_jump : 1;
    u8 can_attack : 1;
    u8 can_act_in_air : 1;
    u8 vulnerable : 1;
    u8 backward : 1;
    u8 touches : 1;
    u8 low : 1;
    u8 bit0 : 1;
} StepBits;

/* Gravity rules of a step (see object_apply_gravity) */
enum {
    GRAVITY_NONE = 0,
    GRAVITY_BY_FIRST_COUNT = 1,  /* when counts[0] is 0 */
    GRAVITY_BY_SECOND_COUNT = 2, /* when counts[1] is 0 */
    GRAVITY_TOWARD_1 = 3,        /* approaches 1 (for the super helicopter) */
    GRAVITY_TOWARD_MINUS_2 = 4,  /* approaches -2 (for a slow rise) */
    GRAVITY_UP_BY_FIRST_COUNT = 5,
    GRAVITY_EVERY_SECOND_FRAME = 6,
    GRAVITY_BY_PERIOD = 10,      /* every counts[1] frames */
    GRAVITY_UP_BY_PERIOD = 11
};

/* Fields named own_ mean something different for every type. The comments give the most common use. script_stack
   has room for one entry only, so a call within a call overwrites x and y. */
typedef struct {
    SpriteInfo *sprites;
    Anim *anims;
    s32 unk_08;
    Step **states;          /* states[state][step] */
    u8 *script;             /* 0 if it has none */
    s16 *script_labels;     /* positions in the script */
    s16 script_stack[1][2]; /* return position, remaining runs */
    s16 x;                  /* upper left corner (in level coordinates) */
    s16 y;
    s16 id;                 /* index in level_objects.list */
    s16 screen_x;
    s16 screen_y;
    s16 own_26;
    s16 start_x;
    s16 start_y;
    s16 speed_x;
    s16 speed_y;
    s16 blank_sprite;       /* compared with sprite 0 when drawing (always blank) */
    s16 script_pos;         /* -1 before the first command */
    s16 script_arg;         /* operand of the command, or the frames it still lasts */
    s16 link;               /* id of another object or -1 (for the player that of his platform) */
    s16 own_38;             /* for a platform the y move of the part the player stands on, own_3A the x move */
    s16 own_3A;
    s16 own_3C;
    s16 own_3E;
    s16 own_40;             /* for a platform the distance to the player's feet */
    s16 timer;              /* for the player the frames of protection left, or -1 */
    s16 last_cell;          /* last map cell (see object_point_enters_tile) */
    s16 scale;              /* 0 is full size */
    s16 hit_zones;          /* index of the first in the low 11 bits, number of zones above */
    s16 wake_delay;         /* frames until it may come back into play */
    u8 tile;                /* tiles at the feet and around them */
    u8 tile_left;
    u8 tile_right;
    u8 tile_above;
    u8 tile_below;
    u8 unk_51;
    u8 offset_x;            /* offset to the feet, and to the axis that a flip mirrors on */
    u8 offset_y;
    u8 anim;
    u8 frame;
    u8 state;
    u8 start_state;
    u8 step;
    u8 start_step;
    u8 command;             /* COMMAND_ */
    u8 counts[2];           /* frame counters for gravity */
    u8 anim_change;         /* 1: new step, 2: restart the animation */
    u8 own_5E[2];           /* often the top of the body and the part to follow */
    u8 hit_points;
    u8 start_hit_points;
    u8 unk_62;              /* set to 7 for many types (never read) */
    u8 type;                /* TYPE_ */
    u8 hit_test;            /* HIT_TEST_ or the index of the only part that can be hit */
    u8 entry_state;         /* ENTRY_ */
    u8 notice_range;        /* in pixels */
    u8 noticed;             /* 0: not noticed, 1: first frame, then 2 to 19 in a loop */
    u8 script_depth;        /* -1 when no call is open */
    u8 own_69;
    u8 layer;               /* 1 in front to 7 at the back, 0 is not drawn */
    u8 own_6B;
    u8 flags_base;          /* base address of the flags below (never read) */
    u8 flags;               /* OBJ_ */
    u8 flags2;              /* OBJ2_ */
    u8 unk_6F;
} Object;

/* Common to most types. object_update lets an object fall while it is in STATE_IN_AIR. */
enum {
    STATE_AT_REST = 0,
    STATE_WALKING = 1,
    STATE_IN_AIR = 2
};

/* hit_test, unless it is the index of a part */
enum {
    HIT_TEST_SPECIAL = 253, /* rule of the type */
    HIT_TEST_BOX = 254,
    HIT_TEST_PARTS = 255    /* several parts (chosen by the type) */
};

enum {
    OBJ_SCRIPT_ON = 1,    /* the script runs */
    OBJ_FLIP = 2,         /* faces right */
    OBJ_LISTED = 4,       /* already handled while the active list is built */
    OBJ_LINKED = 8,       /* in a group */
    OBJ_ACTIVE = 16,      /* in play: updated and drawn */
    OBJ_ALIVE = 32,       /* exists in the level */
    OBJ_SCRIPT_TEST = 64, /* result of the last COMMAND_TEST */
    OBJ_MARKED = 128      /* free for the type */
};

enum {
    OBJ2_SPLASHED = 64, /* has made its splash */
    OBJ2_CARRIES = 128  /* the player can stand on part own_5E[1] */
};

/* entry_state (see objects/in_play.c) */
enum {
    ENTRY_IN_PLAY = 0,
    ENTRY_MAY_ENTER = 1,     /* as soon as it is in range */
    ENTRY_MUST_LEAVE = 2,    /* has been reset and must go out of range first */
    ENTRY_OUT_WITH_GROUP = 4 /* out of range and waiting for the rest of its group */
};

/* flags as bit fields (reached through flags_base) */
typedef struct {
    u8 flags_base;
    u8 marked : 1;
    u8 script_test : 1;
    u8 alive : 1;
    u8 active : 1;
    u8 linked : 1;
    u8 listed : 1;
    u8 flip : 1;
    u8 script_on : 1;
} ObjectFlags;

/* The same bits from the start of the object. Some code forms the address this way. */
typedef struct {
    u8 unk_0[109];
    u8 marked : 1;
    u8 script_test : 1;
    u8 alive : 1;
    u8 active : 1;
    u8 linked : 1;
    u8 listed : 1;
    u8 flip : 1;
    u8 script_on : 1;
} ObjectFlagsAt;

/* flags2 as bit fields (reached through flags_base) */
typedef struct {
    u8 flags_base;
    u8 flags;
    u8 carries : 1;
    u8 splashed : 1;
    u8 anim_changed : 1; /* never read */
    u8 moved : 1;
    u8 bit3 : 1;
    u8 bit2 : 1;
    u8 bit1 : 1;
    u8 bit0 : 1;
} ObjectFlags2;

/* x and y as an array */
typedef struct {
    u8 unk_0[28];
    s16 place[2];
} ObjectPosition;

/* A box that can be hit */
typedef struct {
    s16 x;
    s16 y;
    u8 w;
    u8 h;
    u8 flags; /* 2: x and y are relative to the part, 4: for the fist only */
    u8 part;
} Zone;

/* Properties of a type (four bytes of flags) */
typedef struct {
    u8 acts_alone : 1;    /* enters and leaves play without its group */
    u8 is_bullet : 1;     /* takes the speeds of its step in every frame */
    u8 touched_later : 1; /* skipped in the first of the two passes for touches */
    u8 hurts_player : 1;
    u8 has_own_range : 1; /* handled by the switch in object_is_in_range */
    u8 notices_player : 1;
    u8 is_player : 1;
    u8 is_boss : 1;       /* its hit points are shown in a bar */

    u8 may_return_at_once : 1; /* can come back into play without going out of range */
    u8 stays_done : 1;         /* never comes back once it is done (see objects/done_bits.c) */
    u8 throws_back_harder : 1;
    u8 carries_on_parts : 1;
    u8 fine_speed_x : 1;       /* speed_x is in 1/16 pixel */
    u8 fine_speed_y : 1;       /* speed_y is in 1/16 pixel */
    u8 is_platform : 1;        /* goes through object_update_as_platform */
    u8 has_script : 1;

    u8 reads_ground : 1;
    u8 splashes_in_water : 1;
    u8 blocks_player : 1;
    u8 is_thrown_by_tile : 1; /* by TILE_THROWS_UP */
    u8 is_taken_by_touch : 1; /* collected or triggered by a touch */
    u8 leaves_for_good : 1;   /* removed from the level when out of range */
    u8 turns_at_walls : 1;    /* also at the ends of the level */
    u8 slows_down : 1;        /* loses x speed after a push */

    u8 sounds_unhurt : 1;      /* makes a sound when a fist hit does no damage */
    u8 sinks_in_water : 1;     /* disappears below the screen */
    u8 stops_under_ceiling : 1;
    u8 leaves_at_anim_end : 1; /* removed at the end of its animation */
    u8 blocks_narrowly : 1;    /* blocks_player with a smaller box */
    u8 unk_3_2 : 1;
    u8 unk_3_1 : 1;
    u8 unk_3_0 : 1;
} TypeFlags;

#define SCALE_HALF 256 /* value of scale for half size */

/* Special coordinates and distances */
enum {
    NO_TARGET = -32000,      /* steer_target_x, steer_target_y */
    FAR_AWAY = -32000,       /* position of an object outside the level */
    OUT_OF_REACH = 10000,    /* own_40 of an object the player cannot stand on */
    OUT_OF_REACH_NEAR = 1000 /* used by some platforms and boulders */
};

#define OBJECT_STEP(o) (o)->states[(o)->state][(o)->step]
#define OBJECT_STEP_BITS(o) ((StepBits *)&OBJECT_STEP(o))

#define STEP_GRAVITY(step) (((StepBits *)&(step))->gravity)

/* For a switch over state and step */
#define IN_STEP(state, step) (((state) << 8) + (step))

#define OBJECT_FLAGS(o) ((ObjectFlags *)&(o)->flags_base)
#define OBJECT_FLAGS2(o) ((ObjectFlags2 *)&(o)->flags_base)

/* True in the last game frame of the animation */
#define OBJECT_ANIM_ENDS(o) \
    ((OBJECT_STEP(o).flags & STEP_BACKWARD ? (o)->frame == 0 \
                                           : (o)->frame == (o)->anims[(o)->anim].frame_count - 1) \
     && frame_divider[OBJECT_STEP(o).timing >> 4] == 0)

extern TypeFlags type_flags[256];
extern s16 type_hit_zones[256];      /* start value of hit_zones */
extern s16 type_range_extra[2][256]; /* extra width and height of the range (see objects/in_play.c) */

extern u8 current_type; /* type of the object being updated */
extern Zone hit_zones[512];
/* One bit per object and level (part of the saved game) */
extern u8 object_done_bits[2688];
extern s16 life_gain_object_id;   /* status display object of an extra life, or -1 */
extern s16 full_health_object_id; /* the same for full health */
extern u8 standing_anim_swapped;  /* 1 during a boss fight */

extern s16 random_sum;   /* running sum of random_up_to */
extern s16 random_count; /* numbers drawn so far */

/* objects/targets.c */
void object_steer_to_target(Object *o, u8 period, u8 weight_x, u8 weight_y);
s16 object_at_target(Object *o);
s16 object_ground_y(Object *o);

/* objects/follow_part.c */
void object_follow_part(Object *follower, Object *leader, u8 part, s16 off_x, s16 off_y);
Object *level_find_type(s32 type);
Object *level_find_idle_type(u8 type);

/* objects/basics.c */
s16 object_anim_frames_left(Object *o, u8 times);
void object_frame_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h);
s32 object_pan_unused_argument(void);
s32 object_sound_unused_argument(void);
u8 tile_at(s16 x, s16 y);
void object_set_step(Object *o, u8 step);
void object_set_state(Object *o, u8 state);
void object_set_state_and_step(Object *o, u8 state, u8 step);
s16 object_probe_dx(Object *o);
s16 object_probe_dy(Object *o);
s16 object_probe_turn_mark(Object *o, s16 dx, s16 dy);
void object_track_part(Object *o, Anim *anim, Anim *old_anim, s16 old_frame);
s32 object_part_box(Object *o, s16 part, s16 *x, s16 *y, s16 *w, s16 *h);
void object_hit_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h);
void mr_stone_body_boxes(Object *o, s16 *x, s16 *y, s16 *w, s16 *h, s16 *below_x, s16 *below_y, s16
                                    *below_w, s16 *below_h);
s16 random_up_to(s16 max);
void object_face_player(Object *o);
s16 object_player_in_zone(Object *o);
void object_update_screen_pos(Object *o);

/* objects/tiles_at_feet.c */
void object_turn_at_edge(Object *o);
u8 tile_at_cell(s16 column, s16 row);
u8 object_read_ground(Object *o);

/* objects/changes.c */
void object_thrown_by_fist(Object *o, s16 push);
void object_scatter_walkers(Object *o, u8 count);
void level_init_type_tables(void);
void object_remove_at_anim_end(Object *o);
void object_take_fist_damage(Object *o);
void object_aim_at_saved_position(Object *o, s16 *vx, s16 *vy, s16 pace_x, s16 pace_y);

/* objects/ground_and_walls.c */
s16 tile_is_block(s16 x, s16 y);
s16 tile_ground_distance(s16 tile, s16 x, s16 y);
s16 tile_unless_above_ground(s16 tile, s16 x, s16 y);
s32 object_find_block_above(Object *o, u8 rows);
u8 object_find_wall(Object *o, u8 behind);
void object_leave_ground(Object *o);
u8 object_on_throwing_tile(Object *o);
void object_follow_ground(Object *o);
void object_put_on_ground(Object *o);

/* objects/hit_boxes.c */
Zone *object_hit_zone(Object *o, s16 i);
s16 boxes_meet(s16 ax, s16 ay, s16 aw, s16 ah, s16 bx, s16 by, s16 bw, s16 bh);
s16 object_meets_box_in_zones(s16 hitter, s16 bx, s16 by, s16 bw, s16 bh, Object *o);
s16 object_meets_box(s16 type, s16 x, s16 y, s16 w, s16 h, Object *o);

/* objects/notice_player.c */
void object_notice_player(Object *o);

/* objects/contacts.c */
void object_strike_other_objects(Object *o, s16 inset);
s16 object_point_enters_tile(Object *o, s16 dx, s16 dy);
void object_bounce_on_tile(Object *o);

/* objects/script_commands.c */
void object_follow_command(Object *o);

/* objects/setup.c */
void object_reset(Object *o);
void level_set_up_objects(u8 record_start);

/* objects/speed.c */
s16 speed_to_frame_pixels(s16 speed);
void object_speed_from_step(Object *o);

/* objects/in_play.c */
void object_leave_play(Object *o);
void object_enter_play(Object *o, u8 mark);
void object_decide_in_play(s16 x, s16 y, Object *o);

/* objects/step.c */
s16 object_apply_gravity(Object *o);
void object_set_frame(Object *o, u8 n);
void object_animate(Object *o);

/* objects/bounce.c */
void object_bounce_then_set(Object *o, u8 state, u8 step);
void object_throw_up_from_ground(Object *o);
void object_bounce_without_brake(Object *o, s16 less_high, s16 rebound);
void object_bounce_with_brake(Object *o, s16 less_high, s16 rebound);

/* objects/fall.c */
void object_fall(Object *o);

/* objects/move.c */
void object_move(Object *o);

/* objects/react_to_player.c */
void object_react_to_player(Object *o);

/* objects/update.c */
void object_update(Object *o);
void type_routines_init(void);

/* objects/active_objects.c */
void objects_build_active_list(void);
void player_add_life(void);
void objects_animate(void);
void objects_update(void);
void objects_move(void);
void objects_update_screen_pos(void);

/* objects/linked_groups.c */
void pirate_ship_remove_group(void);
void groups_release_triggers(void);
void object_leave_group(Object *o);
void groups_check_types(void);

/* objects/done_bits.c */
void object_set_done(s16 id);
u8 object_is_done(s16 id);

#endif
