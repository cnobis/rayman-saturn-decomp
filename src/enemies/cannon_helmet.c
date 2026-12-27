/* The crewman with a cannon for a helmet. He starts out in a pot on the pirate ship as TYPE_CANNON_HELMET_RIDING. The
   third hit drives him out, and as TYPE_CANNON_HELMET he fights on foot: bombs from a distance, a leap when the player
   is close. He lies down while the fist is in the air. */
#include "common.h"
#include "arithmetic.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

/* Steps in STATE_AT_REST */
enum {
    HELMET_STAND = 0,            /* without a bomb */
    HELMET_HIT = 1,
    HELMET_THROW = 2,
    HELMET_DIE = 3,
    HELMET_IN_POT = 4,           /* with a bomb */
    HELMET_THROW_FROM_POT = 5,
    HELMET_LEAVE_POT = 6,
    HELMET_TAKE_BOMB = 8,
    HELMET_CROUCH = 9,           /* before the leap */
    HELMET_LAND = 10,
    HELMET_STAND_WITH_BOMB = 11,
    HELMET_HIDE = 12,            /* in the pot after a hit */
    HELMET_THROW_FOUR = 13,      /* from inside the pot */
    HELMET_LIE_DOWN = 15,
    HELMET_LIE = 16,
    HELMET_GET_UP = 17,
    HELMET_LIE_DOWN_WITH_BOMB = 18,
    HELMET_LIE_WITH_BOMB = 19,
    HELMET_GET_UP_WITH_BOMB = 20
};

#define HELMET_LEAP 0            /* in STATE_IN_AIR */

/* Step flags */
#define HOLDS_BOMB 32
#define CAN_BE_HIT 128

void cannon_helmet_throw_on_frame(Object *o);

void cannon_helmet_set_riding(Object *o, u8 riding) {
    o->type = riding ? TYPE_CANNON_HELMET_RIDING : TYPE_CANNON_HELMET;
    o->hit_zones = type_hit_zones[o->type];
}

void cannon_helmet_follow_ship(Object *o) {
    if (pirate_ship_id != -1)
        object_follow_part(o, &level_objects.list[pirate_ship_id], 1, -51, -63);
    else
        o->speed_x = o->speed_y = 0;
}

/* On foot he always turns to the player. Steps in which he must not turn put the old flip back. own_6B is the time
   until he may attack again, timer the time until he can be hit again. */
void cannon_helmet_update(Object *o) {
    u8 flip;

    if (o->own_6B)
        o->own_6B--;
    flip = OBJECT_FLAGS(o)->flip;
    if (o->type == TYPE_CANNON_HELMET)
        object_face_player(o);
    else
        cannon_helmet_follow_ship(o);
    switch (IN_STEP(o->state, o->step)) {
    case IN_STEP(STATE_AT_REST, HELMET_DIE):
        o->speed_y = -8;
        o->speed_x = 0;
        break;
    case IN_STEP(STATE_AT_REST, HELMET_THROW):
        OBJECT_FLAGS(o)->flip = flip;
        /* fall through */
    case IN_STEP(STATE_AT_REST, HELMET_THROW_FROM_POT):
    case IN_STEP(STATE_AT_REST, HELMET_THROW_FOUR):
        o->own_6B = 50;
        cannon_helmet_throw_on_frame(o);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_STAND):
    case IN_STEP(STATE_AT_REST, HELMET_GET_UP):
        if (player_fist.flying)
            object_set_step(o, HELMET_LIE_DOWN);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_TAKE_BOMB):
    case IN_STEP(STATE_AT_REST, HELMET_STAND_WITH_BOMB):
    case IN_STEP(STATE_AT_REST, HELMET_GET_UP_WITH_BOMB):
        if (player_fist.flying)
            object_set_step(o, HELMET_LIE_DOWN_WITH_BOMB);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_LIE):
        if (!player_fist.flying)
            object_set_step(o, HELMET_GET_UP);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_LIE_WITH_BOMB):
        if (!player_fist.flying)
            object_set_step(o, HELMET_GET_UP_WITH_BOMB);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_LEAVE_POT):
        OBJECT_FLAGS(o)->flip = flip;
        if (OBJECT_ANIM_ENDS(o)) {
            cannon_helmet_set_riding(o, 0);
            o->speed_x = 0;
        }
        break;
    case IN_STEP(STATE_AT_REST, HELMET_CROUCH):
        OBJECT_FLAGS(o)->flip = flip;
        if (OBJECT_ANIM_ENDS(o)) {
            object_speed_from_step(o);
            o->speed_y = -3;
        }
        break;
    case IN_STEP(STATE_IN_AIR, HELMET_LEAP):
        OBJECT_FLAGS(o)->flip = flip;
        object_speed_from_step(o);
        break;
    case IN_STEP(STATE_AT_REST, HELMET_LAND):
        OBJECT_FLAGS(o)->flip = flip;
        break;
    case IN_STEP(STATE_AT_REST, HELMET_HIT):
        o->timer = 100;
        break;
    }
    if (o->timer)
        o->timer--;
}

/* Returns the part that shows the bomb, or -1 if it is hidden in this frame. The result is uninitialized for steps
   without HOLDS_BOMB. */
s16 cannon_helmet_throwing_part(Object *o) {
    s16 part;
    Anim *anim;
    FramePart *parts;

    if (OBJECT_STEP(o).flags & HOLDS_BOMB) {
        part = o->type != TYPE_CANNON_HELMET_RIDING ? 5 : 0;
        anim = &o->anims[o->anim];
        parts = &anim->parts[PART_COUNT(anim) * o->frame];
        if (parts[part].sprite == 0)
            part = -1;
    }
    return part;
}

/* With aimed at 0 the bomb slips from his hands and flies slowly to the side behind him. life counts in units of two
   frames (bomb_update). */
void cannon_helmet_throw(Object *o, s16 speed_y, u8 aimed, u8 life) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 speed_x; /* 1/16 pixel per frame */
    u8 frames_ahead;
    s16 part;
    Object *bomb;
    s16 i;
    s16 count;

    part = cannon_helmet_throwing_part(o);
    if (part != -1) {
        bomb = level_objects.list;
        count = level_objects.count;
        for (i = 0; i < count; bomb++, i++) {
            if (bomb->type == TYPE_BOMB && !(bomb->flags & OBJ_ACTIVE)) {
                if (aimed)
                    OBJECT_FLAGS(bomb)->flip = OBJECT_FLAGS(o)->flip;
                else
                    OBJECT_FLAGS(bomb)->flip = !OBJECT_FLAGS(o)->flip;
                bomb->speed_y = speed_y;
                object_part_box(o, part, &x, &y, &w, &h);
                bomb->x = x - bomb->offset_x + (w >> 1);
                bomb->y = y + h - bomb->offset_y;
                switch (o->step) {
                case HELMET_THROW:
                case HELMET_LIE_DOWN_WITH_BOMB:
                    frames_ahead = 3;
                    bomb->y--;
                    OBJECT_STEP_BITS(bomb)->gravity = GRAVITY_BY_PERIOD;
                    bomb->counts[0] = 0;
                    bomb->counts[1] = 10;
                    speed_x = 48;
                    break;
                case HELMET_THROW_FROM_POT:
                    frames_ahead = 3;
                    bomb->y += 24;
                    OBJECT_STEP_BITS(bomb)->gravity = GRAVITY_BY_SECOND_COUNT;
                    bomb->counts[0] = 0;
                    bomb->counts[1] = 0;
                    speed_x = 32;
                    break;
                case HELMET_THROW_FOUR:
                    /* Random (from 16 ahead of him to 32 behind him) */
                    speed_x = 8 - random_up_to(32);
                    speed_x += speed_x >= 0 ? (speed_x > 0 ? 8 : 0) : -8;
                    frames_ahead = 0;
                    OBJECT_STEP_BITS(bomb)->gravity = GRAVITY_BY_SECOND_COUNT;
                    bomb->y -= 20;
                    bomb->counts[0] = 0;
                    bomb->counts[1] = 0;
                    break;
                }
                if (!aimed)
                    speed_x = 16;
                if (o->flags & OBJ_FLIP)
                    bomb->speed_x = speed_x;
                else
                    bomb->speed_x = -speed_x;
                bomb->x += frames_ahead * signed_shift_right(bomb->speed_x, 4);
                script_go_to_label(bomb, OBJECT_FLAGS(bomb)->flip, 1);
                object_update_screen_pos(bomb);
                bomb->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                bomb->own_6B = life;
                bomb->flags2 &= ~OBJ2_SPLASHED;
                break;
            }
        }
    }
}

/* own_3E is set when the bomb leaves and stays set until the animation is back before that frame. While he hides in the
   pot he throws four bombs at once (two to each side). */
void cannon_helmet_throw_on_frame(Object *o) {
    if (o->state == STATE_AT_REST) {
        if (!((o->step == HELMET_THROW && o->frame > 20) || (o->step == HELMET_THROW_FROM_POT && o->frame > 17)
              || (o->step == HELMET_THROW_FOUR && o->frame > 1)))
            o->own_3E = 0;
        if (o->own_3E == 0
            && ((o->step == HELMET_THROW && o->frame == 21) || (o->step == HELMET_THROW_FROM_POT && o->frame == 18)
                || (o->step == HELMET_THROW_FOUR && o->frame == 2))
            && frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
            if (o->step == HELMET_THROW_FROM_POT)
                cannon_helmet_throw(o, 2, 1, 40);
            else if (o->step == HELMET_THROW)
                cannon_helmet_throw(o, -1, 1, 40);
            else {
                cannon_helmet_throw(o, -3, 1, 100);
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                cannon_helmet_throw(o, -3, 1, 100);
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                cannon_helmet_throw(o, -3, 1, 100);
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                cannon_helmet_throw(o, -3, 1, 100);
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
            }
            o->own_3E = 1;
        }
    } else
        o->own_3E = 0;
}

/* type is the zone that was hit. On foot only zone type 3 counts, and he drops the bomb he is holding. Each hit costs
   one point. The charge of the fist doesn't matter. The hit that throws him out of the pot also moves the ship's script
   on to its next command. */
void cannon_helmet_take_hit(Object *o, s16 type) {
    u8 flags = OBJECT_STEP(o).flags;

    if (!(flags & CAN_BE_HIT))
        return;
    if (o->timer != 0)
        return;
    if (o->type != TYPE_CANNON_HELMET_RIDING && type != 3)
        return;
    if (o->type == TYPE_CANNON_HELMET && flags & HOLDS_BOMB)
        cannon_helmet_throw(o, 1, 0, 20);
    player_fist.damage = 1;
    object_take_fist_damage(o);
    if (o->hit_points == 0)
        object_set_state_and_step(o, STATE_AT_REST, HELMET_DIE);
    else if (o->type == TYPE_CANNON_HELMET_RIDING) {
        if (o->start_hit_points - o->hit_points > 2) {
            object_set_step(o, HELMET_LEAVE_POT);
            if (pirate_ship_id != -1) {
                script_skip_command(&level_objects.list[pirate_ship_id]);
                level_objects.list[pirate_ship_id].script_arg = 0;
            }
        } else
            object_set_step(o, HELMET_HIDE);
    } else
        object_set_state_and_step(o, STATE_AT_REST, HELMET_HIT);
}

void cannon_helmet_notice_player(Object *o) {
    s16 dx;

    if (o->own_6B)
        return;
    if (o->state != STATE_AT_REST)
        return;
    if (o->step == HELMET_STAND_WITH_BOMB)
        object_set_step(o, HELMET_THROW);
    else if (o->step == HELMET_STAND) {
        dx = o->own_26 = o->x + o->offset_x - (player.x + player.offset_x);
        if (ABS(dx) > o->notice_range + 16)
            object_set_step(o, HELMET_TAKE_BOMB);
        else
            object_set_step(o, HELMET_CROUCH);
    } else if (o->step == HELMET_IN_POT)
        object_set_step(o, HELMET_THROW_FROM_POT);
}

void bomb_update(Object *o) {
    if (o->own_6B) {
        if (frame_divider[2])
            o->own_6B--;
    } else {
        sound_play(SOUND_THROWN_ENDS);
        object_replace_with_burst(o);
    }
}
