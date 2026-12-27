#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"

#define IS_BLOCK_AT(x, y) tile_flags[CALLED_AS(s16 (*)(s16, s16), tile_at)(x, y)].is_block

/* Splashing stops an object, but only the first time. Those that sink are moved below the screen. */
void object_enter_water(Object *o) {
    u8 type;

    if (o->tile != TILE_WATER)
        return;
    type = o->type;
    if (type == TYPE_PLAYER && player.state == PLAYER_FLYING)
        return;
    if (type == TYPE_DROPPED_RED_FRUIT) {
        o->flags &= ~OBJ_ALIVE;
        return;
    }
    if (type_flags[type].splashes_in_water) {
        if (!(o->flags2 & OBJ2_SPLASHED)) {
            object_show_splash(o);
            o->speed_x = o->speed_y = 0;
        }
        if (type_flags[o->type].sinks_in_water) {
            o->flags &= ~OBJ_ACTIVE;
            o->y = camera_y + 484;
        }
    }
}

/* own_69 = 1 marks an object that was pushed. If its type slows down, it then loses 1 of its x speed every 20
   frames. */
void object_move(Object *o) {
    s16 speed_x;
    s16 speed_y;
    s16 dx;
    s16 dy;
    s16 x;
    s16 y;
    s16 next_x;
    u8 moved;

    if (o->speed_x != 0 || o->speed_y != 0) {
        speed_x = o->speed_x;
        speed_y = o->speed_y;
        if (type_flags[o->type].slows_down && o->own_69 == 1 && frame_divider[20] == 0) {
            if (speed_x > 0)
                o->speed_x--;
            else
                o->speed_x++;
            if (o->speed_x == 0)
                o->own_69 = 0;
        }
        if (o->type == TYPE_FIST) {
            /* The fist keeps y with 4 more bits of precision. dx and dy stay uninitialized on this path although
               `moved` is computed from them. Nothing reads that flag. */
            player_fist.y_fine += signed_shift_left(speed_y, 4);
            o->y = player_fist.y_fine >> 4;
            o->x += o->speed_x;
        } else {
            if (type_flags[o->type].fine_speed_y)
                dy = speed_to_frame_pixels(o->speed_y);
            else
                dy = speed_y;
            if (type_flags[o->type].fine_speed_x)
                dx = speed_to_frame_pixels(o->speed_x);
            else
                dx = speed_x;
            if (type_flags[o->type].turns_at_walls) {
                /* 8 pixels above the feet, clear of the ground. */
                x = o->x + o->offset_x;
                y = o->y + o->offset_y - 8;
                next_x = x + dx;
                if ((!IS_BLOCK_AT(x, y) && IS_BLOCK_AT(next_x, y)) || next_x < 0
                    || next_x > camera_x_max + SCREEN_WIDTH) {
                    dx = -dx;
                    o->speed_x = -o->speed_x;
                }
            }
            o->x += dx;
            o->y += dy;
        }
        moved = dx != 0 || dy != 0;
        OBJECT_FLAGS2(o)->moved = moved;
        object_enter_water(o);
    } else {
        OBJECT_FLAGS2(o)->moved = 0;
    }
}
