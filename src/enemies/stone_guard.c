/* One guard never leaves its spot, the other walks and jumps after the player. The code picks the walking guard's
   script label by the distance and the terrain, and the script moves it. Both throw through
   stone_guard_update_standing. */
#include "common.h"
#include "camera.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "script.h"

/* Script labels */
enum {
    LABEL_PLAYER_NEAR = 7,       /* end of a step or way blocked, player near */
    LABEL_TURNED = 11,
    LABEL_PLAYER_GONE = 12,      /* same, player gone */
    LABEL_PLAYER_KEEPS_AWAY = 13,
    LABEL_ON_MARK = 14,
    LABEL_FREE = 17              /* nothing in the way */
};

u8 stone_guard_is_standing(Object *o) {
    u8 standing = 0;

    if (o->state == STATE_AT_REST) {
        if (o->step == STONE_STAND || o->step == STONE_STAND_SIDEWAYS || o->step == STONE_IDLE)
            standing = 1;
    }
    return standing;
}

/* own_69 is set once the player has come within 170 pixels. After the guard has gone for him, own_6B holds off the
   next decision for 100 frames. A wall, a turn mark or the edge of the level overrides choice. */
void stone_guard_walking_update(Object *o) {
    u8 flip;
    s16 dx;
    s16 dy;
    s16 choice; /* 1: player close, -1: player keeps his distance. Uninitialized after the gotos to act */

    if (stone_guard_is_standing(o)) {
        o->speed_x = 0;
        flip = OBJECT_FLAGS(o)->flip;
        object_face_player(o);
        if (OBJECT_FLAGS(o)->flip != flip)
            script_go_to_label(o, LABEL_TURNED, 0);
    }
    dx = ABS(player.x + player.offset_x - o->x - o->offset_x);
    dy = ABS(player.y + player.offset_y - o->y - o->offset_y);
    if (o->state == STATE_IN_AIR)
        goto act;
    if (o->state == STATE_WALKING)
        goto act;
    if (o->state == STATE_AT_REST && o->step == STONE_CROUCH && OBJECT_ANIM_ENDS(o)) {
        object_set_state_and_step(o, STATE_IN_AIR, STONE_JUMP);
        o->speed_y = -7;
        o->counts[0] = 0;
        o->counts[1] = 4;
        o->y -= 14;
        goto act;
    }
    choice = 0;
    if (o->noticed) {
        if (dx <= 169 && dy <= 37)
            o->own_69 = 1;
        if (stone_guard_is_standing(o)) {
            if (dx <= 94 && dy <= 49 && o->own_6B == 0) {
                choice = 1;
                o->own_6B = 100;
            } else if (o->own_69 && o->own_6B == 0) {
                choice = -1;
                o->own_69 = 0;
            }
        }
    }
    if (o->speed_x == 0)
        stone_guard_update_standing(o);
act:
    if (o->own_6B)
        o->own_6B--;
    if (o->speed_x != 0 || choice != 0) {
        s16 foot_x = o->offset_x;

        if (object_probe_turn_mark(o, foot_x, o->offset_y - 16))
            script_go_to_label(o, LABEL_ON_MARK, 1);
        else {
            if (tile_flags[object_find_wall(o, 0)].is_wall || o->x + o->offset_x <= 31
                || o->x + o->offset_x > camera_x_max + 268) {
                if (o->state != STATE_IN_AIR) {
                    o->x -= o->speed_x;
                    if (o->noticed) {
                        script_go_to_label(o, LABEL_PLAYER_NEAR, 1);
                        o->frame = 0;
                    } else
                        script_go_to_label(o, LABEL_PLAYER_GONE, 1);
                    o->speed_x = 0;
                    goto move;
                }
            }
            if (o->state != STATE_WALKING && o->state != STATE_IN_AIR) {
                if (choice < 0)
                    script_go_to_label(o, LABEL_PLAYER_KEEPS_AWAY, 1);
                else
                    script_go_to_label(o, LABEL_FREE, 1);
            }
        }
    }
move:
    object_speed_from_step(o);
    if (o->state != STATE_IN_AIR)
        object_follow_ground(o);
}

/* 250 frames of standing around between two throws (own_6B) */
void stone_guard_update(Object *o) {
    u8 flip;

    if (stone_guard_is_standing(o)) {
        o->speed_x = 0;
        flip = OBJECT_FLAGS(o)->flip;
        object_face_player(o);
        if (OBJECT_FLAGS(o)->flip != flip)
            script_go_to_label(o, LABEL_TURNED, 0);
        if (o->own_6B == 0)
            stone_guard_update_standing(o);
        else
            o->own_6B--;
    } else {
        stone_guard_update_standing(o);
        if (o->state == STATE_AT_REST && o->step == STONE_THROW_AIMED)
            o->own_6B = 250;
    }
    object_follow_ground(o);
}
