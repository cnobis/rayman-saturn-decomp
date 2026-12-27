/* The maraca takes off once the player has landed on it and the handle has dropped (maraca_drop_handle). He steers it
   by where he stands. */
#include "common.h"
#include "effects.h"
#include "level.h"
#include "platforms.h"
#include "player.h"
#include "script.h"
#include "sound.h"

enum {
    MARACA_WAITS = 4,
    MARACA_FLIES = 12
};

#define LABEL_TURN 99 /* script label for turn marks */

enum {
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_TOP,
    SIDE_BOTTOM
};

#define CELL_IS_GROUND(cell) tile_flags[map[((cell) << 2) + 2]].is_ground

/* Treats the body as a square of 48 pixels that starts 25 pixels left of the middle and at the top of the body. A side
   is only tested in the last 3 pixels before a tile boundary. All three tiles along it count. */
s16 object_side_touches_ground(Object *o, s16 side) {
    s16 hit;
    s16 x;
    s16 y;
    s32 cell;
    u8 *map;

    hit = 0;
    x = o->x + o->offset_x - 25;
    y = o->y + o->own_5E[0];
    switch (side) {
    case SIDE_TOP:
        if ((s16)(y % 16) > 2)
            break;
        cell = (s16)(x >> 4) + level_map.w * (y >> 4);
        map = level_map.map;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell++;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell++;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        break;
    case SIDE_BOTTOM:
        if ((s16)(y % 16) <= 12)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 48) >> 4);
        map = level_map.map;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell++;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell++;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        break;
    case SIDE_LEFT:
        if ((s16)(x % 16) > 2)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 16) >> 4) - 1;
        map = level_map.map;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell += level_map.w;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell += level_map.w;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        break;
    case SIDE_RIGHT:
        if ((s16)(x % 16) <= 12)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 16) >> 4) + 3;
        map = level_map.map;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell += level_map.w;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        cell += level_map.w;
        if (CELL_IS_GROUND(cell))
            hit = 1;
        break;
    }
    return hit;
}

void maraca_update(Object *o) {
    s16 point_x;
    s16 point_y;
    s16 dx;
    s16 speed;

    if (o->state != STATE_AT_REST || o->step != MARACA_FLIES)
        return;
    point_x = object_probe_dx(o);
    point_y = object_probe_dy(o);
    if (object_probe_turn_mark(o, point_x, point_y)
        && object_point_enters_tile(o, point_x, point_y))
        script_go_to_label(o, LABEL_TURN, 1);
    o->flags &= ~OBJ_FLIP;
    speed = 0;
    if (o->command == COMMAND_SPEEDS)
        o->speed_y = o->link;
    /* Speeds 1 to 3 by distance from the middle, and 0 at the very edge */
    if (player.link == o->id) {
        dx = player.x + player.offset_x - (o->x + o->offset_x);
        if (dx > 0) {
            speed = 0;
            if (dx > 10)
                speed = 1;
            if (dx > 15)
                speed++;
            if (dx > 18)
                speed++;
            if (dx > 42)
                speed = 0;
        } else {
            dx = -dx;
            if (dx > 10)
                speed = -1;
            if (dx > 15)
                speed--;
            if (dx > 18)
                speed--;
            if (dx > 41)
                speed = 0;
        }
    }
    o->speed_x = speed;
    if (o->speed_y < 0) {
        if (object_side_touches_ground(o, SIDE_TOP)) {
            o->speed_y = 0;
            /* After 241 frames under a ceiling it bursts and goes back to the start. */
            if (++o->own_3C > 240) {
                o->y -= 80;
                object_show_burst(o);
                object_play_sound(SOUND_MARACA_BURSTS, o->id);
                o->x = o->start_x;
                o->y = o->start_y;
                object_set_state_and_step(o, STATE_AT_REST, MARACA_WAITS);
                o->speed_x = 0;
                o->speed_y = 0;
                sparkle_show_at_object(o);
            }
        } else
            o->own_3C = 0;
    }
    if (o->speed_x > 0) {
        if (object_side_touches_ground(o, SIDE_RIGHT))
            o->speed_x = 0;
    } else if (o->speed_x < 0) {
        if (object_side_touches_ground(o, SIDE_LEFT))
            o->speed_x = 0;
    }
}
