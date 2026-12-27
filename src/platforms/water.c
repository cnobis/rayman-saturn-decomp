/* Rising water is a row of objects that each draw one piece of the surface */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

#define SURFACE_MIN_Y 144 /* minimum distance from the top of the screen */

#define RISE_COUNT 130 /* initial own_3C, in Dream Forest the water pauses when it is down to 40 */

/* The index in the row is also the step of the piece. */
#define LAY_PIECE(INDEX) \
    OBJECT_FLAGS(piece)->flip = 0; \
    piece->speed_y = 0; \
    piece->speed_x = 0; \
    piece->x = o->x + (INDEX) * WATER_PIECE_WIDTH; \
    piece->y = o->y; \
    object_update_screen_pos(piece); \
    piece->flags |= OBJ_ACTIVE | OBJ_ALIVE; \
    piece->own_3C = RISE_COUNT; \
    piece->step = (INDEX);

/* o is the first piece. The second is the first idle TYPE_WATER in the level's list, and the two objects after it are
   assumed to be the others. Without an idle one the loop runs to the end and the last two are written past the end of
   the list. */
void water_lay_out_row(Object *o) {
    s16 i;
    Object *piece;
    s16 count;

    o->y = camera_y_max + 214;
    o->x = camera_x - o->offset_x;
    o->own_3C = RISE_COUNT;
    i = 0;
    piece = level_objects.list;
    count = level_objects.count;
    for (; i < count; piece++, i++) {
        if (piece->type == TYPE_WATER && !(piece->flags & OBJ_ACTIVE)) {
            LAY_PIECE(1)
            break;
        }
    }
    piece++;
    LAY_PIECE(2)
    piece++;
    LAY_PIECE(3)
}

/* Dream Forest: hit_points is a delay before the row is laid out. It rises a pixel every second frame, pauses after 90
   frames and goes on when the player plants the seed (timer of the leader).

   Blue Mountains: rises during the forced scroll, then up to 30 pixels above where the player's feet were when the
   scroll ended. In the level with the roped slab the water sinks as the slab comes down. The lower edge of the arena
   follows the water.

   Except in Dream Forest, pieces that leave the screen on one side are moved to the other. */
void water_update(Object *o) {
    if ((player.flags & OBJ_ALIVE) && (player.state != PLAYER_SPECIAL || player.step != MOVE_LEVEL_DONE)) {
        switch (current_world) {
        case WORLD_DREAM_FOREST:
            switch (o->hit_points) {
            case 1:
                o->hit_points--;
                water_lay_out_row(o);
                break;
            case 0:
                if (o->own_3C > 40 || level_objects.list[water_leader_id].timer == 1) {
                    if (frame_divider[2] && (player.flags & OBJ_ALIVE) && o->y > SURFACE_MIN_Y)
                        o->speed_y = -1;
                    else
                        o->speed_y = 0;
                    if (o->own_3C > 0)
                        o->own_3C--;
                } else
                    o->speed_y = 0;
                break;
            default:
                o->hit_points--;
            }
            break;
        case WORLD_BLUE_MOUNTAINS:
            if (roped_slab_id == -1) {
                /* start_y is the target height, timer is 1 during the forced scroll */
                if (forced_scroll_y != -1) {
                    o->start_y = camera_y + SURFACE_MIN_Y;
                    if (o->y - 100 > o->start_y)
                        o->y -= 3;
                    o->y--;
                    if (o->y > o->start_y && frame_divider[2])
                        o->y--;
                    o->timer = 1;
                } else {
                    if (o->timer == 1) {
                        o->start_y = player.y + player.offset_y - 30;
                        o->timer = 0;
                    }
                    if (o->y > o->start_y)
                        o->y--;
                }
            } else if (level_objects.list[roped_slab_id].hit_points && o->y < camera_y_max + SURFACE_MIN_Y) {
                /* 14/16 pixel per frame (fraction in own_26) */
                if ((o->own_26 += 14) > 16) {
                    o->own_26 -= 16;
                    o->y++;
                }
            }
            arena_y_max = o->y - SURFACE_MIN_Y;
            /* fall through */
        case WORLD_PICTURE_CITY:
        case WORLD_CAVES:
            /* In level 8 of the caves the water gets 5 pixels higher with each piece moved to the right. */
            if (o->screen_x < -166) {
                o->x += WATER_PIECES * WATER_PIECE_WIDTH;
                if (++o->step > 3)
                    o->step = 0;
                if (current_level == 8 && current_world == WORLD_CAVES) {
                    o->start_y -= 5;
                    o->y = o->start_y;
                    if (o->y < camera_y_max + SURFACE_MIN_Y)
                        o->y = camera_y_max + SURFACE_MIN_Y;
                }
            } else if (o->screen_x > 366) {
                o->x -= WATER_PIECES * WATER_PIECE_WIDTH;
                /* 0 wraps around to 255 */
                if (--o->step > 3)
                    o->step = 3;
                if (current_level == 8 && current_world == WORLD_CAVES) {
                    o->start_y += 5;
                    o->y = o->start_y;
                    if (o->y < camera_y_max + SURFACE_MIN_Y)
                        o->y = camera_y_max + SURFACE_MIN_Y;
                }
            }
            break;
        }
    } else {
        o->speed_y = 0;
        o->speed_x = 0;
    }
    if (o->y < camera_y + SURFACE_MIN_Y)
        o->y = camera_y + SURFACE_MIN_Y;
}
