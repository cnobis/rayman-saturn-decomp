#include "common.h"
#include "enemies.h"
#include "game.h"

/* Steps in STATE_IN_AIR */
enum {
    BALL_FLY = 0,
    BALL_DROP = 1,
    BALL_LONG_DROP = 2,
    BALL_BURST = 3
};

/* Once the ball has the shape of a drop its horizontal speed decays to 1 pixel per frame. water_ball_land starts the
   burst. */
void water_ball_update(Object *o) {
    if (o->speed_y > 2)
        object_set_state_and_step(o, STATE_IN_AIR, BALL_LONG_DROP);
    else if (o->speed_y > 1)
        object_set_state_and_step(o, STATE_IN_AIR, BALL_DROP);
    if (ABS(o->speed_x) > 1 && !(o->state == STATE_IN_AIR && o->step == BALL_FLY)) {
        if (o->flags & OBJ_FLIP)
            o->speed_x--;
        else
            o->speed_x++;
    }
    if (o->state == STATE_IN_AIR && o->step == BALL_BURST) {
        if (OBJECT_ANIM_ENDS(o))
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    }
}
