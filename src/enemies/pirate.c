/* The pirate drops onto the ship, slides around the mast and lets go. After that he patrols the ground, throws his
   earring at the player and waits for it to come back. He lies down while the fist is in the air. */
#include "common.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

/* Steps in STATE_AT_REST */
enum {
    PIRATE_STAND = 0,
    PIRATE_HIT = 1,
    PIRATE_THROW = 2,
    PIRATE_DIE = 3,
    PIRATE_GET_UP = 4,
    PIRATE_LAND = 5,
    PIRATE_TURN = 6,
    PIRATE_LIE_DOWN = 7,
    PIRATE_LIE = 8
};

/* Steps in STATE_IN_AIR */
enum {
    PIRATE_GRAB_MAST = 2,
    PIRATE_SWING = 3,
    PIRATE_SWING_2 = 4,
    PIRATE_LET_GO = 5,
    PIRATE_FALL_TO_SHIP = 7
};

#define MAST_PART 2       /* in the ship's drawing */
#define EARRING_PART 6    /* in his own */

void pirate_follow_ship(Object *o) {
    if (pirate_ship_id != -1)
        object_follow_part(o, &level_objects.list[pirate_ship_id], MAST_PART, 21, -51);
}

/* Holds him above the mast as he falls, until he can grab it. The ship calls this as well when it releases him. */
void pirate_join_ship(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *ship;

    if (pirate_ship_id == -1)
        return;
    ship = &level_objects.list[pirate_ship_id];
    object_part_box(ship, MAST_PART, &x, &y, &w, &h);
    o->x = x + 21;
    h = y - 67; /* where he grabs the mast */
    if (o->y >= h - o->speed_y && o->y <= h + o->speed_y)
        object_set_state_and_step(o, STATE_IN_AIR, PIRATE_GRAB_MAST);
}

/* own_69 of the pirate is the number of rings he has. On the ring, own_3C is the id of its owner and own_3E the
   distance it flies out: 15 pixels past the player, or just 15 if he is behind it. */
void pirate_throw_ring(Object *o, s16 speed_y, u8 forward) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *ring;
    s16 n;
    s16 i;
    s16 distance;
    s32 distance_ahead;

    ring = level_objects.list;
    n = level_objects.count;
    for (i = 0; i < n; ring++, i++) {
        if (ring->type == TYPE_THROWN_RING && !(ring->flags & OBJ_ACTIVE)) {
            if (forward)
                OBJECT_FLAGS(ring)->flip = OBJECT_FLAGS(o)->flip;
            else
                OBJECT_FLAGS(ring)->flip = !OBJECT_FLAGS(o)->flip;
            ring->speed_y = speed_y;
            object_part_box(o, EARRING_PART, &x, &y, &w, &h);
            ring->x = x - ring->offset_x;
            if (o->flags & OBJ_FLIP)
                ring->x += w;
            ring->y = y - ((ring->own_5E[0] + ring->offset_y) >> 1);
            script_go_to_label(ring, OBJECT_FLAGS(ring)->flip, 1);
            object_update_screen_pos(ring);
            ring->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            ring->flags2 &= ~OBJ2_SPLASHED;
            distance = player.x + player.offset_x - ring->x - ring->offset_x;
            distance_ahead = ring->flags & OBJ_FLIP ? distance : -distance;
            distance = distance_ahead;
            ring->own_3E = (distance < 0 ? 0 : distance) + 15;
            ring->flags &= ~OBJ_MARKED;
            ring->flags &= ~OBJ_SCRIPT_TEST;
            ring->own_3C = o->id;
            o->own_69--;
            return;
        }
    }
}

void pirate_update_throw(Object *o) {
    if (o->frame <= 25)
        o->own_3E = 0;
    if (o->own_3E == 0 && o->frame == 26) {
        if (frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
            pirate_throw_ring(o, 0, 1);
            o->own_3E = 1;
        }
    }
}

void pirate_notice_player(Object *o) {
    if (o->state <= STATE_WALKING && o->step == 0 && o->own_69 != 0)
        object_set_state_and_step(o, STATE_AT_REST, PIRATE_THROW);
}

/* object_face_player runs first and most steps undo it with the saved flip. Where he may turn, a difference between
   the two starts PIRATE_TURN. After a hit own_6B protects him for 100 frames. */
void pirate_update(Object *o) {
    u8 flip;

    flip = OBJECT_FLAGS(o)->flip;
    object_face_player(o);
    switch (IN_STEP(o->state, o->step)) {
    case IN_STEP(STATE_AT_REST, PIRATE_DIE):
        o->speed_y = -8;
        o->speed_x = 0;
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_STAND):
        o->speed_x = 0;
        if (player_fist.flying)
            object_set_state_and_step(o, STATE_AT_REST, PIRATE_LIE_DOWN);
        else if (o->own_69 != 1)
            OBJECT_FLAGS(o)->flip = flip; /* still waiting for the ring */
        else if (OBJECT_FLAGS(o)->flip != flip)
            object_set_step(o, PIRATE_TURN);
        else
            object_set_state_and_step(o, STATE_WALKING, 0);
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_THROW):
        o->speed_x = 0;
        OBJECT_FLAGS(o)->flip = flip;
        if (player_fist.flying)
            object_set_state_and_step(o, STATE_AT_REST, PIRATE_LIE_DOWN);
        else
            pirate_update_throw(o);
        break;
    case IN_STEP(STATE_WALKING, 0):
        if (player_fist.flying)
            object_set_state_and_step(o, STATE_AT_REST, PIRATE_LIE_DOWN);
        else if (o->own_69 == 1) {
            /* The 1 tests for a wall behind him, although he walks forward. */
            if (tile_flags[object_find_wall(o, 1)].is_wall
                || !tile_flags[CALLED_AS(s16 (*)(s16, s16), tile_at)(o->x + o->offset_x + o->speed_x,
                                                                     o->y + o->offset_y)].is_ground) {
                if (flip == OBJECT_FLAGS(o)->flip)
                    flip = !OBJECT_FLAGS(o)->flip;
            }
            if (OBJECT_FLAGS(o)->flip != flip)
                object_set_state_and_step(o, STATE_AT_REST, PIRATE_TURN);
            object_speed_from_step(o);
            object_follow_ground(o);
        } else
            object_set_state_and_step(o, STATE_AT_REST, PIRATE_STAND);
        break;
    case IN_STEP(STATE_IN_AIR, PIRATE_FALL_TO_SHIP):
        pirate_join_ship(o);
        break;
    case IN_STEP(STATE_IN_AIR, PIRATE_GRAB_MAST):
    case IN_STEP(STATE_IN_AIR, PIRATE_SWING):
    case IN_STEP(STATE_IN_AIR, PIRATE_SWING_2):
        pirate_follow_ship(o);
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_GET_UP):
    case IN_STEP(STATE_AT_REST, PIRATE_TURN):
        o->speed_x = 0;
        OBJECT_FLAGS(o)->flip = flip;
        if (player_fist.flying)
            object_set_state_and_step(o, STATE_AT_REST, PIRATE_LIE_DOWN);
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_LIE):
        o->speed_x = 0;
        OBJECT_FLAGS(o)->flip = flip;
        if (!player_fist.flying)
            object_set_step(o, PIRATE_GET_UP);
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_LIE_DOWN):
        o->speed_x = 0;
        OBJECT_FLAGS(o)->flip = flip;
        break;
    case IN_STEP(STATE_AT_REST, PIRATE_HIT):
        o->own_6B = 100;
        /* fall through */
    case IN_STEP(STATE_AT_REST, PIRATE_LAND):
    case IN_STEP(STATE_IN_AIR, PIRATE_LET_GO):
        o->speed_x = 0;
        break;
    }
    if (o->own_6B != 0)
        o->own_6B--;
}

/* One point per hit. The strength of the fist doesn't matter. His death moves the ship's script on to its next
   command. */
void pirate_take_hit(Object *o) {
    Object *fist = &level_objects.list[fist_id];

    if (o->own_6B)
        return;
    player_fist.damage = 1;
    object_take_fist_damage(o);
    if (!o->hit_points) {
        object_set_state_and_step(o, STATE_AT_REST, PIRATE_DIE);
        if (pirate_ship_id != -1) {
            script_skip_command(&level_objects.list[pirate_ship_id]);
            level_objects.list[pirate_ship_id].script_arg = 0;
        }
    } else {
        if (fist->speed_x > 0)
            OBJECT_FLAGS(o)->flip = 0;
        else if (fist->speed_x >= 0 && OBJECT_FLAGS(fist)->flip)
            OBJECT_FLAGS(o)->flip = 0;
        else
            OBJECT_FLAGS(o)->flip = 1;
        object_set_state_and_step(o, STATE_AT_REST, PIRATE_HIT);
    }
}

/* own_3E is the distance left on the current leg, and OBJ_MARKED is set for the way back. OBJ_SCRIPT_TEST is on for one
   frame at the turning point so that the script can branch on it. If the script gives no y speed the returning ring
   aims at the pirate's middle. */
void thrown_ring_update(Object *o) {
    Object *pirate;

    pirate = &level_objects.list[o->own_3C];
    if (!(pirate->flags & OBJ_ACTIVE)) {
        o->flags &= ~OBJ_ALIVE;
        sparkle_show_at_object(o);
        return;
    }
    if (o->own_3E <= 0) {
        if (o->flags & OBJ_MARKED) {
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            pirate->own_69++;
            return;
        }
        o->flags |= OBJ_MARKED;
        o->flags |= OBJ_SCRIPT_TEST;
        o->own_3E = o->x + o->offset_x - pirate->x - pirate->offset_x;
        o->own_3E = ABS(o->own_3E);
        return;
    }
    o->flags &= ~OBJ_SCRIPT_TEST;
    if (o->command != COMMAND_SPEEDS)
        return;
    o->speed_x = o->timer;
    if (o->link) {
        o->speed_y = o->link;
        return;
    }
    if (o->flags & OBJ_MARKED) {
        pirate = &level_objects.list[o->own_3C];
        o->own_3E = pirate->x + pirate->offset_x - o->x - o->offset_x;
        o->speed_y = (pirate->y + ((pirate->offset_y + pirate->own_5E[0]) >> 1)
                      - (o->y + ((o->offset_y + o->own_5E[0]) >> 1))) * o->speed_x;
        if (o->own_3E)
            o->speed_y = o->speed_y / o->own_3E;
        o->own_3E = ABS(o->own_3E);
    }
    o->own_3E -= speed_to_frame_pixels(ABS(o->speed_x));
}
