#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"
#include "space_mama.h"

void space_mama_find_companions(void) {
    Object *o;
    s16 i;

    space_mama_front_id = -1;
    washing_machine_id = -1;
    o = level_objects.list;
    for (i = 0; i < level_objects.count; i++, o++) {
        if (o->type == TYPE_SPACE_MAMA_FRONT)
            space_mama_front_id = i;
        else if (o->type == TYPE_WASHING_MACHINE)
            washing_machine_id = i;
    }
}

/* The arena puts her start 220 pixels from the left edge of the screen and the ground 208 to 240 pixels below the
   top. */
void space_mama_set_arena(Object *o) {
    arena_wanted_x_max = o->start_x + o->offset_x - 220;
    arena_wanted_x_min = arena_wanted_x_max;
    arena_ground_y = object_ground_y(o);
    arena_wanted_y_min = arena_ground_y - 240;
    arena_wanted_y_max = arena_wanted_y_min + 32;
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

/* Locks the camera once it is within one frame's scroll of the arena. own_6B delays her for twice as many frames.
   Returns 1 when the fight is on. */
u8 space_mama_arena_ready(Object *o) {
    s16 ready;

    if (hit_point_bar_on == 0) {
        hit_point_bar_on = camera_x >= arena_wanted_x_min - scroll_dx && camera_x <= arena_wanted_x_max + scroll_dx
            && camera_y >= arena_wanted_y_min - scroll_dy && camera_y <= arena_wanted_y_max + scroll_dy;
        if (hit_point_bar_on) {
            arena_x_min = arena_wanted_x_min;
            arena_x_max = arena_wanted_x_max;
            arena_y_min = arena_wanted_y_min;
            arena_y_max = arena_wanted_y_max;
        }
    } else if (o->own_6B != 0 && !frame_divider[2]) {
        o->own_6B--;
    }
    ready = 0;
    if (hit_point_bar_on && o->own_6B == 0)
        ready = 1;
    return ready;
}

/* Side 0 is the left edge and 1 the right edge. She faces inward, and the result is -1 or 1. Any other value takes
   the nearer edge and returns the distance from the middle of the arena. */
s16 space_mama_put_on_edge(Object *o, u8 side) {
    s16 result;
    s16 *place_x;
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
        o->flags |= OBJ_FLIP;
        break;
    case 1:
        o->x = arena_x_max - (o->offset_x - SCREEN_WIDTH);
        result = 1;
        o->flags &= ~OBJ_FLIP;
        break;
    default:
        /* compiles differently without these locals and the second assignment to left */
        place_x = &o->x;
        offset = o->offset_x;
        result = offset + *place_x;
        left = arena_x_min;
        right = arena_x_max;
        width = SCREEN_WIDTH;
        result -= (left + right + SCREEN_WIDTH) / 2;
        if (result > 0) {
            edge = right;
            x = edge - (offset - width);
            *place_x = x;
            o->flags &= ~OBJ_FLIP;
        } else {
            edge = left - offset;
            x = left = edge;
            *place_x = x;
            o->flags |= OBJ_FLIP;
        }
    }
    return result;
}

/* One turn of an ellipse with radii of 100 and 60 pixels. */
void space_mama_circle_step(void) {
    steer_target_x = space_mama_circle_middle_x + sine512(space_mama_circle_angle) * 100 / 512;
    steer_target_y = space_mama_circle_middle_y + cosine512(space_mama_circle_angle) * 60 / 512;
    space_mama_circle_angle += 4;
    if (space_mama_circle_angle > 512)
        space_mama_circle_angle = NO_CIRCLE;
}

/* The two halves are separate objects. Their steps depend on the pot's step and side, and their scripts send them
   different ways. */
void space_pot_break_up(Object *whole) {
    s16 n;
    u8 pass;
    Object *o;
    s16 i;
    u8 first_step;
    u8 second_step;
    u8 swap_labels;
    u8 flags;

    /* 0 for the first half, 2 for the second */
    for (pass = 0; pass <= 2; pass += 2) {
        o = level_objects.list;
        n = level_objects.count;
        for (i = 0; i < n; o++, i++) {
            swap_labels = 0;
            /* The even steps before these set the angle of the pot. */
            switch (whole->step) {
            case 1:
                first_step = 0;
                second_step = 1;
                break;
            case 3:
            case 5:
                if (whole->flags & OBJ_FLIP) {
                    first_step = 4;
                    second_step = 5;
                } else {
                    first_step = 2;
                    second_step = 3;
                }
                break;
            case 7:
                first_step = 6;
                if (whole->flags & OBJ_FLIP)
                    swap_labels = 1;
                second_step = 7;
                break;
            }
            if (o->type == TYPE_SPACE_POT_PIECE) {
                flags = o->flags;
                if (!(flags & OBJ_ACTIVE) && (o->step == first_step || o->step == second_step)) {
                    o->flags = (whole->flags & OBJ_FLIP) | (flags & ~OBJ_FLIP) | (OBJ_ACTIVE | OBJ_ALIVE);
                    o->x = whole->x;
                    o->y = whole->y;
                    object_set_state_and_step(o, 1, pass ? second_step : first_step);
                    object_update_screen_pos(o);
                    script_go_to_label(o, swap_labels ? pass == 0 : pass != 0, 1);
                    break;
                }
            }
        }
    }
    object_show_burst(whole);
    object_play_sound(SOUND_SPACE_POT_SPLITS, whole->id);
    whole->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
}

/* The pots of the pattern break up in 70 frames. */
void space_pot_start_countdowns(void) {
    s16 i;
    s16 j;
    s16 id;
    Object *o;

    for (i = 0; i <= 7; i++) {
        for (j = 0; j <= 7; j++) {
            if ((id = laid_pot_ids[i][j]) != -1) {
                o = &level_objects.list[id];
                o->own_6B = 70;
                laid_pot_ids[i][j] = -1;
            }
        }
    }
}
