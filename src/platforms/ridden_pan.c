/* During the ride (player_rides_pan) OBJ2_CARRIES is off, and the pan is placed under the player's feet every
   frame. */
#include "common.h"
#include "platforms.h"
#include "player.h"

/* Animation frames. FALLS is the side that points down. */
enum {
    PAN_FALLS_RIGHT,
    PAN_HORIZONTAL,
    PAN_FALLS_LEFT
};

/* own_3C is the last speed of the ride. After the player's death the pan rolls on with it. */
void ridden_pan_carry_rider(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 speed;

    o->flags |= OBJ_FLIP;
    if (player_rides_pan == 1) {
        o->flags2 &= ~OBJ2_CARRIES;
        /* Clamped to 2 to 7. A player who moves backward leaves it unchanged. */
        if ((player.speed_x > 0 && player.flags & OBJ_FLIP) || (player.speed_x < 0 && !(player.flags & OBJ_FLIP))) {
            if (ABS(player.speed_x) <= 1)
                o->own_3C = player.speed_x > 0 ? 2 : -2;
            else if (ABS(player.speed_x) > 6)
                o->own_3C = player.speed_x > 0 ? 7 : -7;
            else
                o->own_3C = player.speed_x;
        }
        /* Updated every nine frames. On level ground at a speed of 2 or less the last tilt stays. */
        if (o->timer == 0) {
            speed = player.speed_y;
            if (ABS(speed) <= 0) {
                speed = player.speed_x;
                if (ABS(speed) > 2)
                    o->frame = PAN_HORIZONTAL;
            } else if (speed > 0) {
                if (player.speed_x > 0)
                    o->frame = PAN_FALLS_RIGHT;
                else if (player.speed_x < 0)
                    o->frame = PAN_FALLS_LEFT;
                else
                    o->frame = PAN_HORIZONTAL;
            } else if (speed < 0) {
                if (player.speed_x > 0)
                    o->frame = PAN_FALLS_LEFT;
                else if (player.speed_x < 0)
                    o->frame = PAN_FALLS_RIGHT;
                else
                    o->frame = PAN_HORIZONTAL;
            }
            o->timer = 8;
        } else
            o->timer--;
        /* The surface is own_5E[0] pixels below the top of part 0. */
        object_part_box(o, 0, &x, &y, &w, &h);
        y = o->own_5E[0] + y - (o->y + o->offset_y);
        o->x = player.x + player.offset_x - o->offset_x;
        o->y = player.y + player.offset_y - o->offset_y - y;
        if ((player.state == PLAYER_SPECIAL && (player.step == MOVE_DIE || player.step == MOVE_LEVEL_DONE))
            || !CALLED_AS(u8 (*)(), player_check_bounds_and_death)()) {
            player_abilities_restore();
            player_rides_pan = 0;
        }
    } else {
        o->flags2 |= OBJ2_CARRIES;
        o->timer = 0;
        o->frame = PAN_HORIZONTAL;
        if (player.state == PLAYER_SPECIAL && player.step == MOVE_DIE)
            o->speed_x = o->own_3C;
        else if (player.state == PLAYER_IN_AIR
                 && (player.step == AIR_TOP || player.step == AIR_FALL || player.step == 6))
            player.speed_x = 0; /* makes him drop straight down */
        else
            o->own_3C = 0;
    }
}
