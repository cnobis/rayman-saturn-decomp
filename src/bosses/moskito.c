/* The Moskito and the red Moskito. The red one is the same boss with more hit points and harder lists.

   Both are driven by command lists. moskito_read_commands sets a command up, moskito_update flies until the target is
   reached or the script's wait is over, and that makes the next command due. A hit interrupts the list with LIST_HIT,
   which ends in DO_RESUME_LIST. The red Moskito also changes lists as it loses hit points.

   After the first fight the Moskito and the player make friends. The red one stays on the ground. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "moskito.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

/* start_hit_points tells the two apart. */
enum {
    FIRST_HIT_POINTS = 5,
    RED_HIT_POINTS = 12
};

/* List commands (one byte each). Some take the next byte as an argument. */
enum {
    DO_RESTART_LIST = 2,
    DO_NEXT_LIST = 3,
    DO_FLY_OUT = 4,            /* straight up and off the screen */
    DO_RESUME_LIST = 5,        /* return after a hit */
    DO_WAVE = 6,               /* in no list */
    DO_BRING_ORANGE_FRUIT = 7, /* argument: extra speed */
    DO_BRING_RED_FRUIT = 8,
    DO_RIDE_FRUIT = 9, /* on top of a large fruit (lower than the others). Argument: extra speed */
    DO_COME_DOWN = 10, /* from above the screen to a spot beside the player */
    DO_END_HIT = 11,
    DO_GO_TO_LIST = 12, /* argument: the list. In no list */
    DO_APPROACH = 13,   /* to the same spot from where it is */
    DO_STING = 14,
    DO_GLARE = 15,
    DO_FALL_APART = 16,
    DO_FLY_TO_MIDDLE = 17,
    DO_SHOW_LOW = 18, /* peeks in at the edge as a warning before the charge */
    DO_SHOW_HIGH = 19,
    DO_CHARGE = 20,
    DO_HOLD = 21, /* argument: a factor for the waiting time */
    DO_GIVE_UP = 22,
    DO_CALL_PLAYER = 23, /* the player walks up to it */
    DO_FALL = 24,
    DO_END_FIGHT = 25,
    DO_TURN_TO_PLAYER = 26
};

enum {
    LIST_HIT = 8,
    LIST_DEFEATED = 9
};

/* Steps in state 0. It falls in state 2. */
enum {
    MOSKITO_CHARGES = 4,
    MOSKITO_FALLS_APART = 5,
    MOSKITO_IS_DIZZY = 6,
    MOSKITO_FLIES = 8,
    MOSKITO_RIDES_FRUIT = 9,
    MOSKITO_HAS_RED_FRUIT = 11,
    MOSKITO_HAS_ORANGE_FRUIT = 12,
    MOSKITO_WAVES = 13,        /* the level starts it in this step */
    MOSKITO_IS_STRETCHED = 14, /* about to charge */
    MOSKITO_STINGS = 15,
    MOSKITO_HAS_DROPPED = 16,
    MOSKITO_LIES_DOWN = 19,
    MOSKITO_GLARES = 20,        /* out of the screen */
    MOSKITO_TURNS_TO_SIDE = 21, /* a full turn is MOSKITO_TURNS_TO_FRONT followed by this */
    MOSKITO_TURNS_TO_FRONT = 22
};

enum {
    ANIM_TURN_TO_FRONT = 14,
    ANIM_TURN_TO_SIDE = 15
};

/* The first Moskito uses 0 and 1, the red one 2 to 7. LIST_HIT and LIST_DEFEATED are shared. */
extern u8 *moskito_lists[10];
extern u8 moskito_command;          /* the current one */
extern s16 moskito_last_anim;       /* in the previous frame */
extern u8 moskito_hit_broke_attack; /* DO_END_HIT then sends it off the screen first */
extern u8 moskito_pushed_from_fist; /* dodges only once per approach */

/* The spot it stings from is 48 pixels beside the player and 112 above his middle (on the side it comes from). */
void moskito_place_beside_player(Object *o, s16 *x, s16 *y) {
    s16 player_mid_x = player_box_x + (player_box_w >> 1);
    s16 player_mid_y = player_box_y + (player_box_h >> 1);

    *x = player_mid_x - o->offset_x;
    if (o->flags & OBJ_FLIP)
        *x -= 48;
    else
        *x += 48;
    *y = player_mid_y - 112;
}

u8 moskito_near_player_position(Object *o, u16 w, u16 h) {
    s16 dx;
    s16 dy;

    moskito_place_beside_player(o, &dx, &dy);
    dx -= o->x;
    dx = ABS(dx);
    dy -= o->y;
    dy = ABS(dy);
    if (dx < w && dy < h)
        return 1;
    return 0;
}

/* The camera is locked horizontally, 272 pixels left of the Moskito's start, and keeps 80 pixels of vertical play. */
void moskito_set_arena(Object *o) {
    arena_wanted_x_min = o->start_x + o->offset_x - 272;
    arena_wanted_x_max = arena_wanted_x_min;
    arena_ground_y = object_ground_y(o);
    arena_wanted_y_min = arena_ground_y - 240;
    arena_wanted_y_max = arena_wanted_y_min + 80;
    if (arena_wanted_x_min < 0)
        arena_wanted_x_min = 0;
    if (arena_wanted_x_min > camera_x_max)
        arena_wanted_x_min = camera_x_max;
    if (arena_wanted_x_max < 0)
        arena_wanted_x_max = 0;
    if (arena_wanted_x_max > camera_x_max)
        arena_wanted_x_max = camera_x_max;
    if (arena_wanted_y_min < 0)
        arena_wanted_y_min = 0;
    if (arena_wanted_y_min > camera_y_max)
        arena_wanted_y_min = camera_y_max;
    if (arena_wanted_y_max < 0)
        arena_wanted_y_max = 0;
    if (arena_wanted_y_max > camera_y_max)
        arena_wanted_y_max = camera_y_max;
}

/* The arena closes when the camera is within one frame's scroll of it. own_6B then delays the first command. Returns
   1 when the Moskito may act. */
u8 moskito_arena_ready(Object *o) {
    if (!hit_point_bar_on) {
        hit_point_bar_on = camera_x >= arena_wanted_x_min - scroll_dx && camera_x <= arena_wanted_x_max + scroll_dx
            && camera_y >= arena_wanted_y_min - scroll_dy && camera_y <= arena_wanted_y_max + scroll_dy;
        if (hit_point_bar_on) {
            arena_x_min = arena_wanted_x_min;
            arena_x_max = arena_wanted_x_max;
            arena_y_min = arena_wanted_y_min;
            arena_y_max = arena_wanted_y_max;
        }
    } else if (o->own_6B != 0) {
        o->own_6B--;
    }
    return hit_point_bar_on && o->own_6B == 0;
}

/* Side 0 is the left edge, faces left and returns -1. Side 1 is the right edge, faces right and returns 1. Any other
   value takes the nearer edge and faces inward, and returns the distance from the middle of the arena.
   space_mama_put_on_edge is the same with the flips of sides 0 and 1 swapped. */
s16 moskito_put_on_edge(Object *o, u8 side) {
    s16 result;
    s16 *px;
    u8 offset;
    s16 width;
    s16 edge;
    s16 x;
    s16 left;
    s16 right;

    switch (side) {
    case 0:
        o->x = arena_x_min - o->offset_x;
        result = -1;
        o->flags &= ~OBJ_FLIP;
        break;
    case 1:
        o->x = arena_x_max + SCREEN_WIDTH - o->offset_x;
        result = 1;
        o->flags |= OBJ_FLIP;
        break;
    /* compiles differently without these locals and the second assignment to left */
    default:
        px = &o->x;
        offset = o->offset_x;
        result = offset + *px;
        left = arena_x_min;
        right = arena_x_max;
        width = SCREEN_WIDTH;
        result -= (left + right + SCREEN_WIDTH) / 2;
        if (result > 0) {
            edge = right;
            x = edge - (offset - width);
            *px = x;
            o->flags &= ~OBJ_FLIP;
        } else {
            edge = left - offset;
            x = left = edge;
            *px = x;
            o->flags |= OBJ_FLIP;
        }
    }
    return result;
}

static __inline__ void moskito_steer_straight(Object *o) {
    steer_weight_x = 255;
    steer_weight_y = 255;
    steer_frame_divider = 1;
    object_steer_to_target(o, 1, 255, 255);
}

/* Runs commands until one takes time. Commands that move get a target and label 2 of the script. Commands that play
   a step in place get label 1, whose wait is as long as the animation. */
void moskito_read_commands(Object *o) {
    s16 area_mid;
    u8 list;
    Object *other;
    s16 i;
    /* The old flip, then the length of half a turn. Two variables compile differently. */
    s16 kept;
    s16 flip;

    area_mid = (arena_x_min + arena_x_max + SCREEN_WIDTH) / 2;
    while (boss_command_due) {
        moskito_command = moskito_lists[boss_list_number][boss_list_index++];
        steer_speed_extra = 0;
        switch (moskito_command) {
        case DO_NEXT_LIST:
            boss_list_number++;
            /* falls through, the next list starts at its first command */
        case DO_RESTART_LIST:
            boss_list_index = 0;
            boss_command_due = 1;
            break;

        /* An interrupted attack is skipped: a sting along with the turn before it, a charge along with the waiting at
           the edge. */
        case DO_RESUME_LIST:
            boss_list_number = interrupted_list_number;
            boss_list_index = interrupted_list_index;
            moskito_command = moskito_lists[boss_list_number][boss_list_index];
            if (moskito_command == DO_TURN_TO_PLAYER || moskito_command == DO_STING) {
                while (moskito_command == DO_TURN_TO_PLAYER || moskito_command == DO_STING)
                    moskito_command = moskito_lists[boss_list_number][++boss_list_index];
            } else if (moskito_command == DO_SHOW_LOW || moskito_command == DO_SHOW_HIGH
                       || moskito_command == DO_HOLD) {
                if (moskito_command == DO_HOLD)
                    boss_list_index++;
                moskito_command = moskito_lists[boss_list_number][++boss_list_index];
                while (moskito_command == DO_CHARGE || moskito_command == DO_HOLD) {
                    if (moskito_command == DO_HOLD)
                        boss_list_index++;
                    moskito_command = moskito_lists[boss_list_number][++boss_list_index];
                }
            }
            interrupted_list_number = 255;
            boss_command_due = 1;
            moskito_hit_broke_attack = 0;
            break;

        /* A list that names itself means the one after it. The new list starts in the next frame at the earliest. */
        case DO_GO_TO_LIST:
            list = moskito_lists[boss_list_number][boss_list_index++];
            boss_list_index = 0;
            if (list == boss_list_number)
                boss_list_number++;
            else
                boss_list_number = list;
            boss_command_due = 0;
            break;

        /* After the red Moskito the player's victory move plays before the level ends. */
        case DO_END_FIGHT:
            if (o->start_hit_points == FIRST_HIT_POINTS) {
                level_finish();
                progress_flags[0] |= MOSKITO_DEFEATED;
            } else {
                progress_flags[0] |= RED_MOSKITO_DEFEATED;
                player_target_x = NO_TARGET;
                object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_WORLD_DONE);
                o->script_arg = object_anim_frames_left(&player, 1) + 1;
                level_ending = 1;
            }
            boss_command_due = 0;
            break;

        /* The first Moskito turns into the object that shows it together with the player, and the player's own
           sprite is hidden. */
        case DO_GIVE_UP:
            if (o->start_hit_points == RED_HIT_POINTS) {
                object_set_state_and_step(o, 0, MOSKITO_LIES_DOWN);
            } else {
                other = level_objects.list;
                for (i = 0; i < level_objects.count; other++, i++) {
                    if (other->type == TYPE_MOSKITO_MEETING) {
                        o->sprites = other->sprites;
                        o->anims = other->anims;
                        o->unk_08 = other->unk_08;
                        o->states = other->states;
                        o->state = other->state;
                        o->step = other->step;
                        o->anim = other->anim;
                        o->frame = 0;
                        o->offset_y += 4;
                        o->flags &= ~OBJ_FLIP;
                        player.flags &= ~OBJ_ACTIVE;
                        break;
                    }
                }
            }
            script_go_to_label(o, 1, 1);
            o->script_arg += 128;
            boss_command_due = 0;
            break;

        /* to the middle of the arena (gravity sets the y speed) */
        case DO_FALL:
            if (o->start_hit_points == RED_HIT_POINTS)
                o->offset_y -= 16;
            o->flags &= ~OBJ_FLIP;
            steer_target_x = arena_x_min + SCREEN_WIDTH / 2 - o->offset_x;
            o->x = steer_target_x;
            steer_target_y = arena_ground_y - o->offset_y;
            object_set_state_and_step(o, 2, 1);
            script_go_to_label(o, 2, 1);
            steer_weight_x = 255;
            steer_weight_y = 0;
            steer_frame_divider = 1;
            boss_command_due = 0;
            break;

        case DO_FLY_TO_MIDDLE:
            steer_target_x = arena_x_min + SCREEN_WIDTH / 2 - o->offset_x;
            steer_target_y = arena_ground_y - 230;
            object_set_state_and_step(o, 0, MOSKITO_IS_DIZZY);
            script_go_to_label(o, 2, 1);
            moskito_steer_straight(o);
            boss_command_due = 0;
            break;

        case DO_FALL_APART:
            object_set_state_and_step(o, 0, MOSKITO_FALLS_APART);
            script_go_to_label(o, 1, 1);
            boss_command_due = 0;
            break;

        case DO_WAVE:
            object_set_state_and_step(o, 0, MOSKITO_WAVES);
            script_go_to_label(o, 1, 1);
            boss_command_due = 0;
            break;

        /* Coming from the glare only the second half of the turn is needed. For a full turn the old flip stays for
           the first half, and moskito_update changes it in between. */
        case DO_TURN_TO_PLAYER:
            if (o->state == 0 && o->step == MOSKITO_GLARES) {
                object_face_player(o);
                object_set_state_and_step(o, 0, MOSKITO_TURNS_TO_SIDE);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
            } else {
                kept = OBJECT_FLAGS(o)->flip;
                object_face_player(o);
                if (OBJECT_FLAGS(o)->flip != kept) {
                    OBJECT_FLAGS(o)->flip = kept;
                    object_set_state_and_step(o, 0, MOSKITO_TURNS_TO_SIDE);
                    kept = object_anim_frames_left(o, 1);
                    object_set_state_and_step(o, 0, MOSKITO_TURNS_TO_FRONT);
                    script_go_to_label(o, 1, 1);
                    o->script_arg += kept;
                    boss_command_due = 0;
                }
            }
            break;

        /* The target gets the same parity as the player's x. */
        case DO_CALL_PLAYER:
            player_target_x = arena_x_min + SCREEN_WIDTH / 2 - o->offset_x - 48;
            if (player.x & 1)
                player_target_x |= 1;
            else
                player_target_x &= ~1;
            goto fly_out;

        case DO_END_HIT:
            boss_safe_frames = 0;
            o->layer = 3;
            if (!moskito_hit_broke_attack) {
                boss_command_due = 1;
                break;
            }
            moskito_hit_broke_attack = 0;
            moskito_command = DO_FLY_OUT;
            /* falls through as DO_FLY_OUT */
        case DO_FLY_OUT:
        fly_out:
            steer_target_x = o->x;
            steer_target_y = arena_y_min - 128;
            object_set_state_and_step(o, 0, moskito_command == DO_FLY_OUT ? MOSKITO_FLIES : MOSKITO_IS_DIZZY);
            moskito_steer_straight(o);
            script_go_to_label(o, 2, 1);
            boss_command_due = 0;
            break;

        case DO_GLARE:
            object_set_state_and_step(o, 0, MOSKITO_GLARES);
            script_go_to_label(o, 1, 1);
            boss_command_due = 0;
            break;

        case DO_STING:
            object_set_state_and_step(o, 0, MOSKITO_STINGS);
            script_go_to_label(o, 1, 1);
            boss_command_due = 0;
            break;

        /* Starts above the screen and 48 pixels inside the edge behind it. */
        case DO_COME_DOWN:
            object_face_player(o);
            moskito_put_on_edge(o, !OBJECT_FLAGS(o)->flip);
            o->y = arena_y_min - 128;
            if (o->flags & OBJ_FLIP) {
                o->x -= 48;
                o->flags &= ~OBJ_FLIP;
            } else {
                o->x += 48;
                o->flags |= OBJ_FLIP;
            }
        /* Soft steering: every second frame the speed changes by a sixteenth of the difference. moskito_update keeps
           moving the target with the player. DO_APPROACH begins with a small hop. */
        case DO_APPROACH:
            moskito_pushed_from_fist = 0;
            flip = OBJECT_FLAGS(o)->flip;
            object_face_player(o);
            moskito_place_beside_player(o, &steer_target_x, &steer_target_y);
            object_set_state_and_step(o, 0, MOSKITO_FLIES);
            steer_weight_x = 16;
            steer_weight_y = 16;
            steer_frame_divider = 2;
            object_steer_to_target(o, 1, 255, 255);
            if (moskito_command == DO_APPROACH)
                o->speed_y = -64;
            else
                o->speed_x = 0;
            OBJECT_FLAGS(o)->flip = flip;
            script_go_to_label(o, 2, 1);
            boss_command_due = 0;
            break;

        /* Flies from one edge to the other high above the player. moskito_drop_on_player releases the fruit. */
        case DO_BRING_ORANGE_FRUIT:
            object_set_state_and_step(o, 0, MOSKITO_HAS_ORANGE_FRUIT);
        case DO_BRING_RED_FRUIT:
            if (moskito_command == DO_BRING_RED_FRUIT)
                object_set_state_and_step(o, 0, MOSKITO_HAS_RED_FRUIT);
            if (moskito_put_on_edge(o, 2) > 0) {
                o->flags &= ~OBJ_FLIP;
                o->x += 48;
                steer_target_x = arena_x_min - o->offset_x - 48;
            } else {
                o->flags |= OBJ_FLIP;
                o->x -= 48;
                steer_target_x = arena_x_max + SCREEN_WIDTH - o->offset_x + 48;
            }
            o->y = arena_ground_y - 230;
            steer_target_y = o->y;
            steer_speed_extra = moskito_lists[boss_list_number][boss_list_index++] * 1024;
            moskito_steer_straight(o);
            script_go_to_label(o, 2, 1);
            boss_command_due = 0;
            break;

        case DO_RIDE_FRUIT:
            object_set_state_and_step(o, 0, MOSKITO_RIDES_FRUIT);
            if (moskito_put_on_edge(o, 2) > 0) {
                o->flags &= ~OBJ_FLIP;
                o->x += 80;
                steer_target_x = arena_x_min - o->offset_x - 80;
            } else {
                o->flags |= OBJ_FLIP;
                o->x -= 96;
                steer_target_x = arena_x_max + SCREEN_WIDTH - o->offset_x + 64;
            }
            o->y = arena_ground_y - 180;
            steer_target_y = o->y;
            steer_speed_extra = moskito_lists[boss_list_number][boss_list_index++] * 1024;
            moskito_steer_straight(o);
            script_go_to_label(o, 2, 1);
            boss_command_due = 0;
            break;

        case DO_SHOW_LOW:
        case DO_SHOW_HIGH:
            o->y = arena_ground_y - 72;
            if (moskito_command == DO_SHOW_HIGH)
                o->y -= 48;
            if (moskito_put_on_edge(o, 2) > 0) {
                o->flags &= ~OBJ_FLIP;
                o->x += 68;
                steer_target_x = o->x - 24;
            } else {
                o->flags |= OBJ_FLIP;
                o->x -= 76;
                steer_target_x = o->x + 16;
            }
            object_set_state_and_step(o, 0, MOSKITO_IS_STRETCHED);
            steer_target_y = o->y;
            moskito_steer_straight(o);
            script_go_to_label(o, 2, 1);
            boss_command_due = 0;
            break;

        case DO_HOLD:
            object_set_state_and_step(o, 0, MOSKITO_IS_STRETCHED);
            script_go_to_label(o, 1, 1);
            o->script_arg *= moskito_lists[boss_list_number][boss_list_index++];
            boss_command_due = 0;
            break;

        /* same height but past the far edge */
        case DO_CHARGE:
            if (o->x + o->offset_x > area_mid) {
                o->flags &= ~OBJ_FLIP;
                steer_target_x = arena_x_min - o->offset_x - 56;
            } else {
                o->flags |= OBJ_FLIP;
                steer_target_x = arena_x_max + SCREEN_WIDTH - o->offset_x + 48;
            }
            steer_target_y = o->y;
            object_set_state_and_step(o, 0, MOSKITO_CHARGES);
            script_go_to_label(o, 2, 1);
            moskito_steer_straight(o);
            boss_command_due = 0;
            break;
        }
    }
}

/* Swaps the fruit it carries, which is only part of its sprite, for a free object. An orange one falls straight
   down, a red one keeps the Moskito's x speed. own_3C is how often it still bounces. Returns 0 if no object is free. */
Object *moskito_drop_object(Object *thrower) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *res;
    u8 part; /* where the fruit starts */
    u8 type;
    Object *o;
    s16 n;
    s16 i;

    res = 0;
    switch (thrower->step) {
    case MOSKITO_HAS_ORANGE_FRUIT:
        part = 3;
        type = TYPE_DROPPED_ORANGE_FRUIT;
        break;
    case MOSKITO_HAS_RED_FRUIT:
        part = 3;
        type = TYPE_DROPPED_RED_FRUIT;
        break;
    }
    o = level_objects.list;
    n = level_objects.count;
    for (i = 0; i < n; o++, i++) {
        if (o->type == type && !(o->flags & OBJ_ACTIVE)) {
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_part_box(thrower, part, &x, &y, &w, &h);
            o->x = x - o->offset_x + (w >> 1);
            o->y = y - o->own_5E[0];
            o->start_x = o->x;
            o->start_y = o->y;
            switch (type) {
            case TYPE_DROPPED_ORANGE_FRUIT:
                o->own_3C = 1;
                o->speed_x = 0;
                break;
            case TYPE_DROPPED_RED_FRUIT:
                o->own_3C = 3;
                o->speed_x = thrower->speed_x;
                break;
            }
            o->speed_y = 0;
            o->anim = OBJECT_STEP(o).anim;
            o->frame = 0;
            object_update_screen_pos(o);
            o->counts[0] = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->flags = (thrower->flags & OBJ_FLIP) | (o->flags & ~OBJ_FLIP);
            o->flags2 &= ~OBJ2_SPLASHED;
            res = o;
            break;
        }
    }
    return res;
}

/* The orange fruit is released when the player is within two frames of flight below, the red one up to 120 frames
   ahead. speed_x is in 1/16 pixel. */
void moskito_drop_on_player(Object *o) {
    s16 mid_x;
    s16 left;
    s16 reach; /* signed, so that the zone lies ahead */
    s16 width;
    s16 top;
    s16 height;
    s16 player_mid_x;
    s16 player_mid_y;

    mid_x = o->x + o->offset_x;
    left = mid_x;
    switch (o->step) {
    case MOSKITO_HAS_ORANGE_FRUIT:
        reach = o->speed_x / 8;
        left = mid_x - reach / 2;
        break;
    case MOSKITO_HAS_RED_FRUIT:
        reach = o->speed_x * 120 / 16;
        break;
    }
    width = ABS(reach);
    if (reach < 0)
        left += reach;
    top = o->y + o->offset_y;
    height = arena_y_max - arena_y_min + SCREEN_HEIGHT;
    player_mid_x = player_box_x + (player_box_w >> 1);
    player_mid_y = player_box_y + (player_box_h >> 1);
    if (mid_x >= arena_x_min && mid_x <= arena_x_max + SCREEN_WIDTH && player_mid_x >= left && player_mid_y >= top
        && player_mid_x <= left + width && player_mid_y <= top + height) {
        moskito_drop_object(o);
        object_set_state_and_step(o, 0, MOSKITO_HAS_DROPPED);
        steer_target_y -= 64;
    }
}

/* OBJ_MARKED is set for one frame after a hit. The movement is skipped then and the hit list starts. */
void moskito_update(Object *o) {
    Object *fist;

    if (moskito_arena_ready(o)) {
        if (boss_safe_frames != 0)
            boss_safe_frames--;
        if (!(o->flags & OBJ_MARKED)) {
            if (o->command == COMMAND_WAIT) {
                /* the middle of a turn */
                if (moskito_last_anim == ANIM_TURN_TO_FRONT && o->anim == ANIM_TURN_TO_SIDE)
                    OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                steer_target_x = NO_TARGET;
                steer_target_y = NO_TARGET;
                o->speed_x = 0;
                o->speed_y = 0;
            } else {
                switch (moskito_command) {
                case DO_COME_DOWN:
                case DO_APPROACH:
                    object_face_player(o);
                    moskito_place_beside_player(o, &steer_target_x, &steer_target_y);
                    if (moskito_near_player_position(o, 24, 24))
                        boss_command_due = 1;
                /* With one hit point left it also dodges the fist (5 pixels per frame on both axes). Not in demos. */
                case DO_FLY_OUT:
                    if (o->hit_points <= 1 && player_fist.flying && !moskito_pushed_from_fist && !demo_playing
                        && !demo_state.recording) {
                        moskito_pushed_from_fist = 1;
                        fist = &level_objects.list[fist_id];
                        if (o->y + (o->offset_y + o->own_5E[0]) / 2 > fist->y + (fist->offset_y + fist->own_5E[0]) / 2)
                            o->speed_y += 80;
                        else
                            o->speed_y -= 80;
                        if (o->x + o->offset_x > fist->x + fist->offset_x)
                            o->speed_x += 80;
                        else
                            o->speed_x -= 80;
                    }
                    break;
                }
                object_steer_to_target(o, steer_frame_divider, steer_weight_x, steer_weight_y);
                if (o->state == 0 && (o->step == MOSKITO_HAS_RED_FRUIT || o->step == MOSKITO_HAS_ORANGE_FRUIT))
                    moskito_drop_on_player(o);
            }
            object_at_target(o); /* sets boss_command_due */
        }
        moskito_read_commands(o);
    }
    o->flags &= ~OBJ_MARKED;
    moskito_last_anim = o->anim;
}

/* What it would do next. Commands that only change the list are followed one level deep. DO_RESTART_LIST and
   DO_NEXT_LIST count from the running list, even if that is LIST_HIT. The argument is unused. */
u8 moskito_next_command(Object *o) {
    u8 *next;
    u8 command;

    if (boss_list_number != LIST_HIT)
        next = &moskito_lists[boss_list_number][boss_list_index];
    else
        next = &moskito_lists[interrupted_list_number][interrupted_list_index];
    switch (*next) {
    case DO_RESTART_LIST:
        command = moskito_lists[boss_list_number][0];
        break;
    case DO_NEXT_LIST:
        command = moskito_lists[boss_list_number + 1][0];
        break;
    case DO_RESUME_LIST:
        command = moskito_lists[interrupted_list_number][0];
        break;
    case DO_GO_TO_LIST:
        command = moskito_lists[next[1]][0];
        break;
    default:
        command = *next;
        break;
    }
    return command;
}

/* During LIST_HIT this changes the list to return to. */
void moskito_pick_list(Object *o) {
    u8 *list;
    u8 *index;
    u8 old;

    if (boss_list_number == LIST_HIT) {
        list = &interrupted_list_number;
        index = &interrupted_list_index;
    } else {
        list = &boss_list_number;
        index = &boss_list_index;
    }
    old = *list;
    if (o->start_hit_points != RED_HIT_POINTS)
        return;
    if (o->hit_points > 9)
        *list = 3;
    else if (o->hit_points > 7)
        *list = 5;
    else if (o->hit_points > 4)
        *list = 6;
    else if (o->hit_points != 0)
        *list = 7;
    else {
        *list = LIST_DEFEATED;
        boss_safe_frames = 0;
    }
    if (old != *list)
        *index = 0;
}

/* Always takes one hit point and ignores the fist's strength. boss_safe_frames blocks further hits until DO_END_HIT.
   The Moskito gets faster with every hit. */
void moskito_take_hit(Object *o) {
    if (!boss_safe_frames) {
        player_fist.damage = 1;
        object_take_fist_damage(o);
        boss_safe_frames = 255;
        o->flags |= OBJ_MARKED;
        moskito_pick_list(o);
        switch (moskito_next_command(o)) {
        case DO_BRING_ORANGE_FRUIT:
        case DO_BRING_RED_FRUIT:
        case DO_RIDE_FRUIT:
        case DO_COME_DOWN:
        case DO_SHOW_LOW:
        case DO_SHOW_HIGH:
        case DO_CHARGE:
        case DO_HOLD:
            moskito_hit_broke_attack = 1;
            break;
        }
        if (o->hit_points) {
            steer_speed_scale = 0x4000 + o->start_hit_points * 4096 / (o->hit_points + o->start_hit_points);
            if (boss_list_number != LIST_HIT) {
                interrupted_list_number = boss_list_number;
                interrupted_list_index = boss_list_index;
                boss_list_number = LIST_HIT;
            }
        } else {
            boss_list_number = LIST_DEFEATED;
            steer_speed_scale = 0x4000;
            boss_defeated = 1;
        }
        boss_list_index = 0;
        boss_command_due = 1;
    }
}
