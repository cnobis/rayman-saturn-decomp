/* Fish with the same start_x form a column and take turns. A fish may start once the one before it has left the
   screen, or has been visible for NEXT_FISH_AFTER frames. */
#include "common.h"
#include "camera.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "script.h"

enum {
    FISH_DIE = 3,
    FISH_FALL = 9
};

#define LABEL_LEAP 1
#define NEXT_FISH_AFTER 100 /* frames (counted in own_6B) */

/* Also used for the player and everything else that falls in. The splash appears at the object's feet in water,
   otherwise at the last row of the map. */
void object_show_splash(Object *o) {
    s16 i;
    Object *splash;

    for (i = 0; i < splash_count; i++) {
        splash = &level_objects.list[splash_ids[i]];
        if (!(splash->flags & OBJ_ACTIVE)) {
            splash->flags |= OBJ_ALIVE;
            object_enter_play(splash, 0);
            splash->x = o->x + o->offset_x - splash->offset_x;
            if (o->tile == TILE_WATER)
                splash->y = o->y + o->offset_y - splash->offset_y;
            else if (!tile_flags[o->tile].is_ground)
                splash->y = ((level_map_height - 1) << 4) - splash->offset_y;
            else
                splash->y = ((level_map_height - 1) << 4) - (s16)(splash->offset_y - 10);
            object_update_screen_pos(splash);
            object_set_state_and_step(splash, STATE_AT_REST, 0);
            splash->frame = 0;
            o->flags2 |= OBJ2_SPLASHED;
            return;
        }
    }
}

u8 leaping_fish_column_is_free(Object *o) {
    s16 i;
    u8 is_free = 1;
    Object *other = level_objects.list;
    s16 count = level_objects.count;

    for (i = 0; i < count; i++) {
        if (other->type == TYPE_LEAPING_FISH && other->start_x == o->start_x && other->flags & OBJ_ACTIVE
            && other->own_6B <= NEXT_FISH_AFTER - 1) {
            is_free = 0;
            break;
        }
        other++;
    }
    return is_free;
}

/* The next two fish of the group are removed as well if they are at the same height. */
void leaping_fish_remove_companions(Object *o) {
    Object *next;
    s16 i;

    i = group_next[o->id];
    next = &level_objects.list[i];
    if (next->y == o->y) {
        next->y = camera_y + SCREEN_HEIGHT;
        next->flags &= ~OBJ_ACTIVE;
        next->flags &= ~OBJ_ALIVE;
    }
    i = group_next[next->id];
    next = &level_objects.list[i];
    if (next->y == o->y) {
        next->flags &= ~OBJ_ACTIVE;
        next->y = camera_y + SCREEN_HEIGHT;
        next->flags &= ~OBJ_ALIVE;
    }
}

/* A live fish leaves at the top of the screen. A dead one falls back at 6 pixels per frame and leaves at the
   bottom. */
void leaping_fish_update(Object *o) {
    u8 next_due;
    s16 i;
    s16 count;
    Object *other;

    object_follow_command(o);
    next_due = 0;
    if (o->state == STATE_AT_REST) {
        if (o->y + o->offset_y + 20 < camera_y + SCREEN_HEIGHT)
            o->own_6B++;
        if (o->step == FISH_DIE)
            o->speed_y = 0;
        else if (o->step == FISH_FALL) {
            o->speed_y = 6;
            if (o->y + o->own_5E[0] > camera_y + SCREEN_HEIGHT || o->y + o->offset_y + 14 > (level_map.h << 4)) {
                if (o->y + o->offset_y + 14 > (level_map.h << 4))
                    object_show_splash(o);
                o->flags &= ~OBJ_ACTIVE;
                o->own_6B = 0;
                o->y = camera_y + SCREEN_HEIGHT;
                o->flags &= ~OBJ_ALIVE;
                next_due = leaping_fish_column_is_free(o);
            }
        } else if (o->y + o->offset_y < camera_y) {
            o->flags &= ~OBJ_ACTIVE;
            o->y = camera_y + SCREEN_HEIGHT;
            o->flags &= ~OBJ_ALIVE;
            next_due = leaping_fish_column_is_free(o);
        }
    }
    if (o->own_6B == NEXT_FISH_AFTER)
        next_due = leaping_fish_column_is_free(o);
    if (next_due) {
        other = level_objects.list;
        for (i = 0, count = level_objects.count; i < count; other++, i++) {
            if (other->type == TYPE_LEAPING_FISH && other->start_x == o->start_x && !(other->flags & OBJ_ACTIVE)) {
                other->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                other->y = camera_y + SCREEN_HEIGHT;
                other->x = o->start_x;
                if (other->y + other->offset_y > ((level_map.h - 1) << 4)) {
                    other->y = ((level_map.h - 1) << 4) - other->offset_y;
                    object_show_splash(other);
                }
                other->state = o->start_state;
                other->step = o->start_step;
                other->hit_points = o->start_hit_points;
                other->own_6B = 0;
                other->flags |= OBJ_SCRIPT_ON;
                object_update_screen_pos(other);
                script_go_to_label(other, LABEL_LEAP, 1);
                return;
            }
        }
    }
}
