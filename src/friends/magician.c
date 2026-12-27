/* Ten Tings buy a side level. OBJ_MARKED on the player means that he has been there already. The magician then rests
   for 200 frames before he makes the offer again. */
#include "common.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "player.h"

#define PRICE 10

enum {
    MAGICIAN_WAITS = 0,  /* loops over frames 0 to 19 */
    MAGICIAN_OFFERS = 1,
    MAGICIAN_ACCEPTS = 2,
    MAGICIAN_COUNTS = 3,
    MAGICIAN_LETS_IN = 5,
    MAGICIAN_REFUSES = 10,
    MAGICIAN_RESTS = 11
};

/* Pixels from the side of his box: how near the player has to be, and where he is placed */
#define NEAR_ENOUGH 16
#define PLACED_AT 12

/* own_3E is the count of Tings before the payment. */
void magician_take_tings(Object *o) {
    switch (o->step) {
    case MAGICIAN_OFFERS:
        if (player_counters.ting_count >= PRICE) {
            o->own_3E = player_counters.ting_count;
            object_set_step(o, MAGICIAN_ACCEPTS);
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_PAY_START);
        } else {
            object_set_step(o, MAGICIAN_REFUSES);
            o->flags &= ~OBJ_FLIP;
        }
        break;
    case MAGICIAN_COUNTS:
        object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_PAY);
        if (frame_divider[2] == 0 && o->own_3E - player_counters.ting_count < PRICE)
            player_counters.ting_count--;
        break;
    case MAGICIAN_LETS_IN:
        if (player.state == PLAYER_SPECIAL && player.step != MOVE_PAY_END && player.step != MOVE_CHEER)
            object_set_step(&player, MOVE_PAY_END);
        if (o->frame >= o->anims[o->anim].frame_count - 1) {
            object_set_step(o, MAGICIAN_WAITS);
            level_choose_next(o);
            objects_save_alive_flags();
            player.flags |= OBJ_MARKED;
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
        }
        break;
    }
}

/* Returns 0 if the level has none. level_choose_next has the same levels in its own switch. */
s16 side_level_of(u8 level) {
    s16 side_level = 0;

    switch (current_world) {
    case WORLD_DREAM_FOREST:
        switch (level) {
        case 2:
            side_level = 21;
            break;
        case 4:
            side_level = 20;
            break;
        case 12:
            side_level = 19;
            break;
        case 11:
            side_level = 18;
            break;
        }
        break;
    case WORLD_BAND_LAND:
        switch (level) {
        case 4:
            side_level = 17;
            break;
        case 9:
            side_level = 18;
            break;
        }
        break;
    case WORLD_PICTURE_CITY:
        switch (level) {
        case 3:
            side_level = 12;
            break;
        case 9:
            side_level = 13;
            break;
        }
        break;
    case WORLD_CAVES:
        if (level == 2)
            side_level = 12;
        break;
    case WORLD_BLUE_MOUNTAINS:
    case WORLD_CANDY_CHATEAU:
        break;
    }
    return side_level;
}

/* He ignores a small player, and one who is busy or whose Tings are still being counted, unless he was just in the side
   level. */
void magician_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 left_dx;
    s16 right_dx;
    u8 step;

    if ((player_abilities[1] & IS_SMALL)
        || (!(player.flags & OBJ_MARKED)
            && ((player.state != PLAYER_STANDING && player.state != PLAYER_SPECIAL) || pending_ting_count)))
        o->noticed = 0;
    step = o->step;
    if (step == MAGICIAN_WAITS) {
        if (player.flags & OBJ_MARKED) {
            if (player_counters.ting_count + pending_ting_count >= PRICE) {
                object_set_step(o, MAGICIAN_RESTS);
                o->own_6B = 200;
            } else
                player.flags &= ~OBJ_MARKED;
        } else if (o->noticed && o->frame <= 19) {
            if (player_counters.ting_count >= PRICE)
                o->frame = 20;
            else {
                object_set_step(o, MAGICIAN_REFUSES);
                o->flags &= ~OBJ_FLIP;
            }
        } else if (o->noticed == 0 && o->frame == 19) {
            o->frame = 0;
            if (o->noticed == 0)
                player.flags &= ~OBJ_MARKED;
        }
        return;
    }
    if (o->noticed) {
        if ((player.flags & OBJ_MARKED) && step == MAGICIAN_RESTS) {
            if (--o->own_6B == 0) {
                player.flags &= ~OBJ_MARKED;
                object_set_step(o, MAGICIAN_OFFERS);
            }
            return;
        }
        if (o->step == MAGICIAN_OFFERS) {
            if (!((player.state == PLAYER_STANDING && (player.step <= STAND_REST_2 || player.step == STAND_REST_3))
                  || player.state == PLAYER_WALKING))
                return;
            object_frame_box(o, &x, &y, &w, &h);
            /* from the player's center to both sides of his box */
            left_dx = o->x + o->offset_x - player.x - player.offset_x - (w >> 1);
            right_dx = o->x + o->offset_x - player.x - player.offset_x + (w >> 1);
            /* on the same ground, close to one side and facing him */
            if (ABS(player.y + player.offset_y - y - h) <= 8
                && ((ABS(left_dx) <= NEAR_ENOUGH && (player.flags & OBJ_FLIP))
                    || (ABS(right_dx) <= NEAR_ENOUGH && !(player.flags & OBJ_FLIP)))) {
                if (ABS(left_dx) <= NEAR_ENOUGH && (player.flags & OBJ_FLIP)) {
                    o->flags &= ~OBJ_FLIP;
                    player.x = o->x + o->offset_x - player.offset_x - (w >> 1) - PLACED_AT;
                } else if (ABS(right_dx) <= NEAR_ENOUGH && !(player.flags & OBJ_FLIP)) {
                    o->flags |= OBJ_FLIP;
                    player.x = o->x + o->offset_x - player.offset_x + (w >> 1) + PLACED_AT;
                }
                player.y = ((player.y + player.offset_y) >> 4 << 4) - player.offset_y;
                player.speed_x = 0;
                player_fine_speed_x = 0;
                player.speed_y = 0;
                player.own_3E = 0;
                magician_take_tings(o);
            }
        } else
            magician_take_tings(o);
    } else if (step != MAGICIAN_REFUSES && player.state != PLAYER_SPECIAL && step != MAGICIAN_OFFERS)
        object_set_step(o, MAGICIAN_OFFERS);
}
