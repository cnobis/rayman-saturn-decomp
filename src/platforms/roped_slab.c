/* The slab sinks toward the player. With the super helicopter he can fly up against the two weights that hang below
   it, and the slab stops when both are gone. */
#include "common.h"
#include "game.h"
#include "level.h"
#include "platforms.h"
#include "player.h"

/* In steps 16 to 20 the weight hangs lower and lower, each with its own box for the lower end. Every frame of contact
   takes a hit point, and at 0 the weight moves on to its next step. own_3C of the slab counts the weights that were
   not hit in this frame. */
void rope_weight_take_hit(Object *o) {
    s16 x;
    s16 y;
    s16 px;
    s16 py;
    u8 end_y;
    u8 end_h;
    s16 hit;
    s32 slab_id;

    slab_id = roped_slab_id;
    if (slab_id == -1) {
        return;
    }
    if (o->state == STATE_AT_REST) {
        if (o->x < level_objects.list[slab_id].x) {
            o->y = level_objects.list[slab_id].y + 112;
        } else {
            o->y = level_objects.list[slab_id].y + 120;
        }
    }
    if (player.state == PLAYER_IN_AIR && player.step == AIR_SUPER_HELICOPTER) {
        x = o->x;
        y = o->y;
        px = player.x;
        py = player.y;
        hit = 1;
        switch (o->step) {
        case 16:
            end_y = 48;
            end_h = 24;
            break;
        case 17:
            end_y = 48;
            end_h = 32;
            break;
        case 18:
        case 19:
            end_y = 56;
            end_h = 40;
            break;
        case 20:
            end_y = 56;
            end_h = 64;
            break;
        default:
            hit = 0;
            break;
        }
        if (hit) {
            hit = boxes_meet(px + 57, py + 26, 46, 4, x + 126, y + end_y, 4, end_h);
        }
        if (hit) {
            if (--o->hit_points == 0) {
                o->hit_points = o->start_hit_points;
                if (o->step <= 18) {
                    object_set_step(o, o->step + 1);
                } else {
                    rope_weight_wound_slab(o);
                }
            }
            if (level_objects.list[roped_slab_id].timer == 0) {
                rope_hit_mark_show(x + 128, py + 30);
            }
            level_objects.list[roped_slab_id].own_3C = 0;
            return;
        }
    }
    level_objects.list[roped_slab_id].own_3C++;
}

/* hit_points marks the progress: 0 until the player is below, then 10 and 5 while it sinks and 1 once it has stopped.
   speed_y counts up to 16, which is a pixel per frame, and beyond that y gets an extra pixel every 16 frames. timer is
   1 while a weight is being hit. */
void roped_slab_press_down(Object *o) {
    s16 x;

    if (o->hit_points == 0) {
        x = player.x;
        if (x + 47 > o->x && x < o->x + 186) {
            o->hit_points = 10;
            object_set_state_and_step(o, STATE_IN_AIR, 4);
        }
    }
    if (o->hit_points > 1) {
        if (o->speed_y <= 15) {
            if (frame_divider[8] == 0)
                o->speed_y++;
        } else if (frame_divider[16] == 0) {
            o->y++;
        }
    } else {
        o->speed_y = 0;
    }
    if (o->own_3C > 1)
        o->timer = 0;
    else
        o->timer = 1;
    o->own_3C = 0;
}

void rope_hit_mark_update(Object *o) {
    o->y = player.y - 98;
    if (o->frame == o->anims[o->anim].frame_count - 1
        && frame_divider[OBJECT_STEP(o).timing >> 4] == 0
        && level_objects.list[roped_slab_id].timer == 0)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
}
