/* The saucer changes course at signs, which are objects sitting on turn marks. The step of a sign is the instruction.
   Levers can rotate some of them. */
#include "common.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "sound.h"

enum {
    SAUCER_WAITS = 13,
    SAUCER_FLIES = 14
};

/* Steps of a sign */
enum {
    SIGN_RIGHT,
    SIGN_DOWN,
    SIGN_LEFT,
    SIGN_UP,
    SIGN_UP_OR_RIGHT,   /* corners swap horizontal and vertical flight */
    SIGN_DOWN_OR_RIGHT,
    SIGN_UP_OR_LEFT,
    SIGN_DOWN_OR_LEFT,
    SIGN_BACK,
    SIGN_MORE_X,        /* added to the signed speed, so SIGN_MORE_X slows a saucer that flies left */
    SIGN_LESS_X,
    SIGN_MORE_Y,
    SIGN_LESS_Y
};

/* Steps of a lever in state 5 */
enum {
    LEVER_STRUCK = 53,
    LEVER_TURNED = 54
};

/* True only once per tile. *tile gets the index of the map cell in any case. */
s16 object_enters_turn_mark(Object *o, s16 *tile, s16 dx, s16 dy) {
    s16 column;
    s16 row;
    s16 entered;

    column = (o->x + dx) >> 4;
    row = (o->y + dy) >> 4;
    *tile = column + row * level_map.w;
    entered = 0;
    if (*tile != o->last_cell) {
        o->last_cell = *tile;
        if (column >= 0 && column <= level_map.w - 1 && row >= 0 && row <= level_map.h - 1)
            entered = level_map.map[(*tile << 2) + 2] == TILE_TURN_MARK;
    }
    return entered;
}

/* The larger of the two speeds carries over into a new direction. The signs from SIGN_MORE_X on change it by 1 and keep
   it between 2 and 4. */
void saucer_update(Object *o) {
    s16 tile;
    u8 offset_x, offset_y;
    u8 sign_offset_x, sign_offset_y;
    Object *sign;
    s16 i;
    s16 vx;
    s16 vy;
    s16 pace;
    s16 change;

    o->flags &= ~OBJ_FLIP;
    if (o->state != STATE_AT_REST)
        return;
    if (o->step != SAUCER_FLIES)
        return;
    offset_x = o->offset_x;
    offset_y = o->offset_y;
    if (!object_enters_turn_mark(o, &tile, offset_x, offset_y))
        return;
    sign = &level_objects.list[active_ids[0]];
    for (i = 0; i < active_count; i++, sign = &level_objects.list[active_ids[i]]) {
        if (sign->type != TYPE_SAUCER_SIGN)
            continue;
        sign_offset_x = sign->offset_x;
        sign_offset_y = sign->offset_y;
        if ((s16)(((sign->x + sign_offset_x) >> 4) + ((sign->y + sign_offset_y) >> 4) * level_map.w) != tile)
            continue;
        vx = o->speed_x;
        vy = o->speed_y;
        pace = ABS(vx) >= ABS(vy) ? ABS(vx) : ABS(vy);
        switch (sign->step) {
        case SIGN_RIGHT:
            vx = pace;
            vy = 0;
            break;
        case SIGN_DOWN:
            vx = 0;
            vy = pace;
            break;
        case SIGN_LEFT:
            vx = -pace;
            vy = 0;
            break;
        case SIGN_UP:
            vx = 0;
            vy = -pace;
            break;
        case SIGN_BACK:
            if (vx == 0) {
                if (vy > 0)
                    vy = -pace;
                else if (vy < 0)
                    vy = pace;
            } else if (vy == 0) {
                if (vx > 0)
                    vx = -pace;
                else if (vx < 0)
                    vx = pace;
            } else {
                vx = -vx;
                vy = -vy;
            }
            break;
        case SIGN_MORE_X:
        case SIGN_LESS_X:
            change = sign->step == SIGN_MORE_X ? 1 : -1;
            if (vy == 0) {
                if (vx > 0) {
                    vx = pace + change;
                    if (vx > 4)
                        vx = 4;
                    if (vx < 2)
                        vx = 2;
                } else if (vx < 0) {
                    vx = -pace + change;
                    if (vx > -2)
                        vx = -2;
                    if (vx < -4)
                        vx = -4;
                }
            }
            if (vx != 0)
                vy = 0;
            break;
        case SIGN_MORE_Y:
        case SIGN_LESS_Y:
            change = sign->step == SIGN_MORE_Y ? 1 : -1;
            if (vx == 0) {
                if (vy > 0) {
                    vy = pace + change;
                    if (vy > 4)
                        vy = 4;
                    if (vy < 2)
                        vy = 2;
                } else if (vy < 0) {
                    vy = -pace + change;
                    if (vy > -2)
                        vy = -2;
                    if (vy < -4)
                        vy = -4;
                }
            }
            if (vy != 0)
                vx = 0;
            break;
        case SIGN_UP_OR_RIGHT:
            if (vx == 0) {
                vx = pace;
                vy = 0;
            } else if (vy == 0) {
                vx = 0;
                vy = -pace;
            }
            break;
        case SIGN_DOWN_OR_RIGHT:
            if (vx == 0) {
                vx = pace;
                vy = 0;
            } else if (vy == 0) {
                vx = 0;
                vy = pace;
            }
            break;
        case SIGN_UP_OR_LEFT:
            if (vx == 0) {
                vx = -pace;
                vy = 0;
            } else if (vy == 0) {
                vx = 0;
                vy = -pace;
            }
            break;
        case SIGN_DOWN_OR_LEFT:
            if (vx == 0) {
                vx = -pace;
                vy = 0;
            } else if (vy == 0) {
                vx = 0;
                vy = pace;
            }
            break;
        }
        o->speed_x = vx;
        o->speed_y = vy;
        return;
    }
}

/* Corners and the other special signs are invisible, since layer 0 is not drawn. */
void saucer_sign_update(Object *o) {
    switch (o->step) {
    case SIGN_RIGHT:
    case SIGN_DOWN:
    case SIGN_LEFT:
    case SIGN_UP:
        o->flags &= ~OBJ_FLIP;
        o->layer = 4;
        break;
    default:
        o->layer = 0;
    }
}

void saucer_lever_flip_sign(Object *o) {
    Object *sign;

    if (o->state != 5)
        return;
    if (o->step != LEVER_STRUCK)
        return;
    object_play_sound(SOUND_SIGN_TURNS, o->id);
    object_set_state_and_step(o, 5, LEVER_TURNED);
    sign = &level_objects.list[group_next[o->id]];
    if (sign->type != TYPE_SAUCER_SIGN)
        return;
    switch (sign->step) {
    case SIGN_RIGHT:
        object_set_step(sign, SIGN_DOWN);
        break;
    case SIGN_DOWN:
        object_set_step(sign, SIGN_LEFT);
        break;
    case SIGN_LEFT:
        object_set_step(sign, SIGN_UP);
        break;
    case SIGN_UP:
        object_set_step(sign, SIGN_RIGHT);
        break;
    }
}

/* Called when the player steps on, provided that JOE_PLUG_IN is set. */
void saucer_set_off(Object *o) {
    if (o->state == STATE_AT_REST && o->step == SAUCER_WAITS) {
        object_set_state_and_step(o, STATE_AT_REST, SAUCER_FLIES);
        o->speed_x = 2;
        o->speed_y = 0;
    }
}
