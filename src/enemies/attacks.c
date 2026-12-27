/* Attacks of the clowns, the trumpet and the stalk creature, and the debris of boulders. Projectiles are never
   created. Each throw activates an idle object that the level file already contains, and does nothing when all of that
   type are in use. */
#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "player_steps.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

/* Steps of the hammer clown and the water clown in STATE_AT_REST. They share the numbers. */
enum {
    CLOWN_SWING = 2,          /* the hammer lands on frame 16, the water clown fills up */
    CLOWN_THROW = 11,         /* or picks the hammer up again */
    CLOWN_DONE = 22
};

#define LABEL_CLOWN_DONE 6

/* Steps of the trumpet. The two START steps have no effect before frame 10. */
enum {
    TRUMPET_START_BLOWING = 2,
    TRUMPET_BLOW = 4,
    TRUMPET_START_BREATHING = 6,
    TRUMPET_BREATHE_IN = 7
};

enum {
    BREATH_OUT = 0,
    BREATH_IN = 1
};

/* Steps of the chips from a rooted boulder. Steps 0 to 4 of TYPE_BOULDER_PIECE are the parts of a bursting one. */
enum {
    CHIP_FIRST = 7,
    CHIP_SECOND = 8,
    CHIP_THIRD = 9
};

#define HUNTER_LAUNCHED 2

/* One shock per swing (tracked in own_3E). On the ground it leaves the player sitting dazed (own_69), and he loses his
   grip if he climbs or hangs. */
void hammer_clown_shake_player(Object *o) {
    if (o->state == STATE_AT_REST && o->step == CLOWN_SWING && o->own_3E == 0 && o->frame > 15) {
        o->own_3E = 1;
        camera_shake_step = 1;
        if (player.state <= PLAYER_WALKING)
            player.own_69 = 1;
        else if (player.state == PLAYER_CLIMBING || player.state == PLAYER_HANGING) {
            player.state = PLAYER_IN_AIR;
            player.step = AIR_TOP;
        }
    } else if (o->state == STATE_AT_REST && o->step == CLOWN_THROW)
        o->own_3E = 0;
    else if (o->state == STATE_AT_REST && o->step == CLOWN_DONE)
        script_go_to_label(o, LABEL_CLOWN_DONE, 1);
}

void water_clown_throw(Object *clown) {
    Object *o;
    s16 count;
    s16 i;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_WATER_BALL && !(o->flags & OBJ_ACTIVE)) {
            object_set_state_and_step(o, STATE_IN_AIR, 0);
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(clown)->flip;
            o->speed_y = -2;
            if (!(o->flags & OBJ_FLIP))
                o->speed_x = OBJECT_STEP(o).speed_left;
            else
                o->speed_x = OBJECT_STEP(o).speed_right;
            o->x = clown->x + clown->offset_x - o->offset_x;
            o->y = clown->y - 25;
            o->start_x = o->x;
            o->start_y = o->y;
            o->counts[1] = 12;
            script_go_to_label(o, OBJECT_FLAGS(o)->flip, 1);
            object_update_screen_pos(o);
            o->flags2 &= ~OBJ2_SPLASHED;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            return;
        }
    }
}

void water_clown_update_throw(Object *o) {
    if (o->state == STATE_AT_REST && o->step == CLOWN_SWING)
        o->own_3E = 0;
    else if (o->state == STATE_AT_REST && o->step == CLOWN_THROW && o->own_3E == 0) {
        o->own_3E = 1;
        water_clown_throw(o);
    } else if (o->state == STATE_AT_REST && o->step == CLOWN_DONE)
        script_go_to_label(o, LABEL_CLOWN_DONE, 1);
}

/* The breath reaches 76 pixels plus the width of the trumpet and covers roughly its upper half. own_6B is a cooldown
   of 100 frames in which the trumpet does not react to the player. */
void trumpet_push_player(Object *o, u8 way) {
    s16 x;
    s16 y;
    s16 h;
    s16 w;
    s16 push;

    o->own_6B = 100;
    object_frame_box(o, &x, &y, &w, &h);
    if (o->flags & OBJ_FLIP)
        x = (s16)(x - 16) + w;
    else
        x = (s16)(x - 76) - w;
    w += 92;
    h = signed_shift_right(h, 1) + 2;
    y += signed_shift_right(h, 2);
    if (boxes_meet(player_box_x, player_box_y, player_box_w, player_box_h, x, y, w, h)) {
        s16 half_w = signed_shift_right(player_box_w, 1);
        s16 half_h = signed_shift_right(player_box_h, 1); /* never read */

        /* Dead code because push is always 7. */
        if (o->flags & OBJ_FLIP)
            push = player_box_x + half_w - x;
        else
            push = x + w - player_box_x;
        push = 7;
        if ((!(o->flags & OBJ_FLIP) && way == BREATH_OUT) || (o->flags & OBJ_FLIP && way == BREATH_IN))
            push = -push;
    } else
        push = 0;
    if (push != 0) {
        push_x += push;
        if (player.state != PLAYER_HANGING)
            player_fine_speed_x = signed_shift_left(push_x, 8);
    }
}

void trumpet_update_push(Object *o) {
    if (o->own_6B != 0)
        o->own_6B--;
    if (o->state == STATE_AT_REST) {
        if ((o->step == TRUMPET_START_BLOWING && o->frame > 9) || o->step == TRUMPET_BLOW)
            trumpet_push_player(o, BREATH_OUT);
        else if ((o->step == TRUMPET_START_BREATHING && o->frame > 9) || o->step == TRUMPET_BREATHE_IN)
            trumpet_push_player(o, BREATH_IN);
    }
}

void object_throw_boulder_piece(Object *boulder, s16 step) {
    Object *o;
    s16 i;
    s16 speed_x;

    switch (step) {
    case CHIP_FIRST:
        speed_x = -3;
        break;
    case CHIP_SECOND:
        speed_x = 2;
        break;
    case CHIP_THIRD:
        speed_x = -1;
        break;
    }
    o = level_objects.list;
    for (i = 0; i < level_objects.count; o++, i++) {
        if (o->type == TYPE_BOULDER_PIECE && !(o->flags & OBJ_ACTIVE)) {
            object_set_state_and_step(o, STATE_IN_AIR, step);
            o->speed_x = speed_x;
            o->speed_y = -6;
            o->x = boulder->x;
            o->y = boulder->y;
            script_go_to_label(o, 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->flags2 &= ~OBJ2_SPLASHED;
            o->counts[0] = 0;
            o->counts[1] = 5;
            return;
        }
    }
}

/* One piece per part of the drawing. The pieces are taken from the first run of adjacent TYPE_BOULDER_PIECE objects in
   the level's list. last points one past that run, so if the run is used up the object behind it gets activated as a
   piece. */
void object_burst_into_boulder_pieces(Object *boulder) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *first;
    Object *last;
    Object *o;
    s16 i;
    s16 count;
    s16 part;

    sound_play(SOUND_ROCK_BREAKS);
    for (i = 0, first = level_objects.list, count = level_objects.count; i < count; i++, first++) {
        if (first->type == TYPE_BOULDER_PIECE) {
            last = first;
            do
                last++;
            while (last->type == TYPE_BOULDER_PIECE);
            break;
        }
    }
    if (first->type != TYPE_BOULDER_PIECE)
        return;
    for (part = 0; part <= 4; part++) {
        o = first;
        while (o <= last && o->flags & OBJ_ACTIVE)
            o++;
        if (o > last)
            continue;
        object_set_state_and_step(o, STATE_IN_AIR, part);
        o->flags &= ~OBJ_FLIP;
        switch (part) {
        case 0:
            o->speed_y = 0;
            o->speed_x = 4;
            break;
        case 1:
            o->speed_y = 0;
            o->speed_x = -2;
            break;
        case 2:
            o->speed_y = -4;
            o->speed_x = -4;
            break;
        case 3:
            o->speed_y = -4;
            o->speed_x = 2;
            break;
        case 4:
            o->speed_y = -6;
            o->speed_x = -1;
            break;
        }
        object_part_box(boulder, part, &x, &y, &w, &h);
        o->x = x;
        o->y = y;
        script_go_to_label(o, 1, 1);
        object_update_screen_pos(o);
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    }
}

/* The hovering clown drops the bomb, which drifts a little if the player is running to the right. The other clown
   throws it horizontally. The last object_update_screen_pos is given the clown by mistake. */
void bomb_flyer_send_bomb(Object *clown) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *o;
    s16 i;
    s16 count;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_DROPPED_BOMB && !(o->flags & OBJ_ACTIVE)) {
            object_set_state_and_step(o, STATE_IN_AIR, 0);
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(clown)->flip;
            if (clown->type == TYPE_BOMB_FLYER_HOVERING) {
                o->speed_y = 1;
                if (player.speed_x <= 1)
                    o->speed_x = 0;
                else if (!(o->flags & OBJ_FLIP))
                    o->speed_x = -1;
                else
                    o->speed_x = 1;
            } else {
                o->speed_y = 0;
                if (!(o->flags & OBJ_FLIP))
                    o->speed_x = OBJECT_STEP(o).speed_left;
                else
                    o->speed_x = OBJECT_STEP(o).speed_right;
            }
            if (clown->type == TYPE_BOMB_FLYER_HOVERING)
                object_part_box(clown, 6, &x, &y, &w, &h);
            else {
                object_part_box(clown, 9, &x, &y, &w, &h);
                y += 32;
                x += 16;
                w = 16;
            }
            o->x = x - o->offset_x + (w >> 1);
            o->y = y - o->own_5E[0];
            o->start_x = o->x;
            o->start_y = o->y;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->frame = 0;
            object_update_screen_pos(clown);
            return;
        }
    }
}

/* Hunters with a start_x above 0 are part of the level's own population and stay untouched. The script is switched
   off, so the hunter keeps the speeds it gets here. */
void stalk_creature_send_hunter(Object *creature, s16 type, s16 speed_x, s16 speed_y) {
    Object *o;
    s16 count;
    s16 i;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (((o->type == TYPE_HUNTER && type == SENDS_HUNTER)
             || (o->type == TYPE_SMALL_HUNTER && type == SENDS_SMALL_HUNTER))
            && o->start_x <= 0 && !(o->flags & OBJ_ACTIVE)) {
            o->flags2 &= ~OBJ2_SPLASHED;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->wake_delay = 0;
            object_set_state_and_step(o, STATE_IN_AIR, HUNTER_LAUNCHED);
            o->entry_state = ENTRY_MAY_ENTER;
            o->x = creature->x + creature->offset_x - o->offset_x;
            o->y = creature->y - (o->offset_y >> 2);
            object_face_player(o);
            o->speed_y = speed_y;
            if (o->flags & OBJ_FLIP)
                o->speed_x = speed_x;
            else
                o->speed_x = -speed_x;
            object_update_screen_pos(o);
            o->flags &= ~OBJ_SCRIPT_ON;
            return;
        }
    }
}
