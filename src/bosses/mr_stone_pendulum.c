/* The stone pendulum of Mr Stone's fight has a base with five stones and a large grinning head on top. Struck on the
   head it swings, and only the head can hurt Mr Stone. */
#include "common.h"
#include "game.h"
#include "level.h"
#include "mr_stone.h"
#include "object_types.h"
#include "player.h"

/* It never leaves its state. */
enum {
    PENDULUM_STANDS = 3,
    PENDULUM_SWING_RIGHT = 4,
    PENDULUM_SWING_LEFT = 5,
    PENDULUM_ROCK_LEFT = 6, /* a hit that starts no swing, and the end of one */
    PENDULUM_ROCK_RIGHT = 7
};

/* part number and hit zone of the head */
#define STRIKING_PART 6

/* The swinging animations are drawn this far off its x. */
#define SWING_RIGHT_X 71
#define SWING_LEFT_X -85

#define PIECES 6

/* y of a piece's feet */
#define FLOOR_Y 264

#define SWING_DELAY(o) (o)->own_3C

/* Swings in the direction of the fist (at most once every 255 frames). In between, and when hit on a stone below the
   head, it only rocks. The lowest stone does nothing. */
void stone_pendulum_take_hit(Object *o, s16 zone) {
    if (zone == STRIKING_PART && !SWING_DELAY(o)) {
        if (level_objects.list[fist_id].speed_x > 0) {
            object_set_step(o, PENDULUM_SWING_RIGHT);
            o->x = o->start_x + SWING_RIGHT_X;
        } else {
            object_set_step(o, PENDULUM_SWING_LEFT);
            o->x = o->start_x + SWING_LEFT_X;
        }
        o->timer = 0;
        SWING_DELAY(o) = 255;
        o->frame = 255;
    } else if (zone > 1) {
        if (level_objects.list[fist_id].speed_x > 0)
            object_set_step(o, PENDULUM_ROCK_RIGHT);
        else
            object_set_step(o, PENDULUM_ROCK_LEFT);
    }
}

/* timer counts the swings (four at most). A hit on Mr Stone makes it the last one. */
void stone_pendulum_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 i;
    s16 part;
    s16 count;
    u8 anim_ends;
    Object *piece;

    if (--SWING_DELAY(o) < 0)
        SWING_DELAY(o) = 0;
    if (fight_record.fight.hit_phase == BLOW_WAS_LAST) {
        /* Mr Stone is defeated, and the pendulum falls apart. The base and the five stones become objects of
           TYPE_PENDULUM_PIECE, which are consecutive in the object list. Each starts where its part was drawn. The head
           is part of Mr Stone's own animation from here on. */
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        piece = level_objects.list;
        count = level_objects.count;
        for (i = 0; i < count; i++, piece++) {
            if (piece->type == TYPE_PENDULUM_PIECE) {
                for (part = 0; part < PIECES; piece++, part++) {
                    object_part_box(o, part, &x, &y, &w, &h);
                    piece->x = x;
                    piece->y = y;
                    piece->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                    if (part == 0) {
                        piece->speed_x = 0;
                        piece->speed_y = 0;
                    } else {
                        piece->speed_x = 2 - random_up_to(4);
                        if (piece->speed_x == 0)
                            piece->speed_x = 1;
                        piece->speed_y = -4 - random_up_to(3);
                    }
                    piece->counts[0] = 0;
                    piece->counts[1] = 5;
                    /* The offsets are the middle and the foot of each stone. */
                    switch (part) {
                    case 1:
                        object_set_state_and_step(piece, 2, 8);
                        piece->flags &= ~OBJ_FLIP;
                        piece->offset_y = 43;
                        piece->offset_x = 25;
                        piece->anim = 31;
                        break;
                    case 2:
                        object_set_state_and_step(piece, 2, 10);
                        piece->flags &= ~OBJ_FLIP;
                        piece->offset_y = 17;
                        piece->offset_x = 12;
                        piece->anim = 33;
                        break;
                    case 3:
                        object_set_state_and_step(piece, 2, 11);
                        piece->flags &= ~OBJ_FLIP;
                        piece->offset_y = 7;
                        piece->offset_x = 7;
                        piece->anim = 34;
                        break;
                    case 4:
                        object_set_state_and_step(piece, 2, 9);
                        piece->flags &= ~OBJ_FLIP;
                        piece->offset_y = 28;
                        piece->offset_x = 17;
                        piece->anim = 32;
                        break;
                    case 5:
                        object_set_state_and_step(piece, 2, 10);
                        piece->flags |= OBJ_FLIP;
                        piece->offset_y = 17;
                        piece->offset_x = 12;
                        piece->anim = 33;
                        break;
                    case 0:
                        object_set_state_and_step(piece, 0, 21);
                        piece->flags &= ~OBJ_FLIP;
                        piece->anim = 37;
                        break;
                    }
                }
                return;
            }
        }
    } else {
        if (o->step == PENDULUM_ROCK_LEFT || o->step == PENDULUM_ROCK_RIGHT)
            return;
        if (o->step == PENDULUM_STANDS)
            return;
        object_part_box(o, STRIKING_PART, &x, &y, &w, &h);
        x += 5;
        y += 5;
        w -= 10;
        h -= 10;
        if (boxes_meet(x, y, w, h, fight_record.fight.body_x, fight_record.fight.body_y, 32, 32)
            && fight_record.fight.hit_phase == BLOW_NONE) {
            fight_record.fight.hit_phase = BLOW_LANDED;
            o->timer = 4;
            if (++mr_stone_action_row > 5)
                mr_stone_action_row--;
            mr_stone_action_index = 0;
        }
        if (LEAVES_FRAME(o, o->anims[o->anim].frame_count - 1))
            anim_ends = 1;
        else
            anim_ends = 0;
        switch (o->step) {
        case PENDULUM_SWING_RIGHT:
            if (anim_ends) {
                if (++o->timer <= 3) {
                    object_set_step(o, PENDULUM_SWING_LEFT);
                    o->x = o->start_x + SWING_LEFT_X;
                } else {
                    object_set_step(o, PENDULUM_ROCK_LEFT);
                    o->x = o->start_x;
                }
            }
            break;
        case PENDULUM_SWING_LEFT:
            if (anim_ends) {
                if (++o->timer <= 3) {
                    object_set_step(o, PENDULUM_SWING_RIGHT);
                    o->x = o->start_x + SWING_RIGHT_X;
                } else {
                    object_set_step(o, PENDULUM_ROCK_RIGHT);
                    o->x = o->start_x;
                }
            }
            break;
        case PENDULUM_STANDS:
        case PENDULUM_ROCK_LEFT:
        case PENDULUM_ROCK_RIGHT:
            break;
        }
    }
}

/* Pieces bounce at half their speed. Gravity adds to speed_y once every counts[1] frames, so a period of 255
   practically turns it off when a piece comes to rest. Turning counts[0] around makes the rise mirror the fall. */
void pendulum_piece_bounce(Object *o) {
    s16 bounce_speed;

    if (o->speed_y > 0 && o->y + o->offset_y > FLOOR_Y) {
        o->speed_x = o->speed_x / 2;
        bounce_speed = -o->speed_y / 2;
        o->speed_y = bounce_speed;
        if (bounce_speed == 0)
            o->counts[1] = 255;
        o->counts[0] = 5 - o->counts[0];
    }
}
