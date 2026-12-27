/* Clowns on propellers. The hovering one chases the player and drops bombs on him, another throws them while it follows
   its script, and the third dives and has no bombs. */
#include "common.h"
#include "enemies.h"
#include "player.h"
#include "script.h"

/* Steps in STATE_AT_REST */
enum {
    CLOWN_DIE = 2,
    CLOWN_RISE_BACK = 3,
    CLOWN_DROP_BOMB = 6,
    CLOWN_THROW_BOMB = 8
};

/* Script labels of the hovering clown */
enum {
    LABEL_IN_PLACE = 2,
    LABEL_TURN_LEFT = 3,
    LABEL_TURN_RIGHT = 4
};

/* own_3E of the hovering clown */
enum {
    BOMB_NONE = 0,
    BOMB_DUE = 1,
    BOMB_GONE = 2
};

/* Aims for where the player will be in two frames. own_6B spaces the bombs 81 frames apart. */
void bomb_flyer_hovering_update(Object *o) {
    s16 dx;
    s16 margin;

    if (o->state == STATE_AT_REST && o->step == CLOWN_DIE) {
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
        return;
    }
    switch (o->command) {
    case COMMAND_SPEEDS:
        o->speed_x = o->timer;
        o->speed_y = o->link;
        break;
    case COMMAND_WAIT:
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        break;
    }
    dx = o->x + o->offset_x - player.x - player.offset_x - player.speed_x * 2;
    margin = 10;
    if (dx < -margin) {
        if (!(o->flags & OBJ_FLIP) && o->step != CLOWN_DROP_BOMB) {
            o->flags |= OBJ_FLIP;
            script_go_to_label(o, LABEL_TURN_RIGHT, 1);
        } else if (o->flags & OBJ_FLIP)
            o->speed_x = 3;
    } else if (dx > margin) {
        if (o->flags & OBJ_FLIP && o->step != CLOWN_DROP_BOMB) {
            o->flags &= ~OBJ_FLIP;
            script_go_to_label(o, LABEL_TURN_LEFT, 1);
        } else if (!(o->flags & OBJ_FLIP))
            o->speed_x = -3;
    } else
        o->speed_x = 0;
    dx = o->offset_x + (o->flags & OBJ_FLIP ? 16 : -16);
    if (object_probe_turn_mark(o, dx, o->offset_y))
        o->speed_x = 0;
    if (o->state == STATE_AT_REST && o->step == CLOWN_RISE_BACK) {
        if (o->y <= o->start_y) {
            o->speed_y = 0;
            o->own_3E = BOMB_NONE;
            o->y = o->start_y;
            script_go_to_label(o, LABEL_IN_PLACE, 1);
        }
    } else if (o->state == STATE_AT_REST && o->step == CLOWN_DROP_BOMB) {
        if (o->frame > 15 && o->own_3E == BOMB_DUE) {
            bomb_flyer_send_bomb(o);
            o->own_3E = BOMB_GONE;
        }
    }
    if (o->own_3E != BOMB_NONE) {
        if (++o->own_6B > 80) {
            o->own_6B = 0;
            o->own_3E = BOMB_NONE;
        }
    }
}

void bomb_flyer_update(Object *o) {
    if (o->state == STATE_AT_REST && o->step == CLOWN_DIE) {
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
        return;
    }
    switch (o->command) {
    case COMMAND_SPEEDS:
        o->speed_x = o->timer;
        o->speed_y = o->link;
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        break;
    case COMMAND_WAIT:
        break;
    }
    if (o->state == STATE_AT_REST && o->step == CLOWN_THROW_BOMB) {
        if (o->own_3E == 0 && o->frame > 5) {
            bomb_flyer_send_bomb(o);
            o->own_3E = 1;
        } else if (o->frame == 1)
            o->own_3E = 0;
    }
}

/* Sinks toward the player's feet, faster from higher up. own_3E is set once it is 90 pixels past him, and from then on
   it climbs. */
void diving_flyer_update(Object *o) {
    s16 dx; /* positive if the player is to the left */
    s16 dy; /* positive if his feet are lower */

    if (o->state == STATE_AT_REST && o->step == CLOWN_DIE) {
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
        return;
    }
    switch (o->command) {
    case COMMAND_SPEEDS:
        o->speed_x = o->timer;
        o->speed_y = o->link;
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        break;
    case COMMAND_WAIT:
        break;
    }
    dx = o->x + o->offset_x - player.x - player.offset_x;
    dy = player.y + player.offset_y - o->y - o->offset_y;
    if (o->own_3E == 0) {
        if (dy > 17) {
            if (dy <= 39)
                o->speed_y = 1;
            else if (dy <= 64)
                o->speed_y = 2;
            else if (dy <= 99)
                o->speed_y = 3;
            else if (ABS(dx) <= 164)
                o->speed_y = 4;
            else
                o->speed_y = 0; /* still too far to the side */
        } else
            o->speed_y = 0;
        if ((o->flags & OBJ_FLIP && dx > 90) || (!(o->flags & OBJ_FLIP) && dx < -90))
            o->own_3E = 1;
    } else if (dy > 120)
        o->speed_y = -2;
    else
        o->speed_y = -1;
}
