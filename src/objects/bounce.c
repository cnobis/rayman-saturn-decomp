/* Bounces of falling objects. object_fall calls these functions when the feet touch the ground. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"

s16 object_feet_depth_in_tile(Object *o) {
    return (o->y + o->offset_y) % 16;
}

/* For walkers. Each bounce halves the speed. Once it is down to 1 the object comes to rest in the given state and
   step. */
void object_bounce_then_set(Object *o, u8 state, u8 step) {
    if (o->speed_y <= 1) {
        o->speed_y = 0;
        object_set_state_and_step(o, state, step);
        if (state != STATE_IN_AIR)
            object_put_on_ground(o);
        return;
    }
    if (frame_divider[2] == 0) {
        switch (o->tile) {
        case TILE_EMPTY:
            break;
        case TILE_STEEP_1:
        case TILE_SLIPPERY_STEEP_1:
            o->speed_y = 1 - (o->speed_y >> 1);
            o->speed_x -= 2;
            break;
        case TILE_STEEP_2:
        case TILE_SLIPPERY_STEEP_2:
            o->speed_y = 1 - (o->speed_y >> 1);
            o->speed_x += 2;
            break;
        case TILE_GENTLE_1:
        case TILE_GENTLE_2:
        case TILE_SLIPPERY_GENTLE_1:
        case TILE_SLIPPERY_GENTLE_2:
            o->speed_y = 1 - ((o->speed_y + 1) >> 1);
            o->speed_x -= 1;
            break;
        case TILE_GENTLE_3:
        case TILE_GENTLE_4:
        case TILE_SLIPPERY_GENTLE_3:
        case TILE_SLIPPERY_GENTLE_4:
            o->speed_y = 1 - ((o->speed_y + 1) >> 1);
            o->speed_x += 1;
            break;
        case TILE_GROUND:
        case TILE_BLOCK:
        case TILE_SLIPPERY_GROUND:
            o->speed_y = -((o->speed_y + 1) >> 1);
            break;
        case TILE_THROWS_UP:
            o->speed_y = -((o->speed_y + 3) >> 1);
            break;
        }
    }
    if (o->speed_y < 0)
        object_set_step(o, 0);
}

/* A fast object can pass a slope and end up in the wall tile below it. The bounce then uses the slope. */
u8 object_ground_is_above(Object *o) {
    return tile_flags[o->tile].is_wall && tile_flags[o->tile_above].is_slope;
}

/* Hot rocks always bounce downhill. speed_x is in 1/16 pixel per frame, speed_y in whole pixels. */
void object_throw_up_from_ground(Object *o) {
    /* Uninitialized for other types, but only these two are passed in. */
    s16 horizontal;
    s16 vertical;

    if (o->type == TYPE_HOT_ROCK_FLYING) {
        horizontal = 32;
        vertical = -4;
    } else if (o->type == TYPE_HOT_ROCK_FALLING) {
        horizontal = 48;
        vertical = -6;
    }
    if (object_ground_is_above(o))
        o->tile = o->tile_above;

    switch (o->tile) {
    case TILE_GENTLE_3:
    case TILE_GENTLE_4:
    case TILE_SLIPPERY_GENTLE_3:
    case TILE_SLIPPERY_GENTLE_4:
        o->speed_y = vertical;
        o->speed_x = horizontal;
        break;
    case TILE_GENTLE_1:
    case TILE_GENTLE_2:
    case TILE_SLIPPERY_GENTLE_1:
    case TILE_SLIPPERY_GENTLE_2:
        o->speed_y = vertical;
        o->speed_x = -horizontal;
        break;
    case TILE_STEEP_2:
    case TILE_SLIPPERY_STEEP_2:
        o->speed_y = vertical + 2;
        o->speed_x = horizontal + 16;
        break;
    case TILE_STEEP_1:
    case TILE_SLIPPERY_STEEP_1:
        o->speed_y = vertical + 2;
        o->speed_x = -16 - horizontal;
        break;
    case TILE_GROUND:
    case TILE_BLOCK:
    case TILE_SLIPPERY_GROUND:
        o->speed_y = vertical;
        break;
    case TILE_THROWS_UP:
        o->speed_y = vertical - 3;
        break;
    }
    o->counts[0] = 0;
    o->counts[1] = 2;
}

/* For the hot rock and the dropped red fruit, which keep their x speed. With a positive rebound the new speed is
   rebound - speed_y, and less_high takes 1 off it. The callers set less_high when gravity has already been added in
   this frame. With rebound 0 every bounce starts at the same speed. */
void object_bounce_without_brake(Object *o, s16 less_high, s16 rebound) {
    s16 steep_factor;
    s16 gentle_factor;
    /* Both are 1. Without them this compiles differently. */
    s16 gentle_divisor;
    s16 steep_divisor;
    u8 ground_above;
    s16 type;

    steep_factor = 5;
    gentle_factor = 3;
    gentle_divisor = 1;
    steep_divisor = 1;
    if (o->state == STATE_IN_AIR && o->step == 1) {
        object_break_apart(o);
        return;
    }
    if (o->state == STATE_IN_AIR && o->step == 0) {
        type = o->type;
        o->type = TYPE_HOT_ROCK_FLYING;
        object_throw_up_from_ground(o);
        o->type = type;
        return;
    }
    if (o->speed_y >= 0) {
        ground_above = object_ground_is_above(o);
        switch (ground_above ? o->tile_above : o->tile) {
        case TILE_EMPTY:
        case TILE_SLIPPERY_GROUND:
            break;
        case TILE_STEEP_1:
        case TILE_SLIPPERY_STEEP_1:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x -= o->speed_y * steep_factor / steep_divisor;
            break;
        case TILE_STEEP_2:
        case TILE_SLIPPERY_STEEP_2:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x += o->speed_y * steep_factor / steep_divisor;
            break;
        case TILE_GENTLE_1:
        case TILE_GENTLE_2:
        case TILE_SLIPPERY_GENTLE_1:
        case TILE_SLIPPERY_GENTLE_2:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x -= o->speed_y * gentle_factor / gentle_divisor;
            break;
        case TILE_GENTLE_3:
        case TILE_GENTLE_4:
        case TILE_SLIPPERY_GENTLE_3:
        case TILE_SLIPPERY_GENTLE_4:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x += o->speed_y * gentle_factor / gentle_divisor;
            break;
        case TILE_THROWS_UP:
            if (o->speed_y == 0)
                o->speed_y++;
            break;
        }
        if (rebound > 0) {
            if (o->speed_y > 1) {
                o->speed_y = rebound - o->speed_y;
                if (less_high)
                    o->speed_y++;
            } else {
                o->speed_y = 0;
            }
        } else {
            o->speed_y = -3;
        }
        if (ground_above) {
            /* Lift the object out of the wall. */
            while (CALLED_AS(s16 (*)(s16, s16), tile_at)(o->x + o->offset_x, o->y + o->offset_y) == o->tile)
                o->y--;
            object_put_on_ground(o);
            object_read_ground(o);
        } else if (tile_flags[o->tile].is_wall && object_feet_depth_in_tile(o) > 3 && o->speed_y <= 2) {
            /* Too deep in the wall, so let it sink. */
            if (o->speed_y == 0)
                o->speed_y = 1;
        } else {
            object_put_on_ground(o);
        }
    }
    o->counts[0] = 0;
    /* Under these two rules counts[1] is the period and must survive. */
    if (OBJECT_STEP_BITS(o)->gravity != GRAVITY_BY_PERIOD && OBJECT_STEP_BITS(o)->gravity != GRAVITY_UP_BY_PERIOD)
        o->counts[1] = 0;
}

/* Same as object_bounce_without_brake, but each bounce also costs 5 of the x speed, 1 for the seed. With rebound 0, a
   ball or a plum jumps less high while the player stands on it. */
void object_bounce_with_brake(Object *o, s16 less_high, s16 rebound) {
    s16 brake;
    s16 slow; /* x speeds up to this become 0 */
    s16 steep_factor;
    s16 steep_divisor;
    s16 gentle_factor;
    s16 gentle_divisor;
    u8 ground_above;

    if (o->type == TYPE_SEED) {
        slow = 1;
        brake = 1;
        gentle_factor = 1;
        steep_factor = 1;
        steep_divisor = 1;
        gentle_divisor = 2;
    } else {
        brake = 5;
        slow = 4;
        steep_factor = 5;
        gentle_factor = 3;
        gentle_divisor = 1;
        steep_divisor = 1;
    }
    if (o->speed_y >= 0) {
        if (o->speed_x > 0)
            o->speed_x -= brake;
        else if (o->speed_x < 0)
            o->speed_x += brake;
        if (o->speed_x >= -slow && o->speed_x <= slow)
            o->speed_x = 0;
        ground_above = object_ground_is_above(o);
        switch (ground_above ? o->tile_above : o->tile) {
        case TILE_STEEP_1:
        case TILE_SLIPPERY_STEEP_1:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x -= o->speed_y * steep_factor / steep_divisor;
            break;
        case TILE_STEEP_2:
        case TILE_SLIPPERY_STEEP_2:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x += o->speed_y * steep_factor / steep_divisor;
            break;
        case TILE_GENTLE_1:
        case TILE_GENTLE_2:
        case TILE_SLIPPERY_GENTLE_1:
        case TILE_SLIPPERY_GENTLE_2:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x -= o->speed_y * gentle_factor / gentle_divisor;
            break;
        case TILE_GENTLE_3:
        case TILE_GENTLE_4:
        case TILE_SLIPPERY_GENTLE_3:
        case TILE_SLIPPERY_GENTLE_4:
            if (o->speed_y == 0)
                o->speed_y++;
            o->speed_x += o->speed_y * gentle_factor / gentle_divisor;
            break;
        case TILE_THROWS_UP:
            if (o->speed_y == 0)
                o->speed_y++;
            break;
        case TILE_EMPTY:
        case TILE_SLIPPERY_GROUND:
            break;
        }
        if (rebound > 0) {
            if (o->speed_y > 1) {
                o->speed_y = rebound - o->speed_y;
                if (less_high)
                    o->speed_y++;
            } else {
                o->speed_y = 0;
                o->hit_points = 2;
            }
        } else if (o->type == TYPE_PLUM || o->type == TYPE_PLUM_FLOATING || o->type == TYPE_PLUM_HANGING
                   || o->type == TYPE_ROLLING_BALL || o->type == TYPE_SPIKED_BALL) {
            if (player.link == o->id) {
                /* The small player is lighter. */
                if (player.scale)
                    o->speed_y = -4;
                else
                    o->speed_y = -3;
            } else
                o->speed_y = -5;
            if (o->type == TYPE_SPIKED_BALL)
                o->speed_y++;
        } else
            o->speed_y = -3;
        if (ground_above) {
            while (CALLED_AS(s16 (*)(s16, s16), tile_at)(o->x + o->offset_x, o->y + o->offset_y) == o->tile)
                o->y--;
            object_read_ground(o);
            object_put_on_ground(o);
        } else if (tile_flags[o->tile].is_wall && object_feet_depth_in_tile(o) > 3 && o->speed_y <= 2) {
            if (o->speed_y == 0)
                o->speed_y = 1;
        } else {
            object_put_on_ground(o);
        }
    }
    o->counts[0] = 0;
    if (OBJECT_STEP_BITS(o)->gravity != GRAVITY_BY_PERIOD && OBJECT_STEP_BITS(o)->gravity != GRAVITY_UP_BY_PERIOD)
        o->counts[1] = 0;
}
