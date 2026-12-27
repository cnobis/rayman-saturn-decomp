/* Walking, waiting, rising and sinking as the script says. This is the whole update of a type that has no function of
   its own, and some of the others call it too. */
#include "common.h"
#include "enemies.h"
#include "object.h"
#include "object_types.h"
#include "script.h"

void object_command_wait(Object *o) {
    if (o->state == STATE_WALKING) {
        o->speed_y = 0;
        o->speed_x = 0;
        object_set_state_and_step(o, STATE_AT_REST, 0);
    } else if (o->type == TYPE_LEAPING_FISH && o->state == STATE_AT_REST && o->step == 0) {
        o->speed_y = 0;
    }
}

/* An object at rest starts walking, unless its step is one of those listed. Steps 2, 11 and 22 are the attacks of the
   bandits and clowns. */
void object_command_walk(Object *o) {
    s16 step = o->step;
    s16 type = o->type;

    if (step != 1 && step != 2 && step != 11 && step != 22 && step != 3 && step != 9 && step != 4 && step != 5
        && step != 6 && step != 15 && step != 16 && step != 17) {
        if (type != TYPE_BANDIT && type != TYPE_BANDIT_LOBBING)
            object_set_state_and_step(o, STATE_WALKING, 0);
        object_speed_from_step(o);
        object_follow_ground(o);
    } else {
        if (step == 3 || step == 6) {
            o->flags &= ~OBJ_SCRIPT_ON;
            o->speed_y = -8;
        } else if (step == 11 || step == 2 || step == 22) {
            switch (type) {
            case TYPE_BANDIT:
            case TYPE_BANDIT_LOBBING:
                bandit_throw(o);
                break;
            case TYPE_HAMMER_CLOWN:
                hammer_clown_shake_player(o);
                break;
            case TYPE_WATER_CLOWN:
                water_clown_update_throw(o);
                break;
            }
        }
    }
}

/* A lift that the player has called counts script_arg down itself. When the time is up it becomes an ordinary lift that
   starts from where it stopped. */
void object_command_up_down(Object *o) {
    switch (o->type) {
    case TYPE_LEAPING_FISH:
        if (o->state == STATE_AT_REST && o->step == 0) {
            if (o->command == COMMAND_GO_UP)
                o->speed_y = -2;
            else
                o->speed_y = 2;
        }
        break;
    case TYPE_LIFT:
        if (o->command == COMMAND_GO_UP)
            o->speed_y = -2;
        else if (o->command == COMMAND_GO_DOWN)
            o->speed_y = 2;
        break;
    case TYPE_LIFT_CALLED:
        if (--o->script_arg > 0) {
            if (o->command == COMMAND_GO_UP)
                o->speed_y = -1;
            else if (o->command == COMMAND_GO_DOWN)
                o->speed_y = 1;
        } else {
            o->speed_y = 0;
            o->start_y = o->y;
            o->type = TYPE_LIFT;
            o->script_arg = 0;
            o->command = COMMAND_WAIT;
        }
        break;
    }
}

void hunter_stop_script(Object *o) {
    if (o->type == TYPE_HUNTER && o->state == STATE_WALKING && o->step == 11)
        o->flags &= ~OBJ_SCRIPT_ON;
}

void object_follow_command(Object *o) {
    s16 state = o->state;

    hunter_stop_script(o);
    switch (o->command) {
    case COMMAND_WAIT:
        object_command_wait(o);
        break;
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_LEFT)
            o->flags &= ~OBJ_FLIP;
        else
            o->flags |= OBJ_FLIP;
        if (state == STATE_WALKING) {
            object_speed_from_step(o);
            object_follow_ground(o);
        } else if (state == STATE_IN_AIR)
            object_speed_from_step(o);
        else if (state == STATE_AT_REST)
            object_command_walk(o);
        break;
    case COMMAND_GO_UP:
    case COMMAND_GO_DOWN:
        object_command_up_down(o);
        break;
    case COMMAND_SPEEDS:
        /* See script_read_speeds. */
        o->speed_x = o->timer;
        o->speed_y = o->link;
        break;
    case COMMAND_NONE:
        break;
    }
}
