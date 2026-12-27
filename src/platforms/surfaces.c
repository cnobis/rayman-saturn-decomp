/* Computes own_40 of every platform, the vertical distance between the player's feet and its surface.
   player_find_platform uses it to put him on one.

   The surface is own_5E[0] pixels below the top of one part of the drawing (own_5E[1]). Platforms with several such
   parts change own_5E[1] as the player moves. */
#include "common.h"
#include "game.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

#define NO_PART 255

/* The monk's balls are listed starting from the side the player faces. The list is uninitialized for types not handled
   here. */
s16 object_carrying_part(Object *o, s16 i) {
    s16 list[10];

    switch (o->type) {
    case 125: /* unidentified */
        list[0] = 0;
        list[1] = 1;
        list[2] = 2;
        list[3] = 3;
        list[4] = 4;
        list[5] = NO_PART;
        break;
    case TYPE_CYMBALS:
    case TYPE_CYMBAL_LEADER:
        list[0] = 0;
        list[1] = 1;
        list[2] = 2;
        list[3] = NO_PART;
        break;
    case TYPE_WHEEL_OF_FOUR:
        list[0] = 5;
        list[1] = 6;
        list[2] = 7;
        list[3] = 8;
        list[4] = NO_PART;
        break;
    case TYPE_WHEEL_OF_FOUR_CLOSE:
        list[0] = 1;
        list[1] = 2;
        list[2] = 3;
        list[3] = 4;
        list[4] = NO_PART;
        break;
    case TYPE_WHEEL_OF_THREE:
        list[0] = 1;
        list[1] = 2;
        list[2] = 3;
        list[3] = NO_PART;
        break;
    case TYPE_PLATFORM:
    case TYPE_THIN_PLATFORM:
    case TYPE_LIFT_CALLED:
        list[0] = 0;
        list[1] = 1;
        list[2] = NO_PART;
        break;
    case TYPE_MONK_WITH_SIX_BALLS:
        if (player.flags & OBJ_FLIP) {
            list[0] = 4;
            list[1] = 5;
            list[2] = 6;
            list[3] = 7;
            list[4] = 8;
            list[5] = 9;
        } else {
            list[0] = 9;
            list[1] = 8;
            list[2] = 7;
            list[3] = 6;
            list[4] = 5;
            list[5] = 4;
        }
        list[6] = NO_PART;
        break;
    case TYPE_MONK_WITH_DRUMS:
        list[0] = 4;
        list[1] = 5;
        list[2] = NO_PART;
        break;
    }
    return list[i];
}

/* A player slightly beside the surface (within margin) gets -distance - 1. */
s16 player_feet_distance(s16 left, s16 width, s16 top) {
    s16 x;
    s16 y;
    s16 right;
    s16 margin;
    s16 distance;

    x = player.x + player.offset_x;
    y = player.y + player.offset_y;
    right = left + width - 1;
    margin = 8;
    if (player_abilities[1] & IS_SMALL)
        margin = 4;
    if (x < left - margin || x > right + margin)
        distance = OUT_OF_REACH;
    else if (x >= left && x <= right)
        distance = ABS(y - top);
    else
        distance = -ABS(y - top) - 1;
    return distance;
}

/* The surfaces of a wheel are 5 pixels shorter at each end than its sprites. */
#define NARROW_FOR_WHEELS() \
    if (o->type == TYPE_WHEEL_OF_FOUR || o->type == TYPE_WHEEL_OF_FOUR_CLOSE || o->type == TYPE_WHEEL_OF_THREE) { \
        w -= 10; \
        x += 5; \
    }

/* Tries the current part first, then all others until one is within 7 pixels. The last part he was above becomes the
   current one even if none was close enough. */
void object_carry_on_parts(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    /* One-element arrays, because plain variables would end up in registers and change the generated code */
    s16 feet_x[1];
    s16 feet_y[1];
    s16 margin[1];
    s16 part[1];
    s16 distance;
    s16 i;

    margin[0] = 8;
    if (player_abilities[1] & IS_SMALL)
        margin[0] = 4;
    i = 0;
    distance = OUT_OF_REACH;
    feet_x[0] = player.x + player.offset_x;
    feet_y[0] = player.y + player.offset_y;
    if (player.link == o->id) {
        object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
        y += o->own_5E[0];
        NARROW_FOR_WHEELS()
        /* The monk's ball centers the player in these frames. */
        if (o->type == TYPE_MONK_WITH_SIX_BALLS && player.state == PLAYER_STANDING && o->frame >= 10
            && o->frame <= 39) {
            feet_x[0] = player.x + player.offset_x - (x + (w >> 1));
            if (feet_x[0] > 0)
                player.x--;
            else if (feet_x[0] < 0)
                player.x++;
            feet_x[0] = player.x + player.offset_x;
        }
        distance = player_feet_distance(x, w, y);
    }
    if (distance == OUT_OF_REACH) {
        part[0] = object_carrying_part(o, i++);
        for (;;) {
            if (ABS(distance) <= 7)
                break;
            if (part[0] == NO_PART)
                break;
            object_part_box(o, part[0], &x, &y, &w, &h);
            y += o->own_5E[0];
            NARROW_FOR_WHEELS()
            if (feet_x[0] <= x + w + margin[0] && feet_x[0] >= x - margin[0]) {
                distance = feet_y[0] - y;
                if (o->type == TYPE_MONK_WITH_SIX_BALLS && distance >= 8 && distance <= 10)
                    distance = 0;
            } else {
                distance = OUT_OF_REACH;
            }
            if (distance != OUT_OF_REACH)
                o->own_5E[1] = part[0];
            part[0] = object_carrying_part(o, i++);
        }
    }
    o->own_40 = distance;
}

/* The surface is 55 pixels of part 2, and its position ignores the flip. */
void boulder_carry(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    u8 flip;
    s16 distance;

    flip = OBJECT_FLAGS(o)->flip;
    OBJECT_FLAGS(o)->flip = 0;
    object_part_box(o, 2, &x, &y, &w, &h);
    OBJECT_FLAGS(o)->flip = flip;
    y += o->own_5E[0];
    w = 55;
    x += 4;
    distance = player_feet_distance(x, w, y);
    if (distance != OUT_OF_REACH)
        o->own_5E[1] = 2;
    o->own_40 = distance;
}

/* Open in step 3 and for the first 12 frames of step 6. When it closes it throws the player up. */
void opening_platform_carry(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 distance;

    if (o->step == 3 || (o->step == 6 && o->frame < 12)) {
        object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
        y += o->own_5E[0];
        /* temporarily the excess width */
        distance = w - 45;
        x += distance >> 1;
        w = 45;
        distance = player_feet_distance(x, w, y);
    } else {
        distance = OUT_OF_REACH;
    }
    if (player.link == o->id && o->step == 6 && o->frame == 11) {
        player.link = -1;
        object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_JUMP);
        player.speed_y -= 10;
        distance = OUT_OF_REACH;
    }
    o->own_40 = distance;
}

void object_carry(Object *o) {
    s16 x, y, w, h;
    s32 type;

    type = o->type;
    if (type_flags[type].carries_on_parts) {
        object_carry_on_parts(o);
    } else if (type == TYPE_BREAKING_BOULDER || type == TYPE_BOULDER) {
        boulder_carry(o);
    } else if (type == TYPE_OPENING_PLATFORM) {
        opening_platform_carry(o);
    } else {
        object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
        y += o->own_5E[0];
        /* The surface of a round object extends 2 pixels past its sprite on both sides. */
        if (o->type == TYPE_PLUM || o->type == TYPE_PLUM_FLOATING || o->type == TYPE_PLUM_HANGING
            || o->type == TYPE_ROLLING_BALL || o->type == TYPE_SPIKED_BALL) {
            x -= 2;
            w += 4;
        }
        o->own_40 = player_feet_distance(x, w, y);
    }
}
