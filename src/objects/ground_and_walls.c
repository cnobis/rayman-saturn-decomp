/* A tile is 16 by 16 pixels, and its type gives the ground line inside it: flat along the top edge, one of six slopes,
   or none. An object stands on that line with its feet. They are at (offset_x, offset_y) from its position. */
#include "common.h"
#include "arithmetic.h"
#include "friends.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

#define TILE_AT(x, y) CALLED_AS(s16 (*)(s16, s16), tile_at)(x, y)

/* player.own_3C while he is not at an edge, see object_read_ground. */
#define NO_EDGE -1

/* Every slope has a slippery twin of the same shape. */
#define SLIPPERY(slope) ((slope) + TILE_SLIPPERY_FIRST - TILE_STEEP_1)

#define NO_GROUND_CASES  \
    case TILE_EMPTY:     \
    case TILE_TURN_MARK: \
    case TILE_HURTS:     \
    case TILE_WATER:     \
    case TILE_KILLS:     \
    case TILE_PLUNGE

#define FLAT_GROUND_CASES \
    case TILE_THROWS_UP:  \
    case TILE_GROUND:     \
    case TILE_BLOCK:      \
    case TILE_SLIPPERY_GROUND

/* Height of the slope line x pixels from the left edge of the tile (0 is the top edge). Steep slopes change by one
   pixel per pixel, gentle ones by half a pixel. */
#define SLOPE_CASES(ground, x)    \
    FIVE_SLOPE_CASES(ground, x);  \
    case TILE_GENTLE_4:           \
    case SLIPPERY(TILE_GENTLE_4): \
        ground = ((x) >> 1) + 8;  \
        break

/* object_put_on_ground has its own formula for the sixth slope. */
#define FIVE_SLOPE_CASES(ground, x) \
    case TILE_STEEP_1:              \
    case SLIPPERY(TILE_STEEP_1):    \
        ground = 15 - (x);          \
        break;                      \
    case TILE_STEEP_2:              \
    case SLIPPERY(TILE_STEEP_2):    \
        ground = (x);               \
        break;                      \
    case TILE_GENTLE_1:             \
    case SLIPPERY(TILE_GENTLE_1):   \
        ground = 15 - ((x) >> 1);   \
        break;                      \
    case TILE_GENTLE_2:             \
    case SLIPPERY(TILE_GENTLE_2):   \
        ground = 7 - ((x) >> 1);    \
        break;                      \
    case TILE_GENTLE_3:             \
    case SLIPPERY(TILE_GENTLE_3):   \
        ground = (x) >> 1;          \
        break

s16 tile_is_block(s16 x, s16 y) {
    return TILE_AT(x, y) == TILE_BLOCK;
}

/* Pixels from a point down to the ground line, negative below it, 0 if the tile has no ground. x and y are relative to
   the tile. */
s16 tile_ground_distance(s16 tile, s16 x, s16 y) {
    s16 ground;

    switch (tile) {
    SLOPE_CASES(ground, x);
    FLAT_GROUND_CASES:
        ground = 0;
        break;
    case TILE_EMPTY:
    default:
        ground = y;
        break;
    }
    return ground - y;
}

/* A tile counts as empty until a falling object reaches its ground line. */
s16 tile_unless_above_ground(s16 tile, s16 x, s16 y) {
    s16 result;

    result = tile_ground_distance(tile, x, y) > 0 ? TILE_EMPTY : tile;
    return result;
}

/* Going uphill, the search for a block has to start higher. */
#define UPHILL_CASES(steep)       \
    case TILE_STEEP_1:            \
    case SLIPPERY(TILE_STEEP_1):  \
        if (o->speed_x >= 0)      \
            skip += steep;        \
        break;                    \
    case TILE_STEEP_2:            \
    case SLIPPERY(TILE_STEEP_2):  \
        if (o->speed_x <= 0)      \
            skip += steep;        \
        break;                    \
    case TILE_GENTLE_1:           \
    case TILE_GENTLE_2:           \
    case SLIPPERY(TILE_GENTLE_1): \
    case SLIPPERY(TILE_GENTLE_2): \
        if (o->speed_x >= 0)      \
            skip += 17;           \
        else                      \
            skip += 2;            \
        break;                    \
    case TILE_GENTLE_3:           \
    case TILE_GENTLE_4:           \
    case SLIPPERY(TILE_GENTLE_3): \
    case SLIPPERY(TILE_GENTLE_4): \
        if (o->speed_x <= 0)      \
            skip += 17;           \
        else                      \
            skip += 2;            \
        break

/* Looks for a TILE_BLOCK in the `rows` tiles above the feet. The search starts `skip` pixels up so that it misses the
   ground the object stands on, and every full 16 of them cost one row. The small player needs half the height. */
s32 object_find_block_above(Object *o, u8 rows) {
    s32 result = TILE_EMPTY;
    s16 skip = 0;
    s16 x;
    s16 y;
    u8 found;
    s32 i;
    s32 last;

    if (o->type == TYPE_PLAYER && o->scale != 0) {
        rows = signed_shift_right(rows, 1);
        if (!(OBJECT_STEP(&player).flags & STEP_LOW))
            rows = rows ? rows : 1;
    }
    x = o->x + o->offset_x;
    y = o->y + o->offset_y;
    switch (TILE_AT(x, y)) {
    NO_GROUND_CASES:
        skip += 8 - o->speed_y;
        break;
    UPHILL_CASES(17);
    FLAT_GROUND_CASES:
        switch (o->tile) {
        case TILE_STEEP_1:
        case TILE_STEEP_2:
        case SLIPPERY(TILE_STEEP_1):
        case SLIPPERY(TILE_STEEP_2):
            skip += 8;
            break;
        }
        switch (TILE_AT(x, y - 16)) {
        NO_GROUND_CASES:
            skip += 9;
            break;
        UPHILL_CASES(25);
        case TILE_CLIMB:
            skip += 1;
            break;
        default:
            skip += 8;
            break;
        }
        break;
    }
    rows -= signed_shift_right(skip, 4);
    /* rows is unsigned and may have wrapped around. */
    if (rows > 128)
        rows = 0;
    /* Two results that are thrown away. */
    signed_shift_right(x, 4);
    signed_shift_right(y - skip, 4);
    /* `last` is never read, but this compiles differently without it. */
    i = last = rows;
    found = 0;
    for (i = 0; i <= rows; i++) {
        if (tile_is_block(x, y - skip - (rows - i) * 16))
            found++;
    }
    if (found)
        result = TILE_BLOCK;
    return result;
}

/* Returns TILE_BLOCK if there is a wall ahead, or behind the object if `behind` is set. The object is moved 14
   pixels that way for the test, the player less when he is small or at an edge. An object that has no x speed gets
   TILE_EMPTY. */
u8 object_find_wall(Object *o, u8 behind) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 old_x;
    s16 direction;
    s16 reach;
    s32 less_at_edge;
    s16 step_x;
    u8 rows;
    u8 tile;

    direction = o->speed_x < 0 ? -1 : o->speed_x > 0;
    if (direction != 0) {
        if (o->type == TYPE_PLAYER) {
            less_at_edge = 4;
            if (player.scale != 0) {
                reach = 8;
                less_at_edge = 2;
            } else
                reach = 14;
            if (player.own_3C != NO_EDGE)
                reach -= less_at_edge;
        } else
            reach = 14;
        reach = direction * reach;
        if ((u8)behind)
            reach = -reach;
        old_x = o->x;
        o->x = reach + old_x;
        if (!(u8)behind) {
            /* This frame's move is still to come, so it is subtracted. */
            step_x = o->speed_x;
            if (type_flags[o->type].fine_speed_x)
                step_x /= 16;
            o->x -= step_x;
        }
        /* Bug: object_part_box returns a level coordinate, but y is used below as an offset inside the object. */
        if (o->flags2 & OBJ2_CARRIES)
            object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
        else
            y = 0;
        /* The body height in tiles. */
        rows = signed_shift_right(o->offset_y - (o->own_5E[0] + y), 4);
        if (o->type == TYPE_PLAYER && OBJECT_STEP(&player).flags & STEP_LOW)
            rows = signed_shift_right(rows, 1);
        if (rows)
            rows--;
        tile = object_find_block_above(o, rows);
        o->x = old_x;
    } else
        tile = TILE_EMPTY;
    return tile;
}

/* Starts a fall if there is no ground at the feet. The player gets a chance to grab a climbable tile first. */
void object_leave_ground(Object *o) {
    if (tile_flags[o->tile].is_ground)
        return;
    switch (o->type) {
    case TYPE_PLAYER:
        if (player.state == PLAYER_WALKING && player.step == 1) {
            object_set_state_and_step(o, PLAYER_IN_AIR, 6);
            break;
        }
        if (player.state == PLAYER_WALKING && player.step == 6) {
            object_set_state_and_step(o, PLAYER_IN_AIR, 23);
            break;
        }
        player_try_climb();
        if (climb_tile == TILE_CLIMB || climb_tile_right == TILE_CLIMB || climb_tile_left == TILE_CLIMB)
            break;
        if (player.state == PLAYER_HANGING)
            break;
        /* From the low posture the fall starts 16 pixels further down. */
        if (OBJECT_STEP(&player).flags & STEP_LOW) {
            player.speed_y = 0;
            player.y += 16;
            player.screen_y += 16;
        }
        if (player_rides_pan) {
            if (player.state == PLAYER_STANDING && player.step == STAND_SLIDE)
                object_set_state_and_step(o, PLAYER_IN_AIR, AIR_SLIDE_JUMP);
            else
                object_set_state_and_step(o, PLAYER_IN_AIR, AIR_PAN_JUMP);
        } else {
            if (player.state == PLAYER_WALKING
                && (player.step == WALK_CRAWL_BACK_START || player.step == WALK_CRAWL_BACK))
                OBJECT_FLAGS(&player)->flip = !OBJECT_FLAGS(&player)->flip;
            if (ABS(player.speed_x) <= 2) {
                player_set_air_speeds(0);
                if (!(OBJECT_STEP(&player).flags & STEP_LOW))
                    object_set_state_and_step(o, PLAYER_IN_AIR, AIR_WALK_OFF);
                else
                    object_set_state_and_step(o, PLAYER_IN_AIR, AIR_CRAWL_OFF);
            } else {
                player_set_air_speeds(1);
                object_set_state_and_step(o, PLAYER_IN_AIR, AIR_RUN_OFF);
            }
        }
        air_frames = 0;
        /* The player has no script. His script_arg set to 1 means that he keeps his x speed when he lands
           (player_update_air). */
        if (on_firm_ground == 0 || push_x != 0)
            player.script_arg = 1;
        else
            player.script_arg = 0;
        break;
    case TYPE_WALKER:
        object_set_state_and_step(o, STATE_IN_AIR, 2);
        script_go_to_label(o, 2, 1);
        break;
    case TYPE_HUNTER:
        object_set_state(o, STATE_IN_AIR);
        if (o->step != 2)
            object_set_step(o, 2);
        else
            object_set_step(o, 10);
        break;
    case TYPE_SMALL_HUNTER:
    case TYPE_WARY_HUNTER:
        object_set_state_and_step(o, STATE_IN_AIR, 2);
        break;
    case TYPE_STONE_CAP:
    case TYPE_STONE_CAP_SENT:
        script_go_to_label(o, 2, 1);
        o->counts[1] = 7;
        o->speed_y = 0;
        break;
    case TYPE_MIMIC_INSECT:
        script_go_to_label(o, 0, 1);
        break;
    case TYPE_WALKING_THROWER:
        /* Forget all open script calls. */
        o->script_depth = -1;
        object_set_state_and_step(o, STATE_IN_AIR, 0);
        script_go_to_label(o, 8, 1);
        o->speed_x = 0;
        o->speed_y = 0;
        break;
    case TYPE_STONE_GUARD_WALKING:
        object_set_state_and_step(o, STATE_IN_AIR, 4);
        script_go_to_label(o, 15, 0);
        break;
    }
    /* own_3E is the player's fall height. The stone caps need the period set above. */
    o->own_3E = 0;
    o->counts[0] = 0;
    if (o->type != TYPE_STONE_CAP && o->type != TYPE_STONE_CAP_SENT)
        o->counts[1] = 0;
}

/* The test alone. object_throw_from_tile throws. */
u8 object_on_throwing_tile(Object *o) {
    u8 would_throw = 0;

    if (o->tile == TILE_THROWS_UP && o->speed_y >= 0) {
        if (o->type == TYPE_PLAYER || type_flags[o->type].is_thrown_by_tile)
            would_throw = 1;
    }
    return would_throw;
}

u8 object_throw_from_tile(Object *o) {
    u8 thrown = 0;
    u8 type;

    if (o->tile == TILE_THROWS_UP && o->speed_y >= 0) {
        type = o->type;
        if (type == TYPE_PLAYER) {
            thrown = 1;
            jump_button_phase = 1;
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
            player_start_jump();
            object_play_sound(SOUND_THROWING_TILE, -1);
            player.speed_y -= 3;
            air_frames = 12;
            fairy_dust_show_at_object(&player);
        } else if (type_flags[o->type].is_thrown_by_tile) {
            object_bounce_on_tile(o);
            thrown = 1;
        }
    }
    return thrown;
}

/* The ground line of the tile at the feet. x may lie outside the tile, in which case the slopes are extended. Without
   ground the result is one pixel further down. */
#define GROUND_IN_CELL(tile, x, y) \
    switch (tile) {                \
    NO_GROUND_CASES:               \
        ground = y + 1;            \
        break;                     \
    SLOPE_CASES(ground, x);        \
    case TILE_CLIMB:               \
        ground = y;                \
        break;                     \
    FLAT_GROUND_CASES:             \
        ground = 0;                \
        break;                     \
    }

/* Keeps a walking object on the ground. speed_y becomes the height difference along this frame's x step. It is measured
   in the tile the object is on and then in the tile it comes to.

   A throwing tile or missing ground ends the walk. The player also takes off when a slope ends in the air while his y
   speed is 3 to 15 either way. */
void object_follow_ground(Object *o) {
    s16 x;
    s16 step_x;
    s16 y;
    s16 ground;
    s16 dy;
    s16 drop;
    u8 tile;
    s16 below_x;
    s16 below_y;

    if (!type_flags[o->type].reads_ground && o->type != TYPE_PLAYER)
        return;
    if (type_flags[o->type].fine_speed_x && o->type != TYPE_PLAYER)
        step_x = speed_to_frame_pixels(o->speed_x);
    else
        step_x = o->speed_x;
    x = o->x + o->offset_x;
    y = o->y + o->offset_y;
    x = step_x + (x & 15);
    y &= 15;
    /* At an edge the player stands on the neighboring tile, so x is the border of that tile. */
    if (o->type == TYPE_PLAYER && player.own_3C != NO_EDGE) {
        if (step_x > 0)
            x = 15;
        else if (step_x < 0)
            x = 0;
        GROUND_IN_CELL(o->tile, x, y)
        y = ground;
    } else {
        GROUND_IN_CELL(o->tile, x, y)
    }
    /* Position after the step */
    dy = ground - y;
    x = step_x + (o->x + o->offset_x);
    y = dy + (o->y + o->offset_y);
    tile = TILE_AT(x, y);
    x &= 15;
    y &= 15;
    switch (tile) {
    NO_GROUND_CASES:
        /* Go down to the ground of the tile below if it is at most 2 pixels away. below_y is negative because it is
           relative to that tile. */
        below_x = (step_x + (o->x + o->offset_x)) & 15;
        below_y = ((dy + (o->y + o->offset_y) + 16) & 15) - 16;
        drop = tile_ground_distance(TILE_AT(step_x + (o->x + o->offset_x), dy + (o->y + o->offset_y) + 16), below_x,
                                    below_y);
        if (drop > 2)
            ground = y;
        else
            ground = y + drop;
        break;
    case TILE_CLIMB:
        ground = y;
        break;
    SLOPE_CASES(ground, x);
    FLAT_GROUND_CASES:
        /* The slope may go on in the tile above. If it does not, the ground is the bottom of that tile (16). */
        switch ((u8)TILE_AT(step_x + (o->x + o->offset_x), dy + (o->y + o->offset_y) - 16)) {
        SLOPE_CASES(ground, x);
        NO_GROUND_CASES:
        case TILE_CLIMB:
            ground = 16;
            break;
        default:
            ground = 0;
            break;
        }
        ground = y - 16 + ground;
        break;
    }
    if (object_throw_from_tile(o))
        return;
    if (o->type == TYPE_PLAYER) {
        if (player.link == -1 && player.state != PLAYER_IN_AIR
            && __builtin_abs(o->speed_y) >= 3 && __builtin_abs(o->speed_y) <= 15
            && !tile_flags[tile].is_ground) {
            /* player_start_jump sets another y speed. */
            dy = o->speed_y;
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
            jump_button_phase = 1;
            player_start_jump();
            o->speed_y = dy;
            return;
        }
        if (player.state == PLAYER_SPECIAL
            && (player.step == MOVE_DIE_SHRINK || player.step == MOVE_DIE_COLLAPSE || player.step == MOVE_DIE))
            return;
    }
    o->speed_y = dy + ground - y;
    object_leave_ground(o);
}

/* The player is not moved here. His distance to the ground becomes his y speed. */
void object_put_on_ground(Object *o) {
    s32 x;
    s32 y;
    s32 cell_y;
    u32 x_in_cell;
    s32 ground;
    s16 *py = &o->y;
    s16 *px;

    y = o->offset_y;
    y += *py;
    cell_y = y & -16;
    px = &o->x;
    x = o->offset_x;
    x += *px;
    x_in_cell = x & 15;

    switch ((s16)CALLED_AS(s32 (*)(s16, s16), tile_at)(x, y)) {
    FIVE_SLOPE_CASES(ground, x_in_cell);
    case TILE_GENTLE_4:
    case SLIPPERY(TILE_GENTLE_4):
        ground = (x_in_cell >> 1) | 8;
        break;
    case TILE_EMPTY:
    case TILE_SLIPPERY_GROUND:
    default:
        ground = 0;
        break;
    }
    if (o->type != TYPE_PLAYER)
        o->y = ground + cell_y - o->offset_y;
    else
        o->speed_y = ground + cell_y - o->offset_y - o->y;
}
