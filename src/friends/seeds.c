/* Touching the seed that Tarayzan throws teaches the player to plant. The two TYPE_PLANTED_SEED objects of a level take
   turns as his plant. */
#include "common.h"
#include "effects.h"
#include "friends.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "text.h"

#define SEED_GROWS 38

extern s32 player_seed_started; /* 1 once the current animation has planted its seed */

void tarayzan_update(Object *o) {
    Object *thrown;
    s16 i;
    s16 count;

    object_follow_command(o);
    if (o->state != 0 || o->step != 4)
        return;
    text_screen_requested = 1;
    thrown = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; thrown++, i++) {
        if (thrown->type == TYPE_SEED && !(thrown->flags & OBJ_ACTIVE)) {
            thrown->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_set_state_and_step(thrown, 2, 2);
            thrown->x = o->x + o->offset_x + thrown->offset_x;
            thrown->y = o->y + 50;
            thrown->speed_y = -2;
            thrown->speed_x = 1;
            object_update_screen_pos(thrown);
            object_set_step(o, 3);
            o->speed_y = -8;
            return;
        }
    }
}

/* timer counts the calls since a seed was last picked. One that is not in play gets 10 and is normally picked first. */
Object *planted_seed_pick_next(void) {
    s16 found[2];
    u8 n = 0;
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;
    s16 best;

    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_PLANTED_SEED) {
            found[n++] = o->id;
            if (!(o->flags & OBJ_ACTIVE))
                o->timer = 10;
            else
                o->timer++;
            if (n > 1)
                break;
        }
    }
    best = found[0];
    o = &level_objects.list[best];
    n = 0;
    i = found[0];
    do {
        if (level_objects.list[i].timer > level_objects.list[best].timer) {
            best = i;
            o = &level_objects.list[best];
        }
        n++;
        i = found[n]; /* out of bounds in the last round, but not used */
    } while (n <= 1);
    o->timer = 1;
    return o;
}

/* A plant that still stands elsewhere vanishes in a sparkle. */
void player_start_planted_seed(void) {
    Object *o;

    if (player_seed_started != 1)
        player_seed_started = 0;
    if (player.frame == player.anims[player.anim].frame_count - 1) {
        if (player_seed_started == 0) {
            o = planted_seed_pick_next();
            if (o->flags & OBJ_ACTIVE)
                sparkle_show_at_object(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_set_state_and_step(o, 0, SEED_GROWS);
            o->frame = 0;
            o->anim = o->states[0][SEED_GROWS].anim;
            o->x = player.x + player.offset_x - o->offset_x;
            o->y = player.y + player.offset_y - o->offset_y;
            object_update_screen_pos(o);
            player_seed_started = 1;
        }
    } else
        player_seed_started = 0;
}
