#include "common.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "player.h"
#include "world_map.h"

#define MIDDLE_X(o) ((o)->screen_x + (o)->offset_x)
#define MIDDLE_Y(o) ((o)->screen_y + (o)->offset_y)

void map_object_update_screen_pos(Object *o) {
    o->screen_x = o->x - camera_x + MAP_LEFT + 8;
    o->screen_y = o->y - camera_y + MAP_TOP;
}

void map_move_camera(s16 dx, s16 dy) {
    camera_y += dy;
    camera_x += dx;
    if (camera_x < arena_x_min) {
        camera_x = arena_x_min;
        camera_follow_speed_x = 0;
    } else if (camera_x > arena_x_max) {
        camera_x = arena_x_max;
        camera_follow_speed_x = 0;
    }
    if (camera_y < arena_y_min) {
        camera_y = arena_y_min;
        camera_follow_speed_y = 0;
    } else if (camera_y > arena_y_max) {
        camera_y = arena_y_max;
        camera_follow_speed_y = 0;
    }
    map_object_update_screen_pos(&player);
}

/* A place is its own neighbor in a direction that leads nowhere. Closed places have no path yet, and the path to an
   opening place grows with map_opening_progress. */
void map_draw_path(s16 from, s16 to, s16 x, s16 y) {
    MapPlace *place;

    if (to == from)
        return;
    place = &map_places[to];
    if (((MapPlaceBits *)&place->flags)->paths_drawn & 1)
        return;
    if ((u8)(place->flags >> 7))
        UNDECLARED(map_path_draw)(x, y, place->x, place->y, 100);
    else if (((MapPlaceBits *)&place->flags)->opening & 1)
        UNDECLARED(map_path_draw)(x, y, place->x, place->y, map_opening_progress);
}

void map_draw_all_paths(void) {
    MapPlace *place;
    s16 i;

    for (i = 0, place = map_places; i < PLACE_COUNT; i++, place++)
        place->flags &= ~PLACE_PATHS_DRAWN;
    for (i = 0, place = map_places; i < PLACE_COUNT; place++, i++) {
        s16 y;
        s16 x = place->x;

        y = place->y;
        if (place->flags & PLACE_OPEN) {
            u8 neighbor = place->neighbors[NEIGHBOR_UP];
            s16 down = y;
            s16 across = x;
            s16 slot = i;

            map_draw_path(slot, neighbor, across, down);
            map_draw_path(slot, place->neighbors[NEIGHBOR_DOWN], across, down);
            map_draw_path(slot, place->neighbors[NEIGHBOR_RIGHT], across, down);
            map_draw_path(slot, place->neighbors[NEIGHBOR_LEFT], across, down);
            place->flags |= PLACE_PATHS_DRAWN;
        }
    }
}

/* Candy Chateau is visible before it opens. */
void map_draw_places(void) {
    Object *o;
    MapPlace *place;
    s16 i;

    for (i = 0, o = map_place_objects, place = map_places; i < PLACE_COUNT; place++, o++, i++) {
        if (((place->flags & PLACE_OPEN) || i == PLACE_CANDY_CHATEAU)
            && MIDDLE_X(o) >= 37 && MIDDLE_X(o) <= 293
            && MIDDLE_Y(o) >= 38 && MIDDLE_Y(o) <= 188)
            UNDECLARED(object_draw_plain)(o);
    }
}

/* o shows fewer cages than are open, and its animation is over */
#define SHOWS_TOO_FEW(STEP) \
    (n > (STEP) - PLACE_SHOWS_1_CAGE + 1 && o->step == (STEP) && OBJECT_ANIM_ENDS(o))

/* The sign of a place counts up to its open cages one animation at a time. */
void map_update_places(void) {
    Object *o;
    MapPlace *place;
    s16 i;
    u8 n;

    if (map_opening_progress <= 99 && frame_divider[2])
        map_opening_progress++;
    for (i = 0, o = map_place_objects, place = map_places; i < PLACE_COUNT; o++, place++, i++) {
        map_object_update_screen_pos(o);
        if ((place->flags & PLACE_OPENING) && map_opening_progress > 98) {
            place->flags = (place->flags & ~PLACE_OPENING) | PLACE_OPEN;
            object_set_step(o, PLACE_SHOWS_OPENING);
        }
        if (i == PLACE_CANDY_CHATEAU && o->step != PLACE_SHOWS_CANDY_CHATEAU && o->step != PLACE_SHOWS_OPENING
            && (place->flags & PLACE_OPEN))
            object_set_step(o, PLACE_SHOWS_CANDY_CHATEAU);
        else if (IS_SAVE_PLACE(i) && o->step != PLACE_SHOWS_SAVE && o->step != PLACE_SHOWS_OPENING
                 && (place->flags & PLACE_OPEN))
            object_set_step(o, PLACE_SHOWS_SAVE);
        else {
            n = place->done_count;
            if (SHOWS_TOO_FEW(PLACE_SHOWS_5_CAGES))
                object_set_step(o, PLACE_SHOWS_6_CAGES);
            else if (SHOWS_TOO_FEW(PLACE_SHOWS_4_CAGES))
                object_set_step(o, PLACE_SHOWS_5_CAGES);
            else if (SHOWS_TOO_FEW(PLACE_SHOWS_3_CAGES))
                object_set_step(o, PLACE_SHOWS_4_CAGES);
            else if (SHOWS_TOO_FEW(PLACE_SHOWS_2_CAGES))
                object_set_step(o, PLACE_SHOWS_3_CAGES);
            else if (SHOWS_TOO_FEW(PLACE_SHOWS_1_CAGE))
                object_set_step(o, PLACE_SHOWS_2_CAGES);
        }
        object_animate(o);
    }
}
