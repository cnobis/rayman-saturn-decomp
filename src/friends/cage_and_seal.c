/* Each place on the map has six cages. After a cage opens, the seal shows one more piece, and the player is held until
   it is done. */
#include "common.h"
#include "camera.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "sound.h"
#include "world_map.h"

#define CAGES_OF_PLACE 6

/* One step per cage and one for the end. A range test in place of the six comparisons compiles differently. */
#define SEAL_FIRST_STEP 32
#define SEAL_OVER 38
#define SEAL_RUNS(step) \
    ((step) == 32 || (step) == 33 || (step) == 34 || (step) == 35 || (step) == 36 || (step) == 37)

#define SEAL_FRAME_SOUND_1 41
#define SEAL_FRAME_SOUND_2 64

extern s16 seal_has_begun;

void cage_opened_update(Object *o) {
    o->speed_x = 0;
    o->speed_y = -8;
}

/* In step 7 the open cage takes off, and the rest of it goes to layer 5. */
void cage_update(Object *o) {
    if (o->state == 0 && o->step == 7 && o->frame == 0 && frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
        o->layer = 5;
        cage_opened_send_up(o);
    }
}

void seal_update(Object *o) {
    u8 step = o->step;

    if (SEAL_RUNS(step)) {
        if (o->frame == SEAL_FRAME_SOUND_1)
            object_play_sound(SOUND_SEAL_1, o->id);
        else if (o->frame == SEAL_FRAME_SOUND_2)
            object_play_sound(SOUND_SEAL_2, o->id);
    } else if (step == SEAL_OVER)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
}

/* Replaces player_update while player_override is 1. */
void seal_run_while_held(void) {
    Object *o;
    s16 i;
    u8 step;

    o = &level_objects.list[active_ids[0]];
    for (i = 0; i < active_count; i++, o = &level_objects.list[active_ids[i]]) {
        if (o->type == TYPE_SEAL) {
            if (seal_has_begun == 0) {
                UNDECLARED(sound_mute_held)();
                seal_has_begun = 1;
            }
            object_animate(o);
            step = o->step;
            if (SEAL_RUNS(step)) {
                if (o->frame == SEAL_FRAME_SOUND_1)
                    object_play_sound(SOUND_SEAL_1, o->id);
                else if (o->frame == SEAL_FRAME_SOUND_2)
                    object_play_sound(SOUND_SEAL_2, o->id);
            } else if (step == SEAL_OVER) {
                player_override = 0;
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                seal_has_begun = 0;
                object_play_sound(SOUND_SEAL_ENDS, -1);
            }
        }
    }
}

/* fist_check_hits calls this when a cage opens. done_count is still the number before this cage. */
void seal_show(void) {
    Object *seal;
    s16 count;
    s16 i;

    i = 0;
    seal = level_objects.list;
    count = level_objects.count;
    for (; i < count; seal++, i++) {
        if (seal->type == TYPE_SEAL && !(seal->flags & OBJ_ACTIVE)) {
            seal->start_x = seal->x = scroll_camera_x - (seal->offset_x - 160);
            seal->start_y = seal->y = scroll_camera_y - seal->offset_y;
            seal->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            seal->flags &= ~OBJ_SCRIPT_ON;
            object_set_step(seal, map_places[current_map_place].done_count + SEAL_FIRST_STEP);
            if (map_places[current_map_place].done_count == CAGES_OF_PLACE)
                map_places[current_map_place].done_count = CAGES_OF_PLACE - 1;
            map_places[current_map_place].done_count++;
            player_override = 1;
            scroll_dx = 0;
            scroll_dy = 0;
            return;
        }
    }
}
