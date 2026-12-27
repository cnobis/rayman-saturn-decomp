#include "common.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "script.h"

void rock_piece_update(Object *o) {
    switch (o->command) {
    case COMMAND_GO_LEFT:
        o->flags &= ~OBJ_FLIP;
        object_speed_from_step(o);
        switch (o->step) {
        case PIECE_LEFT:
            o->speed_y = 0;
            break;
        case PIECE_UP_LEFT:
            o->speed_y = o->speed_x;
            break;
        case PIECE_DOWN_LEFT:
            o->speed_y = -o->speed_x;
            break;
        }
        break;
    case COMMAND_GO_RIGHT:
        /* The flip is set only so that object_speed_from_step reads speed_right. Pieces are never drawn flipped. */
        o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        o->flags &= ~OBJ_FLIP;
        switch (o->step) {
        case PIECE_UP_RIGHT:
            o->speed_y = -o->speed_x;
            break;
        case PIECE_RIGHT:
            o->speed_y = 0;
            break;
        case PIECE_DOWN_RIGHT:
            o->speed_y = o->speed_x;
            break;
        }
        break;
    default:
        o->speed_x = 0;
        o->speed_y = 0;
        break;
    }
}

/* Thrown rocks (TYPE_HOT_ROCK) have a limited life in own_6B (in units of three frames). The ones placed in the level
   fly until they hit a wall. */
void hot_rock_update(Object *o) {
    s32 broken = 0;

    if (o->type == TYPE_HOT_ROCK) {
        if (o->own_6B != 0 && frame_divider[3] == 0)
            o->own_6B--;
        if (o->own_6B == 0) {
            object_break_apart(o);
            broken = 1;
        }
    }
    if (!broken) {
        if (tile_flags[object_find_wall(o, 0)].is_wall)
            object_break_apart(o);
        else if (o->state == STATE_IN_AIR && o->step == ROCK_AIMED)
            object_aim_at_saved_position(o, &o->speed_x, &o->speed_y, 30, 3);
    }
}
