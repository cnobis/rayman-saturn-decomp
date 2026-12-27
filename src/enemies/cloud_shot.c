/* Mr Stone's shot, which turns into a rain cloud at the first turn mark it reaches. */
#include "common.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "script.h"

#define RAIN_CLOUD_APPEAR 4

void cloud_shot_update(Object *o) {
    Object *cloud;
    s16 i;
    s16 cell;

    switch (o->command) {
    case COMMAND_GO_LEFT:
        o->flags &= ~OBJ_FLIP;
        /* fall through */
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_RIGHT)
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        o->speed_y = 0;
        cell = ((o->x + o->offset_x) >> 4) + level_map.w * ((o->y + o->offset_y) >> 4);
        if (tile_flags[level_map.map[cell * 4 + 2]].is_turn_mark) {
            cloud = level_objects.list;
            for (i = 0; i < level_objects.count; cloud++, i++) {
                if (cloud->type == TYPE_RAIN_CLOUD && !(cloud->flags & OBJ_ACTIVE)) {
                    cloud->flags &= ~OBJ_FLIP;
                    cloud->speed_y = 0;
                    cloud->speed_x = 0;
                    cloud->x = o->x - 32;
                    cloud->y = o->y - 48;
                    cloud->start_x = cloud->x;
                    cloud->start_y = cloud->y;
                    object_update_screen_pos(cloud);
                    cloud->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                    /* Lifetime: 255 frames, cut to 30 when the player steps on (object_update_as_platform). */
                    cloud->timer = 255;
                    cloud->own_3C = 30;
                    cloud->own_3E = 30;
                    cloud->state = STATE_AT_REST;
                    cloud->step = RAIN_CLOUD_APPEAR;
                    cloud->frame = 0;
                    cloud->script_pos = -1;
                    cloud->script_arg = 0;
                    break;
                }
            }
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        }
        break;
    }
}
