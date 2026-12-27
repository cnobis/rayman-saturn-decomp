/* For most enemies here the script gives the direction and the step gives the speed. At a wall the enemy turns around
   and sends its script to the label for the other direction. The throwing of the walking thrower and the stone men is
   in throwers.c. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

/* Steps of the walker in STATE_AT_REST */
enum {
    WALKER_LOOK = 2,         /* turns around at the end */
    WALKER_VANISH = 5        /* in a beam of light */
};

/* Steps of the walker in STATE_IN_AIR */
enum {
    WALKER_HOVER = 0,
    WALKER_FALL = 1,
    WALKER_FLOAT = 2         /* stopped by a ceiling */
};

#define WALKER_MAY_VANISH 64 /* step flag */

enum {
    THROWER_READY = 0,
    THROWER_READY_2 = 4,
    THROWER_DIE = 7,
    THROWER_LOSE_GROUND = 8
};

enum {
    STONE_CAP_DIE = 3,       /* at rest */
    STONE_CAP_STRUCK = 1,    /* in the air without its cap */
    STONE_CAP_CURL_UP = 3    /* in the air */
};

#define TRUMPET_DIE 1

/* Script labels */
enum {
    THROWER_LABEL_LEFT = 0,
    THROWER_LABEL_RIGHT = 2,
    STONE_MAN_LABEL_LEFT = 4,
    STONE_MAN_LABEL_RIGHT = 5,
    STONE_CAP_LABEL_LEAP = 2,    /* at a wall, at the end of the ground or on sight of the player */
    STONE_CAP_LABEL_MARK = 8,
    STONE_CAP_LABEL_MARK_IN_AIR = 9
};

/* A walker vanishes if it falls too fast. When the player loses a life, all walkers in a step with WALKER_MAY_VANISH
   go too. */
void walker_update(Object *o) {
    if (o->timer != 0)
        o->timer--;
    if ((player_life_lost && OBJECT_STEP(o).flags & WALKER_MAY_VANISH)
        || (o->state == STATE_IN_AIR && o->step == WALKER_FALL && o->speed_y > 2)) {
        object_set_state_and_step(o, STATE_AT_REST, WALKER_VANISH);
        o->speed_x = 0;
        o->speed_y = -10;
    }
    switch (IN_STEP(o->state, o->step)) {
    case IN_STEP(STATE_AT_REST, 0):
    case IN_STEP(STATE_AT_REST, 1):
    case IN_STEP(STATE_AT_REST, 3):
    case IN_STEP(STATE_AT_REST, 4):
    case IN_STEP(STATE_AT_REST, WALKER_VANISH):
        break;
    case IN_STEP(STATE_AT_REST, WALKER_LOOK):
        if (OBJECT_ANIM_ENDS(o))
            OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
        break;
    case IN_STEP(STATE_WALKING, 0):
        object_speed_from_step(o);
        if (tile_flags[object_find_wall(o, 0)].is_wall)
            OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
        object_follow_ground(o);
        break;
    case IN_STEP(STATE_IN_AIR, WALKER_FLOAT):
        o->speed_x = 0;
        /* fall through */
    case IN_STEP(STATE_IN_AIR, WALKER_HOVER):
    case IN_STEP(STATE_IN_AIR, WALKER_FALL):
        if (o->speed_y < 0 && tile_flags[(u8)object_find_block_above(o, 1)].is_block) {
            if (!player_life_lost)
                object_set_step(o, WALKER_FLOAT);
            o->speed_y = 0;
        }
        break;
    }
}

/* Never called. */
void striped_fish_move_by_command(Object *o) {
    switch (o->command) {
    case COMMAND_GO_UP:
        o->speed_y = -1;
        break;
    case COMMAND_GO_DOWN:
        o->speed_y = 1;
        break;
    case COMMAND_WAIT:
        o->speed_y = 0;
        break;
    }
    object_speed_from_step(o);
    if (o->state == STATE_WALKING && tile_flags[object_find_wall(o, 0)].is_wall) {
        switch (o->type) {
        case TYPE_STRIPED_FISH:
            object_set_state_and_step(o, STATE_AT_REST, 0);
            break;
        case TYPE_NOSED_FISH:
            object_set_state_and_step(o, STATE_AT_REST, 1);
            break;
        case TYPE_TUSKED_FISH:
            object_set_state_and_step(o, STATE_AT_REST, 4);
            break;
        }
        OBJECT_FLAGS(o)->flip ^= 1;
        o->speed_x = 0;
    }
}

/* own_3E blocks another throw until the thrower is ready again. own_3C is set once the script has made it walk since
   the last hit. */
void walking_thrower_walk(Object *o) {
    if (o->step == THROWER_DIE) {
        o->speed_y = -8;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
        return;
    }
    if (o->state == STATE_AT_REST && o->step == THROWER_READY)
        o->own_3E = 0;
    switch (o->command) {
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        o->own_3C = 1;
        if (o->state == STATE_AT_REST)
            object_set_state_and_step(o, STATE_WALKING, 0);
        if (o->state == STATE_WALKING) {
            if (tile_flags[object_find_wall(o, 0)].is_wall) {
                if (o->command == COMMAND_GO_LEFT) {
                    o->flags |= OBJ_FLIP;
                    script_go_to_label(o, THROWER_LABEL_RIGHT, 1);
                } else {
                    o->flags &= ~OBJ_FLIP;
                    script_go_to_label(o, THROWER_LABEL_LEFT, 1);
                }
            }
            object_speed_from_step(o);
            object_follow_ground(o);
        }
        break;
    case COMMAND_WAIT:
        switch (o->state) {
        case STATE_AT_REST:
            if (o->step == THROWER_READY_2)
                o->own_3E = 0;
            if (o->step == THROWER_LOSE_GROUND)
                object_leave_ground(o);
            break;
        case STATE_WALKING:
            if (!tile_flags[object_find_wall(o, 0)].is_wall)
                object_speed_from_step(o);
            else
                o->speed_x = 0;
            object_follow_ground(o);
            break;
        }
        break;
    }
}

void stone_man_walk(Object *o) {
    switch (o->command) {
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        if (o->state == STATE_AT_REST)
            object_set_state_and_step(o, STATE_WALKING, 0);
        if (tile_flags[object_find_wall(o, 0)].is_wall) {
            if (o->command == COMMAND_GO_LEFT) {
                o->flags |= OBJ_FLIP;
                script_go_to_label(o, STONE_MAN_LABEL_RIGHT, 1);
            } else {
                o->flags &= ~OBJ_FLIP;
                script_go_to_label(o, STONE_MAN_LABEL_LEFT, 1);
            }
            o->x -= o->speed_x; /* undo this frame's move */
        }
        object_speed_from_step(o);
        object_follow_ground(o);
        break;
    }
}

/* Runs for the caps placed in the level and for those that Mr Stone sends. Only the first kind reacts to turn marks. A
   struck cap flips every frame while it rolls through the air. */
void stone_cap_update(Object *o) {
    /* The state isn't tested, so STONE_CAP_CURL_UP (also 3, in the air) ends up here too. */
    if (o->step == STONE_CAP_DIE) {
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
        if (o->state == STATE_AT_REST)
            object_set_state_and_step(o, STATE_WALKING, 0);
        if (tile_flags[object_find_wall(o, 0)].is_wall) {
            if (o->command == COMMAND_GO_LEFT)
                o->flags |= OBJ_FLIP;
            else
                o->flags &= ~OBJ_FLIP;
            script_go_to_label(o, STONE_CAP_LABEL_LEAP, 1);
            /* falls 1 faster every five frames */
            o->counts[1] = 5;
            o->counts[0] = 0;
        } else if (object_probe_turn_mark(o, o->offset_x, o->offset_y - 16)
                   && object_point_enters_tile(o, o->offset_x, o->offset_y - 16) && o->type == TYPE_STONE_CAP) {
            if (o->command == COMMAND_GO_LEFT)
                o->flags |= OBJ_FLIP;
            else
                o->flags &= ~OBJ_FLIP;
            if (o->state == STATE_IN_AIR)
                script_go_to_label(o, STONE_CAP_LABEL_MARK_IN_AIR, 1);
            else
                script_go_to_label(o, STONE_CAP_LABEL_MARK, 1);
            o->counts[1] = 5;
            o->counts[0] = 0;
        }
        if (o->y + o->own_5E[0] < 0 || tile_flags[o->tile_above].is_block)
            o->speed_y++;
        object_speed_from_step(o);
        if (o->state != STATE_IN_AIR)
            object_follow_ground(o);
        else if (o->step == STONE_CAP_STRUCK || o->step == STONE_CAP_CURL_UP)
            OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
        break;
    }
}

/* For clouds, platforms, wheels and other level parts whose script sets both speeds. They are never drawn flipped. */
void object_follow_script_speeds(Object *o) {
    s16 dx;
    s16 dy;

    dx = object_probe_dx(o);
    dy = object_probe_dy(o);
    if (object_probe_turn_mark(o, dx, dy) && object_point_enters_tile(o, dx, dy))
        script_go_to_label(o, LABEL_AT_MARK, 1);
    o->flags &= ~OBJ_FLIP;
    if (o->command == COMMAND_SPEEDS) {
        o->speed_x = o->timer;
        o->speed_y = o->link;
    }
}

void trumpet_update(Object *o) {
    if (o->state == STATE_AT_REST && o->step == TRUMPET_DIE) {
        o->speed_x = 0;
        o->speed_y = -8;
    } else {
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
            if (o->state <= STATE_WALKING && o->step == 0) {
                object_set_state_and_step(o, STATE_WALKING, 0);
                object_speed_from_step(o);
                object_follow_ground(o);
            }
            break;
        case COMMAND_WAIT:
            object_follow_ground(o);
            break;
        case COMMAND_NONE:
            break;
        }
    }
    trumpet_update_push(o);
}
