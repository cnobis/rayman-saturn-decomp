/* The viking leaps off the pirate ship, walks to the right side of the screen and throws a round of knives. Then she
   takes off and hovers, and only there can the fist hurt her. Her landing shakes the knives out of the ground. Once
   they are all gone the next round begins. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "player.h"
#include "sound.h"
#include "sounds.h"
#include "viking.h"

/* Steps in VIKING_ON_GROUND */
enum {
    VIKING_GET_READY = 1,
    VIKING_STAND = 2, /* waits for the knives to be gone */
    VIKING_THROW = 5,
    VIKING_WALK_IN = 6,
    VIKING_LEAVE = 7 /* defeated, rises out of the level */
};

/* Steps in VIKING_IN_AIR. A step that viking_update doesn't end is ended by the step table. */
enum {
    VIKING_TAKE_OFF = 1, /* still on the ground */
    VIKING_RISE = 2,
    VIKING_HOVER = 3, /* the only step in which she can be hit */
    VIKING_COME_DOWN = 4,
    VIKING_LAND = 5,
    VIKING_LEAVE_SHIP = 6,
    VIKING_FALL = 7, /* off the ship */
    VIKING_FALLEN = 8,
    VIKING_HIT = 9
};

#define HIT_POINTS 6

/* since the last knife landed */
#define HOVER_FRAMES(o) (o)->own_3C

/* reuses own_3C while she lands */
#define DUST_SHOWN(o) (o)->own_3C

void object_turn_to_player(Object *o) {
    s16 dx = (player.x + player.offset_x) - (o->x + o->offset_x);

    if (dx != 0)
        ((ObjectFlags *)&o->flags_base)->flip = dx > 0;
}

void viking_update(Object *o) {
    s16 state;
    s16 step;
    s16 i;
    s16 x;
    s16 y;

    hit_point_bar_on = 1;
    state = o->state;
    step = o->step;
    switch (state) {
    case VIKING_ON_GROUND:
        switch (step) {
        case VIKING_WALK_IN:
            o->speed_x = 1;
            o->speed_y = 0;
            object_follow_ground(o);
            if (o->x + o->offset_x > camera_x + 272) {
                o->speed_x = 0;
                object_set_state_and_step(o, VIKING_ON_GROUND, VIKING_STAND);
            }
            break;
        case VIKING_STAND:
            object_turn_to_player(o);
            object_follow_ground(o);
            if (knives_phase == KNIVES_GONE) {
                knives_clear_arrived();
                knives_begin_round();
            }
            if (knives_phase == KNIVES_FLY_OUT)
                object_set_state_and_step(o, VIKING_ON_GROUND, VIKING_GET_READY);
            break;
        case VIKING_GET_READY:
            object_follow_ground(o);
            if (OBJECT_ANIM_ENDS(o) && knives_phase == KNIVES_FLY_OUT)
                object_set_state_and_step(o, VIKING_ON_GROUND, VIKING_THROW);
            break;
        case VIKING_THROW:
            object_follow_ground(o);
            if (o->frame == 35 && frame_divider[o->states[state][step].timing >> 4] == 0) {
                object_play_sound(SOUND_VIKING_SENDS, o->id);
                for (i = 0; i < knives_in_round && i <= 4; i++)
                    knife_send(i);
            } else if (OBJECT_ANIM_ENDS(o))
                object_set_state_and_step(o, VIKING_IN_AIR, VIKING_TAKE_OFF);
            break;
        case VIKING_LEAVE:
            /* The remaining knives rise once more. The level ends when the last one is gone (knife_attack). */
            o->speed_x = 0;
            o->speed_y = -2;
            if (OBJECT_ANIM_ENDS(o)) {
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                for (i = 0; i <= 4; i++) {
                    object_slots[i].attack_type = ATTACK_FALL;
                    object_slots[i].attack_delay = 1;
                    object_slots[i].arrived = 0;
                    object_slots[i].shake_count = SHAKE_BEGINS;
                }
                knives_phase = KNIVES_GATHER;
            }
            break;
        }
        break;
    case VIKING_IN_AIR:
        switch (step) {
        case VIKING_HIT:
            o->speed_x = 0;
            if (OBJECT_ANIM_ENDS(o) || (o->hit_points == 1 && o->speed_y >= 0)) {
                viking_hit_this_round = 1;
                if (--o->hit_points == 0)
                    object_set_state_and_step(o, VIKING_ON_GROUND, VIKING_LEAVE);
                else
                    object_set_state_and_step(o, VIKING_IN_AIR, VIKING_COME_DOWN);
            }
            break;
        case VIKING_LEAVE_SHIP:
            o->flags &= ~OBJ_FLIP;
            o->speed_x = 0;
            if (o->frame <= 5)
                viking_follow_ship(o);
            else
                o->speed_y = -2;
            break;
        case VIKING_TAKE_OFF:
            object_turn_to_player(o);
            /* falls through */
        case VIKING_FALLEN:
            o->speed_x = 0;
            o->speed_y = 0;
            break;
        case VIKING_RISE:
            o->speed_y = -2;
            if (o->frame > 14)
                o->speed_y = 0;
            HOVER_FRAMES(o) = 0;
            break;
        case VIKING_HOVER:
            o->speed_y = 0;
            if (knives_all_arrived()) {
                if (knives_phase == KNIVES_FLY_OUT)
                    knives_phase = KNIVES_LANDED;
                HOVER_FRAMES(o)++;
                if (HOVER_FRAMES(o) == viking_wait_frames || knives_mode == ROUND_AT_PLAYER) {
                    o->counts[0] = 0;
                    o->counts[1] = 3;
                    object_set_state_and_step(o, VIKING_IN_AIR, VIKING_COME_DOWN);
                }
            }
            break;
        case VIKING_COME_DOWN:
            /* the ground at the middle of the screen (her own position doesn't matter) */
            x = camera_x + 160;
            y = o->y + o->offset_y;
            if (ground_y_below(x, y) - y <= 4) {
                o->speed_y = 1;
                DUST_SHOWN(o) = 0;
                object_set_state_and_step(o, VIKING_IN_AIR, VIKING_LAND);
            }
            break;
        case VIKING_LAND:
            if (OBJECT_ANIM_ENDS(o))
                object_set_state_and_step(o, VIKING_ON_GROUND, VIKING_STAND);
            break;
        }
        break;
    }
}

void viking_set_up(Object *o) {
    knives_assign_slots(o);
    o->hit_points = HIT_POINTS;
    o->start_hit_points = HIT_POINTS;
    knives_mode_row = 0;
    knives_mode_column = 0;
    knives_phase = KNIVES_FLY_OUT;
    viking_wait_frames = 150;
    knife_attack_delay = 70;
    knife_gap_index = 0;
    knives_mode = knife_modes_by_round[0][0];
    knives_in_round = knife_counts_by_mode[knife_modes_by_round[0][0]];
    viking_hit_this_round = 0;
    o->flags &= ~OBJ_FLIP;
    o->speed_x = 0;
    o->speed_y = 0;
    object_set_state_and_step(o, VIKING_IN_AIR, VIKING_LEAVE_SHIP);
    o->frame = 0;
    o->anim = o->states[VIKING_IN_AIR][VIKING_LEAVE_SHIP].anim;
}

/* Called by the pirate ship. */
void viking_start_fight(Object *o) {
    viking_set_up(o);
    arena_x_min = arena_x_max = camera_x;
    arena_y_min = arena_y_max = camera_y;
}

/* viking_update takes the hit point at the end of VIKING_HIT. */
void viking_take_hit(Object *o) {
    if (viking_hit_this_round == 0 && o->state == VIKING_IN_AIR && o->step == VIKING_HOVER) {
        object_set_state_and_step(o, VIKING_IN_AIR, VIKING_HIT);
        o->speed_x = 0;
        o->speed_y = -2;
        o->counts[0] = 0;
        o->counts[1] = 8;
    }
}

/* Throws the player to the left and gives him 40 safe frames. */
s32 viking_hit_player(void) {
    player.timer = 40;
    return -1;
}

/* Knives stick after an arc or in the rain, and bounce while they tumble. The rest fly on through the ground. */
void knife_land(Object *o) {
    if (o->state == KNIFE_IN_AIR && o->step == KNIFE_FLIES_ARC) {
        object_put_on_ground(o);
        object_slots[o->own_3C].arrived = 1;
        object_set_state_and_step(o, KNIFE_IN_GROUND, KNIFE_STICKS);
        o->speed_x = 0;
        o->speed_y = 0;
    } else if (o->state == KNIFE_IN_AIR && o->step == KNIFE_FLIES_STRAIGHT) {
        if (knives_mode == ROUND_RAIN || knives_mode == ROUND_RAIN_2) {
            object_slots[o->own_3C].arrived = 1;
            if (knives_all_arrived())
                knives_phase = KNIVES_LANDED;
            object_put_on_ground(o);
            object_set_state_and_step(o, KNIFE_IN_GROUND, KNIFE_STICKS);
            o->speed_x = 0;
            o->speed_y = 0;
        }
    } else if (o->state == KNIFE_IN_AIR && o->step == KNIFE_FALLS) {
        o->speed_y = -o->speed_y;
        o->counts[0] = o->counts[1] - o->counts[0];
        START_TUMBLING(o);
        object_put_on_ground(o);
    }
}

void viking_land(Object *o) {
    if (o->state == VIKING_IN_AIR && o->step == VIKING_FALL) {
        o->speed_x = 0;
        o->speed_y = 0;
        object_put_on_ground(o);
        if (camera_shake_step == 0)
            camera_shake_step = 1;
        object_set_state_and_step(o, VIKING_IN_AIR, VIKING_FALLEN);
    } else if (o->state == VIKING_IN_AIR && o->step == VIKING_LAND) {
        o->speed_x = 0;
        o->speed_y = 0;
        if (camera_shake_step == 0) {
            if (DUST_SHOWN(o) == 0) {
                object_put_on_ground(o);
                dust_show_pair(o);
                DUST_SHOWN(o) = 1;
            }
            camera_shake_step = 1;
        }
        if (knives_phase == KNIVES_LANDED) {
            knives_phase = KNIVES_GATHER;
            knives_clear_arrived();
        }
    }
}
