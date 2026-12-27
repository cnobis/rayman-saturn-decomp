#include "common.h"
#include "enemies.h"
#include "script.h"

/* Only the movement. Its lifetime runs in object_update_as_platform. */
void rain_cloud_update(Object *o) {
    switch (o->command) {
    case COMMAND_GO_UP:
        o->speed_y = -1;
        break;
    case COMMAND_WAIT:
        o->speed_y = 0;
        break;
    }
}

/* timer and link are the speeds in 1/128 pixel per frame (lightning_send). The fractions accumulate in start_x and
   start_y. */
void lightning_update(Object *o) {
    o->start_x += o->timer;
    while (ABS(o->start_x) > 127) {
        if (o->timer > 0) {
            o->x++;
            o->start_x -= 128;
        } else {
            o->x--;
            o->start_x += 128;
        }
    }
    o->start_y += o->link;
    while (ABS(o->start_y) > 127) {
        if (o->link > 0) {
            o->y++;
            o->start_y -= 128;
        } else {
            o->y--;
            o->start_y += 128;
        }
    }
    object_update_screen_pos(o);
    o->frame = o->hit_points - 1;
}
