/* Mr Stone in the levels before the fight.

   TYPE_MR_STONE_WALKING walks to the right ahead of the player and over three drops to a last stretch of ground where
   he turns back and forth. The camera can't get past him. TYPE_MR_STONE_FEET objects along the way set his pace when
   the player comes near them.

   TYPE_MR_STONE_JUMPING walks left, jumps once and stops. TYPE_MR_STONE_SHOOTING stands and fires. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "mr_stone.h"
#include "player.h"

/* fight_phase of the walking one */
enum {
    WALK_WAITS,          /* until the player has passed him */
    WALK_TO_FIRST_DROP,  /* jumps down */
    WALK_TO_SECOND_DROP, /* walks off the edge */
    WALK_TO_THIRD_DROP,  /* waits for the player, then jumps down */
    WALK_BACK_AND_FORTH, /* on the last ground */
    WALK_LEAVES          /* strikes the ground, runs and jumps away */
};

/* fight_phase of the jumping one */
enum {
    JUMP_BEFORE,
    JUMP_LANDED,
    JUMP_STOPPED
};

#define THIRD_DROP_CAMERA_X 5580 /* how far the camera may go while he waits at the third drop */
#define LAST_GROUND_LIMIT_Y 691  /* lower limit of the camera on the last ground */

/* Only while no pace is set below the second drop. 255 afterwards. */
#define WAITED_FRAMES(o) (o)->own_3C

/* The step is the pace minus 1. */
#define WALK_AT_PACE(o) \
    switch (fight_record.walk.pace) { \
    case 2: \
        object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_FASTER); \
        break; \
    case 3: \
        object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_FASTEST); \
        break; \
    case 1: \
    default: \
        object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_SLOW); \
        break; \
    }

/* Map cell 8 pixels below the feet. left is an x without offset_x. */
#define CELL_BELOW(o, left) \
    ((((left) + (o)->offset_x) >> 4) + level_map.w * (((o)->y + (o)->offset_y + 8) >> 4))

#define IS_GROUND(cell) tile_flags[level_map.map[(cell) * 4 + 2]].is_ground

/* x is his middle, y 64 pixels below the top of his body. */
void mr_stone_walking_update(Object *o) {
    s16 x;
    s16 y;
    s16 cell;
    s16 lead;

    x = o->x + o->offset_x;
    y = o->y + o->own_5E[0] + 64;
    if (LEAVES_FRAME(o, o->anims[o->anim].frame_count - 1))
        anim_ends_now = 1;
    else
        anim_ends_now = 0;
    /* He stops and looks up while the player is on top of him. */
    if (fight_phase <= WALK_TO_FIRST_DROP && o->state != MR_STONE_IN_AIR && player_box_x - x >= -16
        && player_box_x - x <= 16 && player_box_y < y - 32) {
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_LOOK_UP);
        o->speed_x = 0;
        o->speed_y = 0;
    }
    if (o->state == MR_STONE_WALKING) {
        if (fight_phase == WALK_WAITS)
            fight_phase = WALK_TO_FIRST_DROP;
        object_speed_from_step(o);
        if (fight_phase <= WALK_TO_THIRD_DROP)
            object_follow_ground(o);
        /* only at the end of a stride */
        if (anim_ends_now && fight_record.walk.pace != o->step + 1)
            WALK_AT_PACE(o);
    }
    /* The right limit of the camera starts at his position and is pushed along by him. */
    if (fight_record.walk.countdown <= 7 && fight_phase != WALK_WAITS && fight_phase != WALK_LEAVES) {
        if (arena_x_max == camera_x_max) {
            arena_x_max = camera_x;
            if (camera_x < x)
                arena_x_max = x;
        } else if (x > arena_x_max) {
            fight_record.walk.pushes_camera = 1;
        }
        if (fight_record.walk.pushes_camera) {
            if (o->state == MR_STONE_WALKING)
                arena_x_max += o->step + 1;
            else
                arena_x_max += o->speed_x;
        }
    } else {
        arena_x_max = camera_x_max;
    }
    switch (fight_phase) {
    case WALK_WAITS:
        if (!tile_flags[o->tile].is_ground)
            lead = 60;
        else
            lead = 40;
        if (!tile_flags[o->tile].is_ground) {
            /* Placed over a drop, he falls once the player has passed and a pace is set. */
            if (player_box_x > x + lead && o->state == MR_STONE_STANDING && fight_record.walk.pace != 0) {
                o->flags |= OBJ_FLIP;
                object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_DROP);
                o->speed_y = 2;
            }
        } else if (o->state == MR_STONE_STANDING && o->step == MR_STONE_REST && player_box_x > x + lead) {
            fight_phase = WALK_TO_FIRST_DROP;
            WALK_AT_PACE(o);
        }
        break;
    case WALK_TO_FIRST_DROP:
        if (o->state != MR_STONE_WALKING)
            break;
        cell = CELL_BELOW(o, o->x);
        if (IS_GROUND(cell))
            break;
        object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_FALL);
        o->counts[1] = 5;
        o->counts[0] = 0;
        o->speed_y = -8;
        o->speed_x = 3;
        break;
    case WALK_TO_SECOND_DROP:
        if (o->state != MR_STONE_WALKING)
            break;
        cell = CELL_BELOW(o, o->x - 8);
        if (IS_GROUND(cell))
            break;
        object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_DROP);
        o->counts[1] = 5;
        o->counts[0] = 0;
        o->speed_y = 0;
        o->speed_x = 0;
        fight_record.walk.countdown = WAITS_FOR_PLAYER;
        break;
    case WALK_TO_THIRD_DROP:
        arena_x_max = arena_x_max >= THIRD_DROP_CAMERA_X ? arena_x_max : THIRD_DROP_CAMERA_X;
        if (player_box_x > x + 32 && fight_record.walk.countdown == WAITS_FOR_PLAYER && player_box_y > y) {
            if (fight_record.walk.pace != -1) {
                WALK_AT_PACE(o);
                fight_record.walk.countdown = 0;
            } else {
                /* Without a pace he sets off slowly after 200 frames. */
                if (WAITED_FRAMES(o) < 200) {
                    WAITED_FRAMES(o)++;
                    if (WAITED_FRAMES(o) == 200) {
                        fight_record.walk.pace = 1;
                        WALK_AT_PACE(o);
                        fight_record.walk.countdown = 0;
                        WAITED_FRAMES(o) = 255;
                    }
                }
                arena_x_max = camera_x;
                if (camera_x < x)
                    arena_x_max = camera_x + MAX(player.speed_x, 1);
            }
        }
        if (anim_ends_now && o->state == MR_STONE_STANDING && o->step == MR_STONE_LOOK_UP)
            WALK_AT_PACE(o);
        if (anim_ends_now && o->state == MR_STONE_STANDING && o->step == MR_STONE_STAND)
            WALK_AT_PACE(o);
        if (o->state != MR_STONE_WALKING)
            break;
        cell = CELL_BELOW(o, o->x - 8);
        if (!IS_GROUND(cell)) {
            o->speed_y = -6;
            o->speed_x = 3;
            object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_FALL);
            o->counts[1] = 5;
            o->counts[0] = 0;
        }
        if (o->state == MR_STONE_IN_AIR)
            break;
        /* Stops when the player is within 16 pixels. */
        if (player_box_x - x < -16 || player_box_x - x > 16)
            break;
        if (player_box_y < y - 32)
            object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_LOOK_UP);
        else
            object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STAND);
        o->speed_x = o->speed_y = 0;
        break;
    case WALK_BACK_AND_FORTH:
        /* Eases the lower limit of the camera up to that of the last ground. */
        if (arena_y_max > fight_record.walk.limit_y)
            arena_y_max--;
        if (anim_ends_now) {
            if (o->state == MR_STONE_IN_AIR && o->step == MR_STONE_LANDED) {
                fight_record.walk.pace = 1;
                WALK_AT_PACE(o);
            } else if (o->state == MR_STONE_STANDING && o->step == MR_STONE_TURN) {
                if (++fight_record.walk.turns <= 2) {
                    fight_record.walk.pace = 1;
                    WALK_AT_PACE(o);
                } else {
                    object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STRIKE);
                    fight_phase = WALK_LEAVES;
                    fight_record.walk.limit_y = camera_y;
                }
            }
        }
        if (o->state == MR_STONE_WALKING) {
            s32 left = o->x; /* compiles differently without the two locals */
            s32 offset_x = o->offset_x;

            cell = (((o->flags & OBJ_FLIP ? left + 16 : left - 16) + offset_x) >> 4)
                + level_map.w * ((o->y + o->offset_y + 8) >> 4);
            if (!IS_GROUND(cell)) {
                o->speed_y = 0;
                o->speed_x = 0;
                ((ObjectFlagsAt *)o)->flip ^= 1;
                object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_TURN);
            }
        }
        /* The player has left him behind. */
        if (ABS(x - (player_box_x + (player_box_w >> 1))) > 250) {
            boss_in_range = 0;
            ((ObjectFlagsAt *)o)->alive = 0;
            ((ObjectFlagsAt *)o)->active = 0;
            fight_phase = WALK_WAITS;
            arena_y_max = camera_y_max;
            arena_x_max = camera_x_max;
        }
        break;
    case WALK_LEAVES:
        /* After the strike the lower limit of the camera moves for 30 frames, which shakes the screen. */
        if (fight_record.walk.countdown < 0) {
            arena_y_max = fight_record.walk.limit_y - frame_divider[5];
            fight_record.walk.countdown++;
        }
        if (anim_ends_now && o->state == MR_STONE_STANDING && o->step == MR_STONE_TURN) {
            fight_record.walk.pace = 3;
            WALK_AT_PACE(o);
        }
        if (o->state == MR_STONE_STANDING && o->step == MR_STONE_STRIKE) {
            if (anim_ends_now) {
                fight_record.walk.pace = 2;
                WALK_AT_PACE(o);
            } else if (LEAVES_FRAME(o, 21)) {
                fight_record.walk.countdown = SHAKE_BEGINS_AT;
            }
        }
        /* He turns around once more at the first edge and jumps off the other one. */
        if (o->state == MR_STONE_WALKING) {
            s32 left = o->x; /* compiles differently without the two locals */
            s32 offset_x = o->offset_x;

            cell = (((o->flags & OBJ_FLIP ? left + 16 : left - 16) + offset_x) >> 4)
                + level_map.w * ((o->y + o->offset_y + 8) >> 4);
            if (!IS_GROUND(cell)) {
                if (fight_record.walk.pace == 3) {
                    object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_FALL);
                    o->speed_y = -2;
                    o->speed_x = 4;
                    o->counts[1] = 255;
                    o->counts[0] = 0;
                    arena_y_max = camera_y_max;
                    arena_x_max = camera_x_max;
                } else {
                    o->speed_y = 0;
                    o->speed_x = 0;
                    ((ObjectFlagsAt *)o)->flip ^= 1;
                    object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_TURN);
                }
            }
        }
        if (ABS(x - (player_box_x + (player_box_w >> 1))) > 400) {
            boss_in_range = 0;
            ((ObjectFlagsAt *)o)->alive = 0;
            ((ObjectFlagsAt *)o)->active = 0;
            fight_phase = WALK_WAITS;
            arena_y_max = camera_y_max;
            arena_x_max = camera_x_max;
        }
        break;
    }
}

/* pace is the hit points of the TYPE_MR_STONE_FEET object that noticed the player. */
void mr_stone_walking_set_pace(s16 pace) {
    fight_record.walk.pace = pace;
}

void mr_stone_walking_land(Object *o) {
    if (o->speed_y <= 1)
        return;
    o->speed_y = 0;
    o->speed_x = 0;
    object_put_on_ground(o);
    switch (fight_phase) {
    case WALK_WAITS:
        object_set_step(o, MR_STONE_LANDED);
        break;
    case WALK_TO_FIRST_DROP:
        WALK_AT_PACE(o);
        o->speed_x = fight_record.walk.pace;
        fight_phase = WALK_TO_SECOND_DROP;
        break;
    case WALK_TO_SECOND_DROP:
        object_set_step(o, MR_STONE_LANDED);
        o->x -= 32;
        fight_phase = WALK_TO_THIRD_DROP;
        fight_record.walk.pace = -1;
        WAITED_FRAMES(o) = 0;
        break;
    case WALK_TO_THIRD_DROP:
        fight_record.walk.countdown++;
        o->counts[1] = 5;
        o->counts[0] = 0;
        o->speed_x = 2;
        object_set_step(o, MR_STONE_LANDED);
        o->speed_x = 0;
        fight_record.walk.limit_y = LAST_GROUND_LIMIT_Y;
        fight_record.walk.turns = 0;
        arena_y_max = camera_y;
        if (arena_y_max < LAST_GROUND_LIMIT_Y)
            arena_y_max = LAST_GROUND_LIMIT_Y;
        fight_phase = WALK_BACK_AND_FORTH;
        o->speed_y = 0;
        break;
    }
}

void mr_stone_jumping_update(Object *o) {
    s16 cell;

    if (LEAVES_FRAME(o, o->anims[o->anim].frame_count - 1))
        anim_ends_now = 1;
    else
        anim_ends_now = 0;
    if (o->state == MR_STONE_WALKING) {
        object_speed_from_step(o);
        object_follow_ground(o);
        if (anim_ends_now && fight_record.walk.pace != o->step + 1)
            WALK_AT_PACE(o);
    }
    switch (fight_phase) {
    case JUMP_BEFORE:
        o->flags &= ~OBJ_FLIP;
        if (o->state != MR_STONE_IN_AIR)
            object_follow_ground(o);
        if (anim_ends_now && o->state == MR_STONE_STANDING) {
            fight_record.walk.pace = 2;
            object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_FASTER);
        }
        if (o->state == MR_STONE_WALKING) {
            cell = CELL_BELOW(o, o->x - 8);
            if (!IS_GROUND(cell)) {
                object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_FALL);
                o->counts[1] = 5;
                o->counts[0] = 0;
                o->speed_y = -8;
                o->speed_x = -2;
            }
        }
        break;
    case JUMP_LANDED:
        if (o->state == MR_STONE_WALKING) {
            cell = CELL_BELOW(o, o->x);
            if (!IS_GROUND(cell)) {
                object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STAND);
                o->speed_y = 0;
                o->speed_x = 0;
                fight_phase = JUMP_STOPPED;
            }
        }
        break;
    }
}

void mr_stone_jumping_land(Object *o) {
    if (o->speed_y > 1) {
        o->speed_y = 0;
        o->speed_x = 0;
        object_follow_ground(o);
        if (fight_phase == JUMP_BEFORE) {
            WALK_AT_PACE(o);
            fight_phase = JUMP_LANDED;
        }
    }
}

void mr_stone_shooting_update(Object *o) {
    o->flags |= OBJ_FLIP;
    if (LEAVES_FRAME(o, o->anims[o->anim].frame_count - 1))
        anim_ends_now = 1;
    else
        anim_ends_now = 0;
    if (o->state == MR_STONE_STANDING) {
        if (o->step == MR_STONE_FIRE && LEAVES_FRAME(o, 44))
            spark_shot_send_pair(o);
        if (anim_ends_now && o->step == MR_STONE_REST)
            object_set_step(o, MR_STONE_FIRE);
    }
}
