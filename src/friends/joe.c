#include "common.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "platforms.h"
#include "player.h"
#include "progress.h"
#include "script.h"
#include "text.h"

/* The ball floats on the waves and sinks under the player by a pixel per frame. timer is the current depth and own_3C
   the one it approaches. */
void joe_ball_update(Object *o) {
    o->y = water_height_at(o->x + o->offset_x - 12) - 43 + o->timer;
    if (player.link == o->id)
        o->own_3C = 13;
    else
        o->own_3C = 0;
    if (o->timer < o->own_3C)
        o->timer++;
    else if (o->timer > o->own_3C)
        o->timer--;
}

/* His text screen comes up once. 100 frames later the level ends and the player has the firefly for the dark cave. */
void joe_update(Object *o) {
    if (joe_triggered != 0) {
        if (o->state == 0 && o->step == 10)
            joe_armed = 1;
        if (o->state == 0 && o->step == 1) {
            if (joe_armed != 0) {
                text_screen_requested = 1;
                joe_armed = 0;
                progress_flags[1] |= JOE_HAS_ASKED;
                o->own_6B = 0;
            }
            if (++o->own_6B > 100) {
                level_finish();
                player_abilities[1] |= HAS_FIREFLY;
            }
        }
    }
    if (current_level == 8) { /* here he appears only once the plug is in */
        if (joe_plug_was_hit != 0) {
            if (o->state == 0 && o->step == 1)
                script_go_to_label(o, 3, 1);
        } else {
            o->flags &= ~OBJ_ALIVE;
        }
    }
}
