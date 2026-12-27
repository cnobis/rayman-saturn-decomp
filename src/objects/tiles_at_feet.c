/* Reads the five tiles around an object's feet: tile, tile_above, tile_below, tile_left and tile_right. This runs in
   every frame before the type's own update. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

#define TILE_AT(x, y) CALLED_AS(s32 (*)(s16, s16), tile_at)(x, y)

/* player.own_3C while he stands at an edge */
enum {
    EDGE_NONE = -1,
    EDGE_AHEAD = 0, /* facing the drop */
    EDGE_BEHIND = 1 /* facing the ground */
};

#define TURN_FROM_COMMAND(label_right, label_left) \
    if (o->command == COMMAND_GO_LEFT) {           \
        label = label_right;                       \
        OBJECT_FLAGS(o)->flip = 1;                 \
    } else if (o->command == COMMAND_GO_RIGHT) {   \
        label = label_left;                        \
        OBJECT_FLAGS(o)->flip = 0;                 \
    }

/* Turns a walking object around at the end of the ground. Jumping insects also call this at a wall. The labels are
   those in the scripts of each type. */
void object_turn_at_edge(Object *o) {
    u8 label;

    label = NO_LABEL;
    switch (o->type) {
    case TYPE_DARK_CREATURE:
        if (o->own_5E[1] == 1 || o->own_5E[1] == 2 || o->own_5E[1] == 4 || o->own_5E[1] == 7) { /* variants */
            TURN_FROM_COMMAND(3, 2)
        }
        break;
    case TYPE_HUNTER:
        if (o->state == STATE_AT_REST
            && (o->step == 3 || o->step == 1 || o->step == 4 || o->step == 5 || o->step == 6))
            break;
        TURN_FROM_COMMAND(1, 0)
        break;
    case TYPE_SMALL_HUNTER:
    case TYPE_WARY_HUNTER:
        if (o->state == STATE_AT_REST && (o->step == 3 || o->step == 1))
            break;
        if (o->flags & OBJ_SCRIPT_ON) {
            TURN_FROM_COMMAND(1, 0)
        } else {
            TURN_FROM_COMMAND(6, 5)
        }
        break;
    case TYPE_STALK_CREATURE:
        if (o->state == STATE_AT_REST && o->step == 3)
            break;
        TURN_FROM_COMMAND(1, 0)
        break;
    case TYPE_STONE_MAN:
    case TYPE_STONE_MAN_SPARKING:
        TURN_FROM_COMMAND(5, 4)
        break;
    case TYPE_TRUMPET:
        if (o->state == STATE_AT_REST && o->step == 1)
            break;
        if (o->flags & OBJ_SCRIPT_ON) {
            TURN_FROM_COMMAND(1, 0)
        }
        break;
    case TYPE_HAMMER_CLOWN:
    case TYPE_WATER_CLOWN:
        if (o->flags & OBJ_SCRIPT_ON) {
            TURN_FROM_COMMAND(1, 0)
        }
        break;
    case TYPE_WALKING_THROWER:
        if (o->command == COMMAND_GO_LEFT) {
            label = 2;
            OBJECT_FLAGS(o)->flip = 1;
        } else {
            label = 0;
            OBJECT_FLAGS(o)->flip = 0;
        }
        break;
    case TYPE_JUMPING_INSECT:
        if (!(o->flags & OBJ_FLIP))
            OBJECT_FLAGS(o)->flip = 1;
        else
            OBJECT_FLAGS(o)->flip = 0;
        /* fall through */
    case TYPE_MIMIC_INSECT:
        if (o->state == STATE_AT_REST && o->step == 3)
            break;
        label = 3;
        o->link = 0;
        break;
    case TYPE_WALKING_DRUM:
        if (o->state == STATE_AT_REST && o->step == 2)
            break;
        object_set_state_and_step(o, STATE_WALKING, 1);
        if (!(o->flags & OBJ_FLIP)) {
            OBJECT_FLAGS(o)->flip = 1;
            label = 3;
        } else {
            OBJECT_FLAGS(o)->flip = 0;
            label = 2;
        }
        break;
    case TYPE_PEPPER:
        TURN_FROM_COMMAND(2, 1)
        break;
    case TYPE_BEETLE:
        if (o->state == STATE_AT_REST && (o->step == 24 || o->step == 18 || o->step == 19))
            break;
        object_set_state_and_step(o, STATE_AT_REST, 24);
        OBJECT_FLAGS(o)->flip ^= 1;
        o->speed_x = o->speed_y = 0;
        break;
    }
    /* Undo this frame's move. */
    if (label != NO_LABEL) {
        o->x -= o->speed_x;
        o->speed_x = 0;
        script_go_to_label(o, label, 1);
    }
}

/* The type is the third byte of a map cell. */
u8 tile_at_cell(s16 column, s16 row) {
    s32 type = TILE_EMPTY;

    if (column >= 0 && column <= level_map.w - 1 && row >= 0 && row <= level_map.h - 1)
        type = level_map.map[(row * level_map.w + column) * 4 + 2];
    return type;
}

/* The side tiles are read 16 pixels from the middle, 8 for the player and 4 for the small player. In the air the tile
   at the feet counts as empty until the feet reach its ground line. */
void object_read_tiles(Object *o) {
    u8 reach;
    s16 x;
    s16 y;
    s16 column;
    s32 row;
    s32 left;
    s16 right;
    s32 above;
    s32 coordinate;
    s32 y_in_tile;

    if (o->type == TYPE_PLAYER)
        reach = (player_abilities[1] & IS_SMALL) ? 4 : 8;
    else
        reach = 16;
    x = o->x + o->offset_x;
    y = o->y + o->offset_y;
    row = CALLED_AS(s32 (*)(s16, u8), signed_shift_right)(y, 4);
    column = signed_shift_right(x, 4);
    left = CALLED_AS(s32 (*)(s16, u8), signed_shift_right)(x - reach, 4);
    right = signed_shift_right(x + reach, 4);
    above = row - 1;
    o->tile_above = tile_at_cell(column, above);
    o->tile_left = tile_at_cell(left, row);
    /* Both remainders are taken from one variable. Two compile differently. */
    o->tile = o->state == STATE_IN_AIR
        ? (coordinate = y, y_in_tile = coordinate % 16, coordinate = x,
           tile_unless_above_ground(tile_at_cell(column, row), coordinate % 16, y_in_tile))
        : tile_at_cell(column, row);
    o->tile_right = tile_at_cell(right, row);
    o->tile_below = tile_at_cell(column, row + 1);
}

/* Never called. */
void object_bounce_off_side_tiles(Object *o) {
    if (tile_flags[o->tile_right].is_block || tile_flags[o->tile_left].is_block)
        o->speed_x = -o->speed_x;
}

/* Returns the tile the object stands on. If the tile at the feet has no ground, its neighbors are checked. At an edge
   the player stands on the neighboring tile. A walker about to step over an edge is turned around, and TILE_BLOCK as
   its tile keeps it from falling. */
u8 object_read_ground(Object *o) {
    s32 tile;
    u8 side;
    s32 x;
    s32 y;

    object_read_tiles(o);
    if (o->type == TYPE_PLAYER) {
        player.own_3C = EDGE_NONE;
        /* Any other tile leaves on_firm_ground as it is. */
        switch (player.tile) {
        case TILE_EMPTY:
        case TILE_TURN_MARK:
            break;
        case TILE_STEEP_1:
        case TILE_STEEP_2:
        case TILE_GENTLE_1:
        case TILE_GENTLE_2:
        case TILE_GENTLE_3:
        case TILE_GENTLE_4:
        case TILE_CLIMB:
        case TILE_GROUND:
        case TILE_BLOCK:
            on_firm_ground = 1;
            break;
        case TILE_SLIPPERY_FIRST:
        case TILE_SLIPPERY_FIRST + 1:
        case TILE_SLIPPERY_FIRST + 2:
        case TILE_SLIPPERY_FIRST + 3:
        case TILE_SLIPPERY_FIRST + 4:
        case TILE_SLIPPERY_LAST:
        case TILE_SLIPPERY_GROUND:
            on_firm_ground = 0;
            break;
        }
    }
    if (!tile_flags[o->tile].is_ground) {
        /* own_40 of the player is the index of the map cell at his feet. */
        if (o->type == TYPE_PLAYER)
            tile = (s8)level_map.map[player.own_40 * 4 + 2];
        else
            tile = TILE_AT(o->x + o->offset_x, o->y + o->offset_y);
        if (o->state == STATE_IN_AIR && !tile_flags[tile & 255].is_ground)
            tile = TILE_AT(o->x + o->offset_x, o->y + o->offset_y + 16);
        if (tile_flags[tile & 255].is_ground)
            return (u8)tile;
        /* 1 for ground on the left, 2 on the right. Between two the nearer one wins. The shifts read is_ground, and a
           plain field access gives different code. */
        side = tile_flags[o->tile_left].is_ground + (*(u8 *)&tile_flags[o->tile_right] >> 4 >> 2 & 1) * 2;
        if (side == 3)
            side = ((s16)(o->x + o->offset_x) & 15) <= 7 ? 1 : 2;
        if (side != 0) {
            /* Now 0 is left and 1 is right, as in flip. */
            side--;
            if (o->type == TYPE_PLAYER) {
                if (on_firm_ground == 1) {
                    /* Ground above the neighbor means a wall. */
                    y = (s16)(player.y + player.offset_y - 16);
                    x = player.x + player.offset_x;
                    if (side)
                        x += 16;
                    else
                        x -= 16;
                    if (!tile_flags[(u8)TILE_AT(x, y)].is_ground) {
                        if (player.state != PLAYER_IN_AIR) {
                            if (side != OBJECT_FLAGS(&player)->flip)
                                o->own_3C = EDGE_AHEAD;
                            else
                                o->own_3C = EDGE_BEHIND;
                        }
                        /* Reads tile_left and tile_right as an array. */
                        player.tile = side ? (&player.tile_left)[1] : (&player.tile_left)[0];
                    }
                }
            } else if (OBJECT_FLAGS(o)->flip != side && o->state != STATE_IN_AIR
                       && ((o->type == TYPE_HUNTER && o->flags & OBJ_SCRIPT_ON) || o->type == TYPE_SMALL_HUNTER
                           || o->type == TYPE_WARY_HUNTER || o->type == TYPE_STALK_CREATURE
                           || o->type == TYPE_STONE_MAN || o->type == TYPE_STONE_MAN_SPARKING
                           || o->type == TYPE_HAMMER_CLOWN || o->type == TYPE_WATER_CLOWN
                           || (o->type == TYPE_WALKING_THROWER && o->own_3C != 0) || o->type == TYPE_TRUMPET
                           || o->type == TYPE_MIMIC_INSECT || o->type == TYPE_JUMPING_INSECT
                           || o->type == TYPE_WALKING_DRUM || o->type == TYPE_PEPPER || o->type == TYPE_BEETLE
                           || (o->type == TYPE_DARK_CREATURE
                               && (o->own_5E[1] == 1 || o->own_5E[1] == 4
                                   || (o->own_5E[1] == 7 && o->own_69 == 2))
                               && (o->state != STATE_AT_REST || o->step != 4)))) {
                object_turn_at_edge(o);
                o->tile = TILE_BLOCK;
            }
        }
    }
    return o->tile;
}
