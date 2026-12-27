/* Mr Skops in levels 10 and 11.

   In level 10 the player only has to survive him. His stamps bring crystals down from the ceiling, he drives the player
   back, and while the floor rises above the lava he shoots the crystals that still hang with sparks from his tail.

   Level 11 is the real fight. His spark chases the player, or the player's fist while that is flying, and it is the
   only thing that can hurt him. The player has to lead it back into him with the fist.

   In both levels he also throws a claw that slows down and comes back like a boomerang.

   The spark itself is only a position. Every third frame it spawns a trail object, and those are what you see. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "calls.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "mr_skops.h"
#include "object_types.h"
#include "player.h"
#include "player_steps.h"
#include "progress.h"
#include "script.h"
#include "slave_cpu.h"
#include "sound.h"
#include "sounds.h"

#define CRYSTAL_COUNT 8

/* The spark is drawn with objects of TYPE_FAIRY_DUST, whose visible middle is this far right of and below their x
   and y. */
#define SPARK_MIDDLE 120

/* Pixels the floor rises, and frames the ground goes on shaking */
#define FIRST_RISE 96
#define SECOND_RISE 196
#define SHAKE_AFTER_RISE 60

/* mr_skops_phase */
enum {
    PHASE_STAMPS = 0,
    PHASE_DRIVES_PLAYER = 1, /* his stamps shake the player off a ledge */
    PHASE_SHOOTS = 2,
    PHASE_LEAVES = 3,
    PHASE_LAST_LEVEL = 4 /* level 11 (never tested) */
};

/* floor_rise_type */
enum {
    NO_RISE = 0,
    RISE_FIRST = 1,
    RISE_SECOND = 2
};

/* Steps in state 0. The last one is in state 1. */
enum {
    MR_SKOPS_SLEEPS = 0,
    MR_SKOPS_WAKES = 1,
    MR_SKOPS_RESTS = 2,
    MR_SKOPS_RESTS_AGAIN = 3,
    MR_SKOPS_STAMPS = 4,
    MR_SKOPS_RAISES_TAIL = 5,
    MR_SKOPS_SHOOTS = 7,
    MR_SKOPS_THROWS = 8,
    MR_SKOPS_WAITS_FOR_CLAW = 9,
    MR_SKOPS_TAKES_CLAW = 10,
    MR_SKOPS_IS_HIT = 11,
    MR_SKOPS_DIES = 12,

    MR_SKOPS_WALKS_BACK = 15 /* to the right */
};

/* Animation frames that trigger something */
enum {
    FRAME_SHOOTS = 9,
    FRAME_CLAWS_LAND = 27,
    FRAME_THROWS = 65,
    FRAME_CLAW_IS_BACK = 7,
    FRAME_AWAKE = 81,
    FRAME_DEAD = 126
};

/* Script labels */
enum {
    LABEL_WAKES = 2,
    LABEL_STAMPS = 3, /* once, then rests */
    LABEL_WALKS_BACK = 4,
    LABEL_DRIVES_PLAYER = 5, /* loops: forward, rest, back, stamp */
    LABEL_LEAVES_FIRST = 6,  /* stamps, runs to the right and leaps up */
    LABEL_WALKS_ASIDE = 7,
    LABEL_WAITS_FOR_CLAW = 9,
    LABEL_LEAVES_SECOND = 11, /* the same with a longer run */
    LABEL_LAST_LEVEL = 12,
    LABEL_COMES_NEARER = 13 /* walks left and raises his tail */
};

enum {
    CRYSTAL_HANGS = 7, /* in state 0 */
    CRYSTAL_STATE_FALLS = 2,
    CRYSTAL_FALLS = 2
};

/* TYPE_FAIRY_DUST, when it is part of the spark */
enum {
    SPARK_STATE = 3,
    SPARK_TRAIL = 0, /* shrinking ball of light */
    SPARK_PIECE = 2
};

/* The crystals from left to right, and three orders to drop them in. The index starts at 0, 8 or 16 and may run on
   into the next order. */
extern s8 crystal_target_ids[CRYSTAL_COUNT];
extern s8 crystal_target_order[3 * CRYSTAL_COUNT];
extern s8 crystal_target_order_index;

extern s8 lava_count;
extern s8 lava_indices[20];

extern s32 floor_shake_frames;

extern s16 mr_skops_spark_x;
extern s16 mr_skops_spark_y;
extern s16 mr_skops_spark_speed_x;
extern s16 mr_skops_spark_speed_y;
extern s16 mr_skops_spark_target_x;
extern s16 mr_skops_spark_target_y;
extern s16 crystal_in_turn_id;         /* the next to fall (for the stamps too) */
extern s16 mr_skops_spark_speed_shift; /* always 3 (8 pixels per frame over both axes) */

extern s16 mr_skops_spark_burst_speeds_x[8];
extern s16 mr_skops_spark_burst_speeds_y[8];

extern s16 mr_skops_claw_index;
extern s16 mr_skops_phase_count;   /* stamps in the first two phases, progress in the others */
extern s16 mr_skops_pushed_frames; /* frames in which the fist pushed him back */

#define CRYSTAL_IN_TURN crystal_target_ids[crystal_target_order[crystal_target_order_index]]

void crystal_target_swap_ids(s32 first_place, s32 second_place) {
    s8 *first = &crystal_target_ids[first_place];
    s8 *second = &crystal_target_ids[second_place];
    s8 first_id = *first;

    *first = *second;
    *second = first_id;
}

/* A demo always gets the second order of the crystals. */
void mr_skops_prepare_level10(void) {
    Object *o;
    s32 i, count;
    s32 found;
    s32 place;
    s32 swapped;

    mr_skops_is_ready = 1;
    lava_count = 0;
    found = 0;
    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        if (o->type == TYPE_CRYSTAL_TARGET) {
            crystal_target_ids[found++] = o->id;
        } else if (o->type == TYPE_MR_SKOPS_CLAW) {
            mr_skops_claw_index = i;
        } else if (o->type == TYPE_LAVA) {
            lava_indices[lava_count] = i;
            lava_count++;
        }
    }
    do {
        swapped = 0;
        for (place = 0; place < CRYSTAL_COUNT - 1; place++) {
            if (level_objects.list[crystal_target_ids[place]].x
                > level_objects.list[crystal_target_ids[place + 1]].x) {
                crystal_target_swap_ids(place, place + 1);
                swapped = 1;
            }
        }
    } while (swapped);
    if (demo_playing != 0)
        crystal_target_order_index = CRYSTAL_COUNT;
    else
        crystal_target_order_index = (s16)random_up_to(177) % 3 * CRYSTAL_COUNT;
    crystal_in_turn_id = CRYSTAL_IN_TURN;
    floor_rise_type = NO_RISE;
    level_map_height = 32;
    arena_y_max = 288;
    camera_y_max = 288;
    floor_shake_frames = 0;
    for (place = 0; place < lava_count; place++) {
        level_objects.list[lava_indices[place]].start_y = (level_map_height << 4) - 60;
        level_objects.list[lava_indices[place]].y = level_objects.list[lava_indices[place]].start_y;
    }
}

void mr_skops_spark_leave_trail(s16 x, s16 y) {
    Object *o = level_objects.list;
    u8 count = level_objects.count;
    s16 found = 0;
    s16 i = 0;

    do {
        if (o->type == TYPE_FAIRY_DUST && !(o->flags & OBJ_ACTIVE))
            found = 1;
        o++;
        i++;
    } while (!found && i < count);
    o--;
    if (found) {
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->flags2 &= ~OBJ2_SPLASHED;
        o->x = x;
        o->y = y;
        o->speed_x = 0;
        o->speed_y = 0;
        object_set_state(o, SPARK_STATE);
        object_set_step(o, SPARK_TRAIL);
    }
}

/* Takes eight consecutive objects from the eleventh of TYPE_FAIRY_DUST on, even if they are in use. */
void mr_skops_spark_burst(s16 x, s16 y) {
    Object *flash;
    Object *piece;
    s16 i;

    flash = sparkle_allocate();
    if (flash != 0) {
        flash->x = x + 64;
        flash->y = y + 64;
        flash->flags |= OBJ_ACTIVE;
        flash->layer = 1;
        flash->own_3C = 0;
        object_update_screen_pos(flash);
    }
    CALLED_AS(int (*)(), slave_queue_particle_burst)(x + 140, y + 32);
    piece = level_find_type(TYPE_FAIRY_DUST) + 10;
    /* A for loop compiles differently. */
    i = 0;
    do {
        piece->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        piece->x = x + 8;
        piece->y = y;
        piece->state = SPARK_STATE;
        piece->step = SPARK_PIECE;
        piece->speed_x = mr_skops_spark_burst_speeds_x[i];
        piece->speed_y = mr_skops_spark_burst_speeds_y[i];
        piece->frame = 2;
        piece++;
        i++;
    } while (i < 8);
}

/* Flies straight for ten frames, then steers by one pixel per frame every fourth frame. */
void mr_skops_spark_move_level10(void) {
    Object *crystal;
    s16 dx, dy, distance;
    s16 steers;

    if (mr_skops_spark_frames_left == 0)
        return;
    crystal = &level_objects.list[crystal_in_turn_id];
    mr_skops_spark_speed_shift = 3;
    mr_skops_spark_frames_left--;
    dy = mr_skops_spark_target_y - mr_skops_spark_y;
    dx = mr_skops_spark_target_x - mr_skops_spark_x;
    distance = ABS(dx) + ABS(dy);
    if (distance < 8) {
        object_set_state(crystal, CRYSTAL_STATE_FALLS);
        object_set_step(crystal, CRYSTAL_FALLS);
    }
    if (distance > 0) {
        /* from here on the wanted speed */
        dx = signed_shift_left(dx, mr_skops_spark_speed_shift) / distance;
        dy = signed_shift_left(dy, mr_skops_spark_speed_shift) / distance;
    }
    steers = frame_divider[4] == 0 && mr_skops_spark_frames_left < 50;
    if (steers) {
        mr_skops_spark_speed_x += SIGN(dx - mr_skops_spark_speed_x);
        mr_skops_spark_speed_y += SIGN(dy - mr_skops_spark_speed_y);
    }
    mr_skops_spark_x += mr_skops_spark_speed_x;
    mr_skops_spark_y += mr_skops_spark_speed_y;
    if (frame_divider[3] == 0 && distance != 0)
        mr_skops_spark_leave_trail(mr_skops_spark_x, mr_skops_spark_y);
}

/* Steers toward the fist four times as fast as toward the player. */
void mr_skops_spark_move_level11(void) {
    Object *target;
    s16 dx, dy, distance;
    s16 steers;

    if (mr_skops_spark_frames_left == 0)
        return;
    mr_skops_spark_frames_left--;
    if (player_fist.flying != 0) {
        target = &level_objects.list[fist_id];
        mr_skops_spark_speed_shift = 3;
        mr_skops_spark_target_x = target->x + target->offset_x - 104;
        mr_skops_spark_target_y = target->y + target->own_5E[0] - SPARK_MIDDLE;
        steers = frame_divider[2] == 0;
    } else {
        target = &player;
        mr_skops_spark_speed_shift = 3;
        mr_skops_spark_target_x = target->x + target->offset_x - SPARK_MIDDLE;
        mr_skops_spark_target_y = target->y + target->offset_y - 140;
        steers = frame_divider[8] == 0;
    }
    dy = mr_skops_spark_target_y - mr_skops_spark_y;
    dx = mr_skops_spark_target_x - mr_skops_spark_x;
    distance = ABS(dx) + ABS(dy);
    if (distance > 0) {
        /* from here on the wanted speed */
        dx = signed_shift_left(dx, mr_skops_spark_speed_shift) / distance;
        dy = signed_shift_left(dy, mr_skops_spark_speed_shift) / distance;
    }
    if (steers) {
        mr_skops_spark_speed_x += SIGN(dx - mr_skops_spark_speed_x);
        mr_skops_spark_speed_y += SIGN(dy - mr_skops_spark_speed_y);
    }
    mr_skops_spark_x += mr_skops_spark_speed_x;
    mr_skops_spark_y += mr_skops_spark_speed_y;
    if (mr_skops_spark_x < -150) {
        mr_skops_spark_speed_x = -mr_skops_spark_speed_x;
        mr_skops_spark_x = mr_skops_spark_x + mr_skops_spark_speed_x + mr_skops_spark_speed_x;
    }
    if (frame_divider[3] == 0 && distance != 0)
        mr_skops_spark_leave_trail(mr_skops_spark_x, mr_skops_spark_y);
    if (mr_skops_spark_frames_left == 0) {
        mr_skops_spark_x = FAR_AWAY;
        mr_skops_spark_y = FAR_AWAY;
    }
}

void mr_skops_spark_send_level10(s16 x, s16 y) {
    Object *crystal;

    crystal_target_order_index++;
    crystal_in_turn_id = CRYSTAL_IN_TURN;
    crystal = &level_objects.list[crystal_in_turn_id];
    /* 255 never happens in this level. */
    if (mr_skops_spark_frames_left != 255)
        mr_skops_spark_frames_left = 60;
    mr_skops_spark_x = x -= 80;
    mr_skops_spark_speed_x = -4;
    mr_skops_spark_y = y -= 10;
    mr_skops_spark_speed_y = 4;
    mr_skops_spark_target_x = crystal->x + crystal->offset_x - SPARK_MIDDLE;
    mr_skops_spark_target_y = crystal->y + crystal->own_5E[0] - SPARK_MIDDLE;
    mr_skops_spark_leave_trail(x, y);
}

/* The target set here only lasts until mr_skops_spark_move_level11 runs. */
void mr_skops_spark_send_level11(s16 x, s16 y) {
    Object *target;

    if (player_fist.flying)
        target = &level_objects.list[fist_id];
    else
        target = &player;
    mr_skops_spark_frames_left = 120;
    mr_skops_spark_x = x -= 80;
    mr_skops_spark_speed_x = -4;
    mr_skops_spark_y = y -= 10;
    mr_skops_spark_speed_y = 2;
    mr_skops_spark_target_x = target->x + target->offset_x - SPARK_MIDDLE;
    mr_skops_spark_target_y = target->y + target->own_5E[0] - SPARK_MIDDLE;
    mr_skops_spark_leave_trail(x, y);
}

void mr_skops_throw_claw(Object *o) {
    Object *claw = &level_objects.list[mr_skops_claw_index];

    claw->flags |= OBJ_ALIVE;
    claw->x = o->x;
    claw->y = o->y;
    claw->speed_x = -128;
    claw->speed_y = 0;
    object_update_screen_pos(claw);
}

/* Throws the player to the left and gives him 40 safe frames. */
s32 mr_skops_hit_direction(void) {
    player.timer = 40;
    return -1;
}

/* To raise the floor, this lowers the bottom of the camera and the arena one pixel at a time. The lava moves up with
   it, and every 16 pixels the map loses its bottom row. The rise is called off when the player dies or completes the
   level. */
void level10_raise_floor(void) {
    s16 i;

    if (player_mode == MODE_DYING || (player.state == PLAYER_IN_AIR && player.step == AIR_DIE)
        || (player.state == PLAYER_SPECIAL && (player.step == MOVE_LEVEL_DONE || player.step == MOVE_WORLD_DONE))) {
        floor_rise_type = NO_RISE;
        floor_rise_steps = 0;
    }
    if (floor_shake_frames != 0) {
        floor_shake_frames--;
        if (frame_divider[4] > 1)
            camera_x += 2;
        else
            camera_x -= 2;
    }
    if (((floor_rise_steps < FIRST_RISE && floor_rise_type == RISE_FIRST)
         || (floor_rise_steps < SECOND_RISE && floor_rise_type == RISE_SECOND))
        && ((floor_rise_type == RISE_FIRST && frame_divider[2] == 0)
            || (floor_rise_type == RISE_SECOND && frame_divider[4] == 0))) {
        if (frame_divider[4] > 1)
            camera_x += 3;
        else
            camera_x -= 3;
        camera_y_max--;
        arena_y_max--;
        floor_rise_steps++;
        if (floor_rise_steps % 16 == 0)
            level_map_height--;
        for (i = 0; i < lava_count; i++) {
            level_objects.list[lava_indices[i]].y--;
            level_objects.list[lava_indices[i]].start_y--;
            /* In the first rise the lava also gains on the floor. */
            if (floor_rise_type == RISE_FIRST && frame_divider[10] == 0) {
                level_objects.list[lava_indices[i]].y--;
                level_objects.list[lava_indices[i]].start_y--;
            }
            if (level_objects.list[lava_indices[i]].y < camera_y_max + 144)
                level_objects.list[lava_indices[i]].y = camera_y_max + 144;
        }
    }
    if (floor_rise_steps == FIRST_RISE && floor_rise_type == RISE_FIRST) {
        floor_rise_steps = 0;
        floor_rise_type = NO_RISE;
        floor_shake_frames = SHAKE_AFTER_RISE;
    }
    if (floor_rise_steps == SECOND_RISE && floor_rise_type == RISE_SECOND) {
        floor_rise_steps = 0;
        floor_rise_type = NO_RISE;
        floor_shake_frames = SHAKE_AFTER_RISE;
    }
}

/* Five stamps with the claw in between. */
void mr_skops_update_phase0(Object *o) {
    u8 state = o->state;
    s16 step = o->step;
    Object *crystal = &level_objects.list[crystal_in_turn_id];

    if (state != 0)
        return;
    switch (step) {
    case MR_SKOPS_STAMPS:
        if (o->frame != FRAME_CLAWS_LAND)
            break;
        /* This animation frame lasts two game frames. Ignore the second. */
        if (camera_shake_step != 0)
            break;
        camera_shake_step = 1;
        mr_skops_phase_count++;
        if (crystal->step == CRYSTAL_HANGS) {
            object_set_state(crystal, CRYSTAL_STATE_FALLS);
            object_set_step(crystal, CRYSTAL_FALLS);
            crystal_target_order_index++;
            crystal_in_turn_id = CRYSTAL_IN_TURN;
        }
        if (mr_skops_phase_count == 4)
            script_go_to_label(o, LABEL_WALKS_BACK, 1);
        if (mr_skops_phase_count == 5) {
            mr_skops_phase++;
            mr_skops_phase_count = 0;
            mr_skops_pushed_frames = 0;
            script_go_to_label(o, LABEL_DRIVES_PLAYER, 1);
            /* mr_skops_spark_send_level10 increments it before shooting. */
            crystal_target_order_index--;
        }
        break;
    case MR_SKOPS_RESTS:
    case MR_SKOPS_RESTS_AGAIN:
        if (mr_skops_last_action_step == MR_SKOPS_STAMPS) {
            object_set_step(o, MR_SKOPS_THROWS);
            mr_skops_last_action_step = MR_SKOPS_THROWS;
        } else {
            object_set_step(o, MR_SKOPS_STAMPS);
            script_go_to_label(o, LABEL_STAMPS, 1);
            mr_skops_last_action_step = MR_SKOPS_STAMPS;
        }
        break;
    }
}

/* His script moves him. Each of the three stamps makes a hanging player fall. */
void mr_skops_update_phase1(Object *o) {
    s16 state = o->state;
    s16 step = o->step;

    if (state == 0 && step == MR_SKOPS_STAMPS && o->frame == FRAME_CLAWS_LAND && camera_shake_step == 0) {
        camera_shake_step = 1;
        mr_skops_phase_count++;
        if (player.state == PLAYER_HANGING) {
            object_set_state(&player, PLAYER_IN_AIR);
            object_set_step(&player, AIR_FALL);
        }
        if (mr_skops_phase_count == 3) {
            mr_skops_phase++;
            mr_skops_spark_frames_left = 0;
            script_go_to_label(o, LABEL_LEAVES_FIRST, 1);
            mr_skops_phase_count = 0;
            o->frame = 0;
        }
    }
}

/* A stamp starts the first rise, and he leaps to a ledge further up. From there he shoots a spark as soon as the
   previous one is gone. The stamp frame lasts two game frames and brings mr_skops_phase_count to 2, so the phase
   ends with the third spark. */
void mr_skops_update_phase2(Object *o) {
    s16 state = o->state;
    s16 step = o->step;

    mr_skops_spark_move_level10();
    if (state == 0) {
        switch (step) {
        case MR_SKOPS_STAMPS:
            switch (mr_skops_phase_count) {
            case 0:
                if (o->frame == FRAME_CLAWS_LAND) {
                    mr_skops_phase_count++;
                    floor_rise_type = RISE_FIRST;
                }
                break;
            case 1:
                if (o->frame == FRAME_CLAWS_LAND) {
                    mr_skops_phase_count++;
                    camera_shake_step = 1;
                }
                break;
            }
            break;
        case MR_SKOPS_RESTS:
        case MR_SKOPS_RESTS_AGAIN:
            object_set_step(o, MR_SKOPS_RAISES_TAIL);
            break;
        case MR_SKOPS_SHOOTS:
            if (o->frame == FRAME_SHOOTS && mr_skops_spark_frames_left == 0) {
                mr_skops_spark_send_level10(o->x, o->y);
                if (++mr_skops_phase_count == 5) {
                    script_go_to_label(o, LABEL_WALKS_ASIDE, 1);
                    mr_skops_phase_count = 0;
                    mr_skops_phase++;
                }
            }
            break;
        }
    } else if (state == 1) {
        /* He was pushed part of the way by the fist, so the run is shortened by as many frames. */
        if (step == MR_SKOPS_WALKS_BACK && o->script_arg == mr_skops_pushed_frames)
            o->script_arg = 0;
    }
}

/* One more stamp for the second rise, then he leaves. */
void mr_skops_update_phase3(Object *o) {
    s16 state = o->state;
    s16 step = o->step;

    mr_skops_spark_move_level10();
    if (state == 0) {
        switch (step) {
        case MR_SKOPS_STAMPS:
            if (o->frame == FRAME_CLAWS_LAND && mr_skops_phase_count == 1) {
                mr_skops_phase_count++;
                floor_rise_type = RISE_SECOND;
            }
            break;
        case MR_SKOPS_RESTS:
            if (mr_skops_phase_count == 0) {
                mr_skops_phase_count++;
                script_go_to_label(o, LABEL_LEAVES_SECOND, 1);
            } else if (mr_skops_phase_count == 2) {
                object_set_state(o, 1);
                object_set_step(o, MR_SKOPS_WALKS_BACK);
                o->speed_x = 3;
            }
            break;
        }
    }
}

/* He catches the claw when it comes back at a speed of 110. */
void mr_skops_update_throw(Object *o) {
    if (o->state != 0)
        return;
    if (o->step == MR_SKOPS_THROWS) {
        if (o->frame == FRAME_THROWS) {
            mr_skops_throw_claw(o);
            object_set_step(o, MR_SKOPS_WAITS_FOR_CLAW);
            script_go_to_label(o, LABEL_WAITS_FOR_CLAW, 1);
        }
    } else if (o->step == MR_SKOPS_WAITS_FOR_CLAW) {
        level_objects.list[mr_skops_claw_index].speed_x += 2;
        /* compiles differently without the minus signs */
        if (-level_objects.list[mr_skops_claw_index].speed_x == -110)
            object_set_step(o, MR_SKOPS_TAKES_CLAW);
    } else if (o->step == MR_SKOPS_TAKES_CLAW && o->frame == FRAME_CLAW_IS_BACK) {
        ((ObjectFlags *)&level_objects.list[mr_skops_claw_index].flags_base)->alive = 0;
        level_objects.list[mr_skops_claw_index].x = FAR_AWAY;
        level_objects.list[mr_skops_claw_index].y = FAR_AWAY;
    }
}

void mr_skops_check_own_spark(Object *o) {
    s16 x = mr_skops_spark_x + SPARK_MIDDLE;
    s16 y = mr_skops_spark_y + SPARK_MIDDLE;
    s16 touched = -1;
    s16 size = 16; /* the constant alone compiles differently */

    if (o->state != 0 || (o->step != MR_SKOPS_IS_HIT && o->step != MR_SKOPS_DIES))
        touched = object_meets_box_in_zones(TYPE_MR_SKOPS, x, y, size, size, o);
    if (touched != -1) {
        object_set_step(o, MR_SKOPS_IS_HIT);
        mr_skops_spark_burst(mr_skops_spark_x, mr_skops_spark_y);
        mr_skops_spark_x = FAR_AWAY;
        mr_skops_spark_y = FAR_AWAY;
        mr_skops_spark_frames_left = 0;
        if (--o->hit_points == 1)
            script_go_to_label(o, LABEL_COMES_NEARER, 1);
        if (o->hit_points == 0) {
            object_set_step(o, MR_SKOPS_DIES);
            boss_defeated = 1;
        }
    }
}

/* Bug: he counts as defeated from the first frame of the level. */
void mr_skops_end_level11(Object *o) {
    progress_flags[0] |= MR_SKOPS_DEFEATED;
    if (o->state == 0 && o->step == MR_SKOPS_DIES && o->frame > FRAME_DEAD) {
        o->frame = 129;
        level_ending = 1;
        player_end_level_move();
    }
}

/* In level 10 the player gets hurt if he runs past Mr Skops. */
void mr_skops_update(Object *o) {
    s16 state = o->state;
    s16 step = o->step;
    s16 i;
    Object *candidate;

    if (state == 0 && step == MR_SKOPS_WAKES) {
        if (o->frame == 0)
            object_play_sound(SOUND_MR_SKOPS_1, o->id);
        if (o->frame == 50)
            object_play_sound(SOUND_MR_SKOPS_2, o->id);
        if (o->frame == 100)
            object_play_sound(SOUND_MR_SKOPS_3, o->id);
    }
    if (current_level == 10) {
        object_follow_command(o);
        if (mr_skops_is_ready == 0)
            mr_skops_prepare_level10();
        mr_skops_update_throw(o);
        level10_raise_floor();
        if (player.x > o->x + o->offset_x && player_mode != MODE_DYING)
            player_take_hit(1, o);
        switch (mr_skops_phase) {
        case PHASE_STAMPS:
            mr_skops_update_phase0(o);
            break;
        case PHASE_DRIVES_PLAYER:
            mr_skops_update_phase1(o);
            break;
        case PHASE_SHOOTS:
            mr_skops_update_phase2(o);
            break;
        case PHASE_LEAVES:
            mr_skops_update_phase3(o);
            break;
        }
    } else if (current_level == 11) {
        if (mr_skops_is_ready == 0) {
            hit_point_bar_on = 1;
            o->hit_points = o->start_hit_points;
            for (i = 0, candidate = level_objects.list; i < level_objects.count; i++, candidate++) {
                if (candidate->type == TYPE_MR_SKOPS_CLAW) {
                    mr_skops_claw_index = i;
                    break;
                }
            }
            script_go_to_label(o, LABEL_LAST_LEVEL, 1);
            object_set_state(o, 0);
            object_set_step(o, MR_SKOPS_RAISES_TAIL);
            mr_skops_is_ready = 1;
            mr_skops_phase = PHASE_LAST_LEVEL;
        }
        object_follow_command(o);
        mr_skops_spark_move_level11();
        mr_skops_update_throw(o);
        mr_skops_check_own_spark(o);
        mr_skops_end_level11(o);
        if (state == 0) {
            switch (step) {
            case MR_SKOPS_SHOOTS:
                if (o->frame == FRAME_SHOOTS && mr_skops_spark_frames_left == 0) {
                    mr_skops_spark_frames_left = 255;
                    mr_skops_spark_send_level11(o->x, o->y);
                }
                break;
            case MR_SKOPS_RESTS:
            case MR_SKOPS_RESTS_AGAIN:
                if (mr_skops_last_action_step == MR_SKOPS_RAISES_TAIL) {
                    object_set_step(o, MR_SKOPS_THROWS);
                    mr_skops_last_action_step = MR_SKOPS_THROWS;
                } else {
                    object_set_step(o, MR_SKOPS_RAISES_TAIL);
                    mr_skops_last_action_step = MR_SKOPS_RAISES_TAIL;
                }
                break;
            }
        }
    }
}

void mr_skops_notice_player(Object *o) {
    s16 state = o->state;
    s16 step = o->step;

    switch (mr_skops_phase) {
    case PHASE_STAMPS:
        if (state == 0) {
            switch (step) {
            case MR_SKOPS_SLEEPS:
                object_set_step(o, MR_SKOPS_WAKES);
                script_go_to_label(o, LABEL_WAKES, 1);
                mr_skops_phase_count = 0;
                break;
            case MR_SKOPS_RESTS:
            case MR_SKOPS_RESTS_AGAIN:
                object_set_step(o, MR_SKOPS_STAMPS);
                script_go_to_label(o, LABEL_STAMPS, 1);
                break;
            }
        }
        break;
    case PHASE_DRIVES_PLAYER:
        break;
    case PHASE_SHOOTS:
        break;
    }
}

/* The fist costs him no hit points. In PHASE_DRIVES_PLAYER it pushes him back 2 pixels per frame. */
void mr_skops_take_hit(Object *o) {
    s16 state = o->state;
    s16 step = o->step;

    switch (mr_skops_phase) {
    case PHASE_STAMPS:
        if (state == 0) {
            switch (step) {
            case MR_SKOPS_SLEEPS:
                object_set_step(o, MR_SKOPS_WAKES);
                script_go_to_label(o, LABEL_WAKES, 1);
                o->anim_change = 0;
                o->frame = FRAME_AWAKE;
                mr_skops_phase_count = 0;
                break;
            case MR_SKOPS_WAKES:
                if (o->frame < FRAME_AWAKE)
                    o->frame = FRAME_AWAKE;
                break;
            case MR_SKOPS_RESTS:
            case MR_SKOPS_RESTS_AGAIN:
                object_set_step(o, MR_SKOPS_STAMPS);
                script_go_to_label(o, LABEL_STAMPS, 1);
                break;
            }
        }
        break;
    case PHASE_DRIVES_PLAYER:
        if (state == 0) {
            o->x += 2;
            mr_skops_pushed_frames++;
            switch (step) {
            case MR_SKOPS_RESTS:
            case MR_SKOPS_RESTS_AGAIN:
                o->script_arg = 0;
                break;
            }
        }
        break;
    case PHASE_SHOOTS:
        break;
    }
}
