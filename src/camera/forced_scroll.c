/* Scroll signs in the level start and stop the automatic scrolling as the player passes them. */
#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

/* hit_points of a scroll sign */
enum {
    SIGN_RIGHT = 0,    /* one pixel per frame for each sign passed */
    SIGN_LEFT = 1,
    SIGN_UP = 2,       /* one pixel per frame while the player is below the sign */
    SIGN_UP_SLOWLY = 3 /* half as fast, and not before the water has risen for the first time */
};

/* forced_scroll_y */
enum {
    SCROLL_Y_NONE = -1,
    SCROLL_Y_UP = 1,
    SCROLL_Y_UP_SLOWLY = 2
};

/* Far below the level, where the player never passes the sign again */
#define SIGN_DONE_Y 10000

/* Called in every frame of a level that has scroll signs. While forced_scroll_x or forced_scroll_y is not -1, the
   camera does not follow the player on that axis. */
void camera_update_forced_scroll(void) {
    s16 x, y, i;
    Object *sign;

    x = player.x;
    y = player.y;
    forced_scroll_x = 0;
    forced_scroll_y = SCROLL_Y_NONE;
    for (i = 0; i < scroll_marker_count; i++) {
        sign = &level_objects.list[scroll_marker_ids[i]];
        if (sign->type != TYPE_SCROLL_SIGN)
            break;
        switch (sign->hit_points) {
        case SIGN_RIGHT:
            /* Moved back by 200 pixels, the sign still counts as passed when the player turns around. */
            if (x >= sign->x) {
                forced_scroll_x++;
                sign->x = sign->start_x - 200;
            }
            break;
        case SIGN_LEFT:
            if (x >= sign->x) {
                forced_scroll_x--;
                sign->x = sign->start_x - 200;
            }
            break;
        case SIGN_UP:
            /* Two of these cancel out. */
            if (y >= sign->y)
                forced_scroll_y = -forced_scroll_y;
            else
                sign->y = SIGN_DONE_Y;
            break;
        case SIGN_UP_SLOWLY:
            if (water_leader_id == -1
                || (level_objects.list[water_leader_id].hit_points == 0
                    && level_objects.list[water_leader_id].own_3C == 0)) {
                if (y >= sign->y) {
                    if (ABS(forced_scroll_y) == 1)
                        forced_scroll_y = SCROLL_Y_UP_SLOWLY;
                    else
                        forced_scroll_y = -forced_scroll_y;
                } else {
                    sign->y = SIGN_DONE_Y;
                }
                if (water_leader_id != -1 && forced_scroll_y != SCROLL_Y_UP_SLOWLY)
                    level_objects.list[water_leader_id].timer = 2; /* anything but 1 stops the water */
            }
            break;
        }
    }
    /* -1 is taken as the mark for no scrolling, so speeds to the left are stored one lower. */
    if (forced_scroll_x <= 0)
        forced_scroll_x--;
    if (forced_scroll_x > 0)
        scroll_dx = forced_scroll_x;
    else if (forced_scroll_x < -1)
        scroll_dx = forced_scroll_x + 1;
    if (forced_scroll_y == SCROLL_Y_UP) {
        scroll_dy = -1;
    } else {
        if (forced_scroll_y == SCROLL_Y_UP_SLOWLY) {
            if (frame_divider[2])
                scroll_dy = -1;
            else
                scroll_dy = 0;
        }
        /* Two slow signs have cancelled out. */
        if (forced_scroll_y == -SCROLL_Y_UP_SLOWLY)
            forced_scroll_y = SCROLL_Y_NONE;
    }
}
