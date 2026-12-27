#include "common.h"
#include "enemies.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

#define PART_BOX CALLED_AS(s16 (*)(), object_part_box)

/* Tests plums and nosed fish against hunters and the ball with Joe's name. inset is the margin for the fish. Plums have
   a fixed one.

   A hunter that is hit on the ground stops and becomes a platform, which the player can ride on part 4. The object that
   hit it is used up, and the player falls if he was standing on that object. */
void object_strike_other_objects(Object *o, s16 inset) {
    s16 x, y, w, h;
    s16 other_x, other_y, other_w, other_h;
    s16 i;
    u8 found = 0;
    Object *other;

    object_frame_box(o, &x, &y, &w, &h);
    if (o->type == TYPE_PLUM || o->type == TYPE_PLUM_FLOATING || o->type == TYPE_PLUM_HANGING) {
        x += 10;
        y += 20;
        w -= 20;
        h -= 25;
    } else {
        x += inset;
        y += inset;
        w -= inset + inset;
        h -= inset + inset;
    }
    for (i = 0, other = &level_objects.list[active_ids[0]]; i < active_count;
         i++, other = &level_objects.list[active_ids[i]]) {
        if (o == other)
            continue;
        switch (other->type) {
        case TYPE_HUNTER:
            if (other->state != STATE_IN_AIR && !(other->state == STATE_AT_REST && other->step == 3)
                && !(OBJECT_STEP(other).flags & STEP_LOW)
                && PART_BOX(other, other->own_5E[1], &other_x, &other_y, &other_w, &other_h)
                && boxes_meet(other_x, other_y, other_w, other_h, x, y, w, h)) {
                object_set_state_and_step(other, STATE_AT_REST, 4);
                other->flags2 |= OBJ2_CARRIES;
                other->own_5E[1] = 4;
                other->own_38 = 0;
                other->speed_x = 0;
                other->speed_y = 0;
                other->own_5E[0] = 11;
                if (player.link == o->id)
                    player_start_fall();
                if (other->command == COMMAND_WAIT) {
                    if (other->flags & OBJ_FLIP)
                        script_go_to_label(other, 3, 1);
                    else
                        script_go_to_label(other, 2, 1);
                }
                object_set_step(o, 9);
                o->flags &= ~OBJ_ACTIVE;
                found = 1;
            }
            break;
        case TYPE_JOE_BALL:
            if (PART_BOX(other, other->own_5E[1], &other_x, &other_y, &other_w, &other_h)
                && o->type == TYPE_NOSED_FISH && boxes_meet(other_x, other_y, other_w, other_h, x, y, w, h)
                && !(other->state == STATE_IN_AIR && other->step == 6)) {
                /* Only a ball in front of the fish is pushed. */
                if ((o->flags & OBJ_FLIP) && other->x + other->offset_x - o->x - o->offset_x >= 0) {
                    other->own_69 = 1;
                    script_go_to_label(o, 3, 1);
                    other->speed_x = 8;
                }
                if (!(o->flags & OBJ_FLIP) && other->x + other->offset_x - o->x - o->offset_x < 0) {
                    other->own_69 = 1;
                    script_go_to_label(o, 4, 1);
                    other->speed_x = -8;
                }
            }
            break;
        }
        if (found)
            break;
    }
}

/* Lets a turn mark act once. Without this test an object would turn again in every frame it spends on the tile. */
s16 object_point_enters_tile(Object *o, s16 dx, s16 dy) {
    s16 cell = ((dx + o->x) >> 4) + ((dy + o->y) >> 4) * level_map.w;
    s16 changed = 0;

    if (cell != o->last_cell) {
        o->last_cell = cell;
        changed = 1;
    }
    return changed;
}

/* Of the types that a throwing tile affects, only a walking dark creature and a stone guard in a STEP_CAN_JUMP step do
   anything here. */
void object_bounce_on_tile(Object *o) {
    s16 speed_x = o->speed_x;
    u8 period = 0;
    u8 label = NO_LABEL;
    s16 speed_y;

    switch (o->type) {
    case TYPE_STONE_GUARD_WALKING:
        if (OBJECT_STEP(o).flags & STEP_CAN_JUMP) {
            label = 15;
            object_set_state_and_step(o, STATE_IN_AIR, 3);
            speed_y = -3;
            period = 5;
        }
        break;
    case TYPE_DARK_CREATURE:
        if (o->own_69 & DARK_WALKS) {
            label = 1;
            object_set_state_and_step(o, STATE_IN_AIR, 5);
            speed_y = -3;
        }
        break;
    }
    if (label != NO_LABEL) {
        script_go_to_label(o, label, 1);
        o->speed_x = speed_x;
        o->speed_y = speed_y;
        o->y -= 12;
        o->counts[0] = 0;
        o->counts[1] = period;
        object_read_ground(o);
    }
}
