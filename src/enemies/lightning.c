#include "common.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "sound.h"
#include "sounds.h"

/* dir is numbered as in eyes.c. timer and link are the x and y speed in 1/128 pixel per frame, which adds up to 2
   pixels per frame in every direction. hit_points hands the direction to lightning_update. */
void lightning_send(s16 x, s16 y, s16 dir) {
    Object *o;
    s16 i;
    s16 count;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_LIGHTNING && !(o->flags & OBJ_ACTIVE)) {
            o->flags &= ~OBJ_FLIP;
            switch (dir) {
            case 0: o->timer = 256; o->link = 0; break;
            case 1: o->timer = 252; o->link = -44; break;
            case 2: o->timer = 240; o->link = -87; break;
            case 3: o->timer = 221; o->link = -128; break;
            case 4: o->timer = 196; o->link = -164; break;
            case 5: o->timer = 164; o->link = -196; break;
            case 6: o->timer = 128; o->link = -221; break;
            case 7: o->timer = 87; o->link = -240; break;
            case 8: o->timer = 44; o->link = -252; break;
            case 9: o->timer = -252; o->link = -44; break;
            case 10: o->timer = -240; o->link = -87; break;
            case 11: o->timer = -221; o->link = -128; break;
            case 12: o->timer = -196; o->link = -164; break;
            case 13: o->timer = -164; o->link = -196; break;
            case 14: o->timer = -128; o->link = -221; break;
            case 15: o->timer = -87; o->link = -240; break;
            case 16: o->timer = -44; o->link = -252; break;
            case 17: o->timer = 0; o->link = -256; break;
            case 18: o->timer = -256; o->link = 0; break;
            case 19: o->timer = -252; o->link = 44; break;
            case 20: o->timer = -240; o->link = 87; break;
            case 21: o->timer = -221; o->link = 128; break;
            case 22: o->timer = -196; o->link = 164; break;
            case 23: o->timer = -164; o->link = 196; break;
            case 24: o->timer = -128; o->link = 221; break;
            case 25: o->timer = -87; o->link = 240; break;
            case 26: o->timer = -44; o->link = 252; break;
            case 27: o->timer = 252; o->link = 44; break;
            case 28: o->timer = 240; o->link = 87; break;
            case 29: o->timer = 221; o->link = 128; break;
            case 30: o->timer = 196; o->link = 164; break;
            case 31: o->timer = 164; o->link = 196; break;
            case 32: o->timer = 128; o->link = 221; break;
            case 33: o->timer = 87; o->link = 240; break;
            case 34: o->timer = 44; o->link = 252; break;
            case 35: o->timer = 0; o->link = 256; break;
            }
            o->hit_points = dir;
            o->x = x;
            o->y = y;
            o->start_x = o->timer;
            o->start_y = o->link;
            o->speed_x = 0;
            o->speed_y = 0;
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_play_sound(SOUND_LIGHTNING_SENT, i);
            return;
        }
    }
}
