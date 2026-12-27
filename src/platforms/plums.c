/* Plums move the way the player on them is facing. */
#include "common.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

enum {
    PLUM_LEAVES = 9,   /* removed from play */
    PLUM_WAITS = 13,
    PLUM_FLOATS = 14,
    PLUM_CARRIES = 15
};

/* Only TYPE_PLUM_FLOATING stops when the player gets off. */
void plum_carry_player(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    u16 flip;

    flip = OBJECT_FLAGS(o)->flip;
    if (o->state == STATE_AT_REST && o->step == PLUM_WAITS && player.link == o->id)
        object_set_state_and_step(o, STATE_AT_REST, PLUM_CARRIES);
    if (o->state == STATE_AT_REST && o->step == PLUM_CARRIES) {
        if (o->type == TYPE_PLUM_FLOATING && player.link == -1) {
            object_set_step(o, PLUM_WAITS);
            o->speed_x = 0;
        } else if (player.link == o->id) {
            /* object_speed_from_step picks the speed by the flip, so borrow the player's. */
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(&player)->flip;
            object_speed_from_step(o);
            OBJECT_FLAGS(o)->flip = flip;
        }
        if (o->speed_x != 0) {
            object_frame_box(o, &x, &y, &w, &h);
            if (tile_flags[CALLED_AS(s16 (*)(s16, s16), tile_at)(x + (o->speed_x >= 0 ? w : 0), y + 16)].is_ground) {
                object_set_state_and_step(o, STATE_AT_REST, PLUM_WAITS);
                o->speed_x = 0;
            }
        }
    }
}

/* In water a plum floats with its feet 7 pixels below the top of the tile. */
void plum_update(Object *o) {
    if (o->state == STATE_IN_AIR && o->tile == TILE_WATER) {
        object_set_state_and_step(o, STATE_AT_REST, PLUM_FLOATS);
        o->y = ((o->y + o->offset_y) & ~15) - o->offset_y + 7;
    }
    plum_carry_player(o);
    object_strike_other_objects(o, 10);
    if (o->step == PLUM_LEAVES)
        object_leave_play(o);
}
