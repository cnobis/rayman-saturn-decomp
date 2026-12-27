/* The juggler is a red figure with a large spiked ball in each hand.

   It opens with lightning from both balls and can then be hit from either side. One or two single flashes follow,
   and after each it is only open on the side it fired from. Then it flies to a new position and starts over. The
   script chains the attacks, and spiked_ball_juggler_update reacts to the resulting steps. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "script.h"
#include "slave_cpu.h"

enum {
    JUGGLER_WAIT = 0,       /* until it notices the player */
    JUGGLER_FIRE_TWICE = 2, /* followed by JUGGLER_OPEN */
    JUGGLER_FIRE_LEFT = 3,  /* left on the screen (JUGGLER_OPEN_LEFT follows) */
    JUGGLER_FIRE_RIGHT = 4,
    JUGGLER_OPEN = 5,      /* can be hit from both sides */
    JUGGLER_OPEN_LEFT = 6, /* only while the player is on its left */
    JUGGLER_OPEN_RIGHT = 7,
    JUGGLER_CHOOSE_SIDE = 8, /* never set */
    JUGGLER_FLY_RIGHT = 9,
    JUGGLER_FLY_LEFT = 10,
    JUGGLER_CHOOSE_SIDE_2 = 11, /* flies toward the player's side */
    JUGGLER_FLY_RIGHT_2 = 12,
    JUGGLER_FLY_LEFT_2 = 13,
    JUGGLER_STOP = 14,
    JUGGLER_RISE = 15,
    JUGGLER_LEAVE = 16 /* defeated, rises off the screen */
};

/* Script labels */
enum {
    LABEL_FIRE_TWICE = 1, /* the start of the fight, and of every cycle after a flight */
    LABEL_FIRE_LEFT = 2,
    LABEL_FIRE_RIGHT = 3,
    LABEL_FLY_RIGHT = 4,
    LABEL_FLY_LEFT = 5,
    LABEL_FLY_RIGHT_2 = 6,
    LABEL_FLY_LEFT_2 = 7,
    LABEL_DEFEATED = 8
};

/* Parts that are the balls. Single flashes always come from BALL_PART. */
#define BALL_PART 14
#define SECOND_BALL_PART 15

/* Directions of lightning_send are 10 degrees apart. These are the first of each quadrant. */
#define UP_RIGHT 0
#define UP_LEFT 9
#define DOWN_LEFT 18
#define DOWN_RIGHT 27

extern s16 spiked_ball_juggler_hits_count; /* single flashes fired (reset after three) */

/* direction_by_slope maps 45 * dx / dy to one of nine directions in the quadrant. If the player's middle is exactly
   at x, y the direction is -1. lightning_send doesn't handle that, and the flash keeps the direction its object had
   last time. */
void lightning_send_at_player(s16 x, s16 y) {
    s16 dx;
    s16 dy;
    s16 slope;
    u8 right;
    u8 down;
    s16 direction;

    dx = player_box_x + (player_box_w >> 1) - x;
    dy = player_box_y + (player_box_h >> 1) - y;
    right = dx > 0;
    down = dy > 0;
    if (!right)
        dx = -dx;
    if (!down)
        dy = -dy;
    if (dx > 200) {
        dx = signed_shift_right(dx, 1);
        dy = signed_shift_right(dy, 1);
    }
    if (dy == 0) {
        if (right)
            direction = DOWN_RIGHT;
        else if (dx != 0)
            direction = UP_LEFT;
        else
            direction = -1;
    } else {
        slope = dx * 45 / dy;
        if (right) {
            if (down) {
                if (slope > 255)
                    direction = DOWN_RIGHT;
                else
                    direction = direction_by_slope[slope] + DOWN_RIGHT;
            } else {
                if (slope > 255)
                    direction = UP_RIGHT;
                else
                    direction = direction_by_slope[slope] + UP_RIGHT;
            }
        } else {
            if (down) {
                if (slope > 255)
                    direction = DOWN_LEFT;
                else
                    direction = direction_by_slope[slope] + DOWN_LEFT;
            } else {
                if (slope > 255)
                    direction = UP_LEFT;
                else
                    direction = direction_by_slope[slope] + UP_LEFT;
            }
        }
    }
    lightning_send(x, y, direction);
}

void spiked_ball_juggler_fire_left(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;

    object_part_box(o, BALL_PART, &x, &y, &w, &h);
    lightning_send_at_player(x + (w >> 1), y + (h >> 1));
}

void spiked_ball_juggler_fire_right(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;

    object_part_box(o, BALL_PART, &x, &y, &w, &h);
    lightning_send_at_player(x + (w >> 1), y + (h >> 1));
}

void spiked_ball_juggler_fire_twice(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;

    object_part_box(o, SECOND_BALL_PART, &x, &y, &w, &h);
    lightning_send_at_player(x + (w >> 1), y + (h >> 1));
    object_part_box(o, BALL_PART, &x, &y, &w, &h);
    lightning_send_at_player(x + (w >> 1), y + (h >> 1));
}

s16 object_player_is_right(Object *o) {
    s16 is_right = player.x + player.offset_x - o->x - o->offset_x > 0;

    return is_right;
}

/* Never called. Limits the camera to the stretch of ground under the object. */
void camera_close_arena(Object *o) {
    s16 x;
    s16 y;
    u8 on_ground;

    x = o->x + o->offset_x;
    y = o->y + o->offset_y + 24;
    on_ground = tile_flags[tile_at(x, y)].is_ground;
    while (on_ground) {
        if (x < 0)
            break;
        x -= 16;
        on_ground = tile_flags[tile_at(x, y)].is_ground;
    }
    arena_wanted_x_min = x - 64;
    if (arena_wanted_x_min < 0)
        arena_wanted_x_min = 0;
    if (arena_wanted_x_min > camera_x_max)
        arena_wanted_x_min = camera_x_max;
    x = o->x + o->offset_x;
    y = o->y + o->offset_y + 24;
    on_ground = tile_flags[tile_at(x, y)].is_ground;
    while (on_ground) {
        if (x > camera_x_max)
            break;
        x += 16;
        on_ground = tile_flags[tile_at(x, y)].is_ground;
    }
    arena_wanted_x_max = x + 32;
    if (arena_wanted_x_max < 0)
        arena_wanted_x_max = 0;
    if (arena_wanted_x_max > camera_x_max)
        arena_wanted_x_max = camera_x_max;
    arena_x_min = arena_wanted_x_min;
    arena_x_max = arena_wanted_x_max;
    camera_rest_shift_right = 64;
    camera_rest_shift_left = -96;
}

/* Never called. */
void camera_open_arena(void) {
    arena_x_min = 0;
    arena_x_max = camera_x_max;
    camera_rest_shift_right = 0;
    camera_rest_shift_left = 0;
}

/* The frame numbers are the ones on which the lightning leaves a ball, or on which the script branches. */
void spiked_ball_juggler_update(Object *o) {
    u8 state = o->state;
    s16 step = o->step;
    s16 dx;
    s16 dy;
    u8 frame_advances = frame_divider[o->states[state][step].timing >> 4] == 0;

    switch (step) {
    case JUGGLER_FIRE_TWICE:
        if (o->frame == 14 && frame_advances)
            spiked_ball_juggler_fire_twice(o);
        break;
    case JUGGLER_OPEN:
        if (o->frame == 22) {
            if (o->hit_points == 0)
                script_go_to_label(o, LABEL_DEFEATED, 1);
            else if (random_up_to(1) == 0)
                script_go_to_label(o, LABEL_FIRE_LEFT, 1);
            else
                script_go_to_label(o, LABEL_FIRE_RIGHT, 1);
        }
        break;
    case JUGGLER_FIRE_LEFT:
    case JUGGLER_FIRE_RIGHT:
        if (o->frame == 19 && frame_advances) {
            spiked_ball_juggler_hits_count++;
            if (step == JUGGLER_FIRE_RIGHT)
                spiked_ball_juggler_fire_right(o);
            if (step == JUGGLER_FIRE_LEFT)
                spiked_ball_juggler_fire_left(o);
        }
        break;
    case JUGGLER_OPEN_LEFT:
    case JUGGLER_OPEN_RIGHT:
        if (o->frame == 20) {
            if (o->hit_points == 0)
                script_go_to_label(o, LABEL_DEFEATED, 1);
            else {
                /* It flies after the first and the third flash. After the second it fires from the other side. */
                switch (spiked_ball_juggler_hits_count) {
                case 1:
                    object_set_step(o, JUGGLER_CHOOSE_SIDE_2);
                    break;
                case 3:
                    object_set_step(o, JUGGLER_CHOOSE_SIDE_2);
                    spiked_ball_juggler_hits_count = 0;
                    break;
                default:
                    if (step == JUGGLER_OPEN_LEFT)
                        script_go_to_label(o, LABEL_FIRE_RIGHT, 1);
                    else
                        script_go_to_label(o, LABEL_FIRE_LEFT, 1);
                }
            }
        }
        break;
    case JUGGLER_CHOOSE_SIDE:
        if (object_player_is_right(o))
            script_go_to_label(o, LABEL_FLY_RIGHT, 1);
        else
            script_go_to_label(o, LABEL_FLY_LEFT, 1);
        break;
    case JUGGLER_CHOOSE_SIDE_2:
        if (object_player_is_right(o))
            script_go_to_label(o, LABEL_FLY_RIGHT_2, 1);
        else
            script_go_to_label(o, LABEL_FLY_LEFT_2, 1);
        break;
    case JUGGLER_FLY_RIGHT:
    case JUGGLER_FLY_LEFT:
    case JUGGLER_FLY_RIGHT_2:
    case JUGGLER_FLY_LEFT_2:
        if (o->command == COMMAND_SPEEDS) {
            switch (step) {
            case JUGGLER_FLY_LEFT:
            case JUGGLER_FLY_LEFT_2:
                o->speed_x = -ABS(o->timer);
                break;
            case JUGGLER_FLY_RIGHT:
            case JUGGLER_FLY_RIGHT_2:
                o->speed_x = ABS(o->timer);
                break;
            }
            o->speed_y = o->link;
        }
        dx = o->offset_x;
        dy = o->offset_y;
        if (object_point_enters_tile(o, dx, dy) && object_probe_turn_mark(o, dx, dy)) {
            switch (step) {
            case JUGGLER_FLY_LEFT:
                o->step = JUGGLER_FLY_RIGHT;
                break;
            case JUGGLER_FLY_RIGHT:
                o->step = JUGGLER_FLY_LEFT;
                break;
            case JUGGLER_FLY_LEFT_2:
                o->step = JUGGLER_FLY_RIGHT_2;
                break;
            case JUGGLER_FLY_RIGHT_2:
                o->step = JUGGLER_FLY_LEFT_2;
                break;
            }
        }
        break;
    case JUGGLER_STOP:
        o->speed_x = 0;
        o->speed_y = 0;
        break;
    case JUGGLER_RISE:
        o->speed_x = 0;
        o->speed_y = o->frame <= 28 ? -4 : -8;
        break;
    case JUGGLER_LEAVE:
        o->speed_y = -8;
        if (OBJECT_ANIM_ENDS(o) && o->y + o->offset_y < camera_y) {
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            level_choose_next(&player);
            level_change_requested = 1;
        }
        break;
    }
}

void spiked_ball_juggler_notice_player(Object *o) {
    if (o->step == JUGGLER_WAIT) {
        spiked_ball_juggler_hits_count = 0;
        o->flags &= ~OBJ_FLIP;
        script_go_to_label(o, LABEL_FIRE_TWICE, 1);
    }
}

void spiked_ball_juggler_take_hit(Object *o) {
    Object *fist;
    s16 player_right;
    s32 x;
    s32 y;
    s16 *screen; /* plain fist->screen_x and screen_y compile differently */

    fist = &level_objects.list[fist_id];
    player_right = object_player_is_right(o);
    if (o->step == JUGGLER_OPEN || (o->step == JUGGLER_OPEN_LEFT && player_right == 0)
        || (o->step == JUGGLER_OPEN_RIGHT && player_right == 1)) {
        o->hit_points--;
        screen = &fist->screen_x;
        x = fist->offset_x;
        x += *screen;
        screen = &fist->screen_y;
        y = fist->offset_y;
        y += *screen;
        sparkle_show_at_object(fist);
        CALLED_AS(s32 (*)(s16, s16), slave_queue_particle_burst)(x, y);
    }
}

/* Returns 1 to throw the player to the right, -1 to the left, and gives him 40 safe frames. */
s16 spiked_ball_juggler_push_side(Object *o) {
    s16 side;

    player.timer = 40;
    side = object_player_is_right(o) ? 1 : -1;
    return side;
}
