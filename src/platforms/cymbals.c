/* TYPE_CYMBALS is a pair of plates in one object. It rolls toward the side the player stands on, then claps.
   TYPE_CYMBAL_LEADER and TYPE_CYMBAL_PARTNER are two objects that travel separately and meet for the clap. */
#include "common.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"
#include "script.h"

#define TOP_PART 1 /* where the player stands */

#define SPEED_PERIOD 5 /* frames per change of 1 in speed_x */

enum {
    CYMBALS_OPEN = 0,
    CYMBALS_CLAP = 1,
    CYMBALS_OPEN_AGAIN = 3
};

/* The farther the player stands from the middle, the faster the cymbals roll, and beyond the end he slides off. After
   100 frames with him on top (own_6B) the script goes to label 2. own_3E prevents a second jump to that label.

   A player who gets caught between the plates is deactivated by cymbals_touch_player. CYMBALS_OPEN_AGAIN puts him back
   on top. */
void cymbals_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 speed;
    s16 dx;
    s16 target;
    u8 count;

    speed = o->speed_x;
    dx = player.x + player.offset_x - o->x - o->offset_x;
    if (player.link == o->id) {
        o->counts[1] = SPEED_PERIOD;
        /* target stays uninitialized if the player is past either end. */
        if (dx > 0) {
            if (dx > 98)
                player.y += 8;
            else if (dx > 70)
                target = 4;
            else if (dx > 60)
                target = 3;
            else if (dx > 40)
                target = 2;
            else if (dx > 20)
                target = 1;
            else
                target = 0;
            if (speed < target && (count = o->counts[0]--) == 0) {
                speed++;
                o->counts[0] = SPEED_PERIOD;
            } else if (speed > target && (count = o->counts[0]--) == 0) {
                speed--;
                o->counts[0] = SPEED_PERIOD;
            }
        } else {
            dx = -dx;
            if (dx > 105)
                player.y += 8;
            else if (dx > 70)
                target = -4;
            else if (dx > 60)
                target = -3;
            else if (dx > 40)
                target = -2;
            else
                target = dx > 20 ? -1 : 0;
            /* Bug: the first test should be speed < target (as on the other side). The cymbals don't brake here when
               the player walks back toward the middle. */
            if (speed > target && (count = o->counts[0]--) == 0) {
                speed--;
                o->counts[0] = SPEED_PERIOD;
            } else if (speed > target && (count = o->counts[0]--) == 0) {
                speed--;
                o->counts[0] = SPEED_PERIOD;
            }
        }
    } else if ((count = o->counts[1]--) == 0) {
        o->counts[1] = SPEED_PERIOD;
        if (speed != 0) {
            if (speed > 0)
                speed--;
            else
                speed++;
        }
    }
    /* Stop two frames ahead of a turn mark. */
    if (object_probe_turn_mark(o, o->offset_x + speed * 2, o->offset_y))
        speed = 0;
    o->speed_x = speed;
    if (o->state == STATE_AT_REST && o->step == CYMBALS_OPEN) {
        if (o->own_3E == 0 && player.link == o->id) {
            if (o->own_6B > 100) {
                o->own_3E = 1;
                o->own_6B = 0;
                script_go_to_label(o, 2, 1);
            } else {
                o->own_6B++;
            }
        }
    } else if (o->state == STATE_AT_REST && o->step == CYMBALS_CLAP) {
        o->own_3E = 0;
        if (player.state == PLAYER_IN_AIR && player.timer == -1 && o->frame >= 20 && o->frame <= 22) {
            /* His feet have to be 9 to 47 pixels below the top. */
            object_part_box(o, TOP_PART, &x, &y, &w, &h);
            if (ABS(dx) <= 99
                && ABS(player.y + player.offset_y - y - o->own_5E[0] - 28) <= 19) {
                if (dx < 0)
                    player.flags |= OBJ_FLIP;
                else
                    player.flags &= ~OBJ_FLIP;
                player_take_hit(1, o);
            }
        }
    } else if (o->state == STATE_AT_REST && o->step == CYMBALS_OPEN_AGAIN) {
        if (!(player.flags & OBJ_ACTIVE) && o->frame == 0 && player.link == o->id) {
            player.flags |= OBJ_ACTIVE;
            player.timer = -1;
            player.x -= 4;
            object_part_box(o, TOP_PART, &x, &y, &w, &h);
            player.y = y + o->own_5E[0] - player.offset_y;
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND);
        }
    }
}

/* Script label at which each round begins */
#define LABEL_ROUND 99

enum {
    PARTNER_MEETS = 5,
    PARTNER_HAS_MET = 7,
    LEADER_MEETS = 9,
    LEADER_HAS_MET = 11
};

/* Runs for both objects of the pair. own_3E has the PAIR_ states. Whichever one comes to a stop first (PAIR_CALLING)
   steers the other to its own position. After the clap it sends the other away, a partner up and a leader down, until
   both are on turn marks and a new round starts. */
void cymbal_pair_update(Object *o) {
    s16 x, y, w, h;
    s16 foot_x, foot_y, other_x, other_y;
    s16 dx, dy, step, other_step;
    Object *other;
    s16 other_id;

    foot_x = o->offset_x;
    foot_y = o->offset_y;
    if (o->own_3E == PAIR_STILL) {
        o->speed_x = 0;
        o->speed_y = 0;
    } else if (o->own_3E == PAIR_MOVING) {
        if (player.link == o->id) {
            dx = player.x + player.offset_x - o->x - foot_x;
            if (dx > 96)
                player.y += 8;
            else if (dx < -107)
                player.y += 8;
        }
        if (object_probe_turn_mark(o, foot_x, foot_y)
            && object_point_enters_tile(o, foot_x, foot_y))
            script_go_to_label(o, LABEL_ROUND, 1);
        o->flags &= ~OBJ_FLIP;
        if (o->command == COMMAND_SPEEDS) {
            o->speed_x = o->timer;
            o->speed_y = o->link;
        }
    }
    if (o->own_3E <= PAIR_STILL)
        return;
    other_id = group_next[o->id];
    other = &level_objects.list[other_id];
    if (!(other->flags & OBJ_ACTIVE))
        other->flags |= OBJ_ACTIVE;
    if (o->speed_x != 0 || o->speed_y != 0)
        return;
    if (o->own_3E == PAIR_MOVING) {
        o->own_3E = PAIR_CALLING;
        script_go_to_label(other, LABEL_ROUND, 1);
    }
    if (o->own_3E == PAIR_CALLING) {
        /* Align x, then y, at 4 pixels per frame and the last few at 1. */
        other->own_3E = PAIR_COMING;
        dx = other->x - o->x;
        dy = other->y - o->y;
        if (dx > 6)
            other->speed_x = -4;
        else if (dx < -6)
            other->speed_x = 4;
        else if (dx > 0)
            other->speed_x = -1;
        else if (dx < 0)
            other->speed_x = 1;
        else {
            other->speed_x = 0;
            if (dy < -8)
                other->speed_y = 4;
            else if (dy > 8)
                other->speed_y = -4;
            else if (dy > 0)
                other->speed_y = -1;
            else if (dy < 0)
                other->speed_y = 1;
            else {
                other->speed_y = 0;
                o->own_3E = PAIR_MEETING;
                other->own_3E = PAIR_MEETING;
                if (other->type == TYPE_CYMBAL_PARTNER) {
                    step = LEADER_MEETS;
                    other_step = PARTNER_MEETS;
                } else {
                    step = PARTNER_MEETS;
                    other_step = LEADER_MEETS;
                }
                object_set_state_and_step(other, STATE_AT_REST, other_step);
                object_set_state_and_step(o, STATE_AT_REST, step);
            }
        }
    } else if (o->own_3E == PAIR_MEETING) {
        step = o->type == TYPE_CYMBAL_PARTNER ? PARTNER_HAS_MET : LEADER_HAS_MET;
        if (o->state == STATE_AT_REST && o->step == step && o->frame == 0) {
            o->own_3E = PAIR_PARTING;
            /* Bring back a player who was caught in the clap. */
            if (!(player.flags & OBJ_ACTIVE) && player.link == o->id && player.timer == -1
                && o->type == TYPE_CYMBAL_LEADER) {
                player.flags |= OBJ_ACTIVE;
                player.x -= 4;
                object_part_box(o, TOP_PART, &x, &y, &w, &h);
                player.y = y + o->own_5E[0] - player.offset_y;
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_LAND);
            }
        }
    } else if (o->own_3E == PAIR_PARTING) {
        other_x = other->offset_x;
        other_y = other->offset_y;
        /* The results are never read, but object_point_enters_tile also updates last_cell. */
        x = object_probe_turn_mark(o, foot_x, foot_y);
        y = object_probe_turn_mark(other, other_x, other_y);
        w = object_point_enters_tile(o, foot_x, foot_y);
        h = object_point_enters_tile(other, other_x, other_y);
        if (object_probe_turn_mark(o, foot_x, foot_y)
            && object_probe_turn_mark(other, other_x, other_y)) {
            o->own_3E = PAIR_MOVING;
            other->own_3E = PAIR_MOVING;
            object_point_enters_tile(o, foot_x, foot_y);
            object_point_enters_tile(other, other_x, other_y);
            script_go_to_label(o, LABEL_ROUND, 1);
            script_go_to_label(other, LABEL_ROUND, 1);
        } else if (!object_probe_turn_mark(other, other_x, other_y)) {
            if (other->type == TYPE_CYMBAL_PARTNER)
                other->speed_y = -1;
            else
                other->speed_y = 1;
        }
    }
}
