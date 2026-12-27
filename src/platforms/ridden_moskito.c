/* This Moskito flies above and to the left of the player. When the camera scrolls by itself it switches to a position
   on the screen that triggers in the level choose. It leaves when the forced scroll ends. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "platforms.h"
#include "player.h"

/* own_6B */
enum {
    FOLLOW_PLAYER,
    FOLLOW_CAMERA,
    FOLLOW_NOTHING /* leaves to the right */
};

/* own_3C and own_3E are the screen position for FOLLOW_CAMERA. While it leaves, own_3C has this value. */
#define LEAVING 500

/* link and timer are the x and y it flies to. */
void ridden_moskito_update(Object *o) {
    s16 max_x;
    s16 max_y;
    s16 speed;

    if (o->hit_points)
        return;
    switch (o->own_6B) {
    case FOLLOW_PLAYER:
        o->link = player.x - 50;
        o->timer = player.y - 80;
        max_x = 1;
        max_y = 1;
        break;
    case FOLLOW_CAMERA:
        if (forced_scroll_x == -1)
            o->own_6B = FOLLOW_NOTHING;
        o->link = camera_x + o->own_3C - 100;
        o->timer = camera_y + o->own_3E - 10;
        max_y = 2;
        max_x = scroll_dx + 1;
        break;
    case FOLLOW_NOTHING:
        o->own_3C = LEAVING;
        o->link = camera_x + 1000;
        max_y = 1;
        max_x = 3;
        o->timer = player.y - 125;
        break;
    }
    if (forced_scroll_x != -1 && o->own_6B != FOLLOW_NOTHING)
        o->own_6B = FOLLOW_CAMERA;
    /* Speeds change by 1 on four frames in five. Assigning max_x and max_y without going through speed compiles
       differently. */
    if (!frame_divider[5])
        return;
    if (o->link > o->x) {
        if (++o->speed_x > max_x) {
            speed = max_x;
            o->speed_x = speed;
        }
        if (o->x + o->speed_x > o->link)
            o->speed_x = max_x - 1;
    } else if (--o->speed_x < -1)
        o->speed_x = -1;
    if (o->timer > o->y + o->speed_y) {
        if (++o->speed_y > max_y) {
            speed = max_y;
            o->speed_y = speed;
        }
    } else if (o->timer < o->y + o->speed_y - max_y) {
        if (--o->speed_y < -max_y)
            o->speed_y = -max_y;
    } else
        o->speed_y = 0;
}

/* Presets 1 to 3 set x, 4 and 5 set y. The triggers are objects of the same type, and their hit_points are the
   preset. */
void ridden_moskito_set_screen_position(s16 preset) {
    if (level_objects.list[ridden_moskito_id].own_3C == LEAVING)
        return;
    switch (preset) {
    case 1:
        level_objects.list[ridden_moskito_id].own_3C = 100;
        break;
    case 2:
        level_objects.list[ridden_moskito_id].own_3C = 0;
        break;
    case 3:
        level_objects.list[ridden_moskito_id].own_3C = -80;
        break;
    case 4:
        level_objects.list[ridden_moskito_id].own_3E = -100;
        break;
    case 5:
        level_objects.list[ridden_moskito_id].own_3E = 0;
        break;
    }
}
