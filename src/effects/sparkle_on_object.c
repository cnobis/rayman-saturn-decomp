#include "common.h"
#include "effects.h"
#include "game.h"

/* own_3C while the animation runs. Before that it is the delay in frames. */
#define SPARKLE_PLAYS -1

/* Plays the animation once after the delay. Some sparkles spend the delay on layer 0, which is not drawn. */
void sparkle_update(Object *o) {
    if (o->own_3C == SPARKLE_ON_SCREEN) {
        return;
    }
    if (o->own_3C == SPARKLE_PLAYS) {
        if (OBJECT_ANIM_ENDS(o)) {
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        }
    } else if (o->own_3C == 0) {
        o->frame = 0;
        o->own_3C = SPARKLE_PLAYS;
        o->layer = 2;
    } else {
        o->own_3C--;
    }
}
