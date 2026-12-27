/* The dark double that repeats the player's moves with a delay of 100 frames. player_record is a ring buffer of 101
   rows (filled by player_record_frame). A second object plays back the fist. */
#include "common.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "player_steps.h"

/* Step and animation for its exit. The player himself never uses this step. */
#define ECHO_LEAVE 54
#define ECHO_LEAVE_ANIM 107

#define LAYER_HIDDEN 0
#define LAYER_SHOWN 4

/* Hidden until the ring buffer has filled up. It leaves when the level ends or the player dies, except by a plunge,
   and plays its exit animation if it is within 32 pixels of the ground. */
void player_echo_repeat(Object *o) {
    PlayerFrame *row;
    Object *fist_echo;

    if (o->state == STATE_AT_REST && o->step == ECHO_LEAVE) {
        if (OBJECT_ANIM_ENDS(o))
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        else if (o->frame == 0)
            sparkle_show_at_object(o);
        object_animate(o);
        return;
    }
    if ((player.state == PLAYER_SPECIAL && player.step == MOVE_LEVEL_DONE)
        || (player_mode == MODE_DYING && !(player.state == PLAYER_IN_AIR && player.step == AIR_PLUNGE))) {
        if (object_ground_y(o) - o->offset_y - o->y <= 32) {
            o->y = object_ground_y(o) - o->offset_y;
            object_set_state_and_step(o, STATE_AT_REST, ECHO_LEAVE);
            o->anim = ECHO_LEAVE_ANIM;
            o->frame = 0;
        } else
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        o->speed_x = 0;
        o->speed_y = 0;
        sparkle_show_at_object(o);
        fist_echo = &level_objects.list[fist_echo_id];
        fist_echo->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        return;
    }
    if (player_record_full) {
        if (player_replay_pos == player_record_index - 1) {
            /* Caught up with the recording */
            fist_echo = &level_objects.list[fist_echo_id];
            OBJECT_FLAGS(o)->alive = 0;
            OBJECT_FLAGS(fist_echo)->alive = 0;
            sparkle_show_at_object(o);
            if (fist_echo->flags & OBJ_ACTIVE)
                sparkle_show_at_object(fist_echo);
            return;
        }
        row = &player_record[player_replay_pos];
        o->x = row->x;
        o->y = row->y;
        o->state = row->state;
        o->step = row->step;
        o->anim = row->anim;
        o->frame = row->frame;
        OBJECT_FLAGS(o)->flip = row->flip;
        o->scale = row->scale;
        o->speed_x = 0;
        o->speed_y = 0;
        if (o->layer == LAYER_HIDDEN)
            sparkle_show_at_object(o);
        o->layer = LAYER_SHOWN;
        fist_echo = &level_objects.list[fist_echo_id];
        if (row->fist_flying) {
            fist_echo->flags |= OBJ_ALIVE;
            fist_echo->layer = LAYER_SHOWN;
            fist_echo->x = row->fist_x;
            fist_echo->y = row->fist_y;
            fist_echo->anim = row->fist_anim;
            fist_echo->frame = row->fist_frame;
            OBJECT_FLAGS(fist_echo)->flip = row->fist_flip;
            fist_echo->speed_x = 0;
            fist_echo->speed_y = 0;
        } else
            fist_echo->flags &= ~OBJ_ALIVE;
        if (++player_replay_pos > 100)
            player_replay_pos = 0;
    } else {
        o->layer = LAYER_HIDDEN;
        level_objects.list[fist_echo_id].flags &= ~OBJ_ALIVE;
    }
}
