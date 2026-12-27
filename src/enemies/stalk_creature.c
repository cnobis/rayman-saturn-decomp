/* A tall stalk with a red mouth that spits hunters (one at a time or four in a fan). */
#include "common.h"
#include "enemies.h"
#include "script.h"

#define LABEL_WALKED_LONG 2

/* Steps in STATE_AT_REST */
enum {
    STALK_REST = 3,        /* retracted after a throw of four */
    STALK_THROW = 11,
    STALK_THROW_FOUR = 21
};

/* own_6B has two uses. In a throwing step it is a flag that this throw is done, while resting or walking it counts
   frames. A walk lasts at most 254 of them once the player has been noticed (own_3E).

   own_69 is the type thrown last. The two alternate until only one hit point is left, and then both come at once. */
void stalk_creature_update(Object *o) {
    u8 n;
    s16 i;
    s16 speed;

    if (o->command == COMMAND_GO_LEFT)
        o->flags &= ~OBJ_FLIP;
    else if (o->command == COMMAND_GO_RIGHT)
        o->flags |= OBJ_FLIP;
    if (o->state == STATE_AT_REST && o->step == STALK_THROW) {
        if (o->frame > 4 && o->own_6B == 0) {
            o->own_6B++;
            if (++o->own_69 > SENDS_SMALL_HUNTER)
                o->own_69 = SENDS_HUNTER;
            if (o->hit_points != 1) {
                stalk_creature_send_hunter(o, o->own_69, 1, -1);
            } else {
                stalk_creature_send_hunter(o, SENDS_SMALL_HUNTER, 1, -2);
                stalk_creature_send_hunter(o, SENDS_HUNTER, 2, -1);
            }
        } else if (o->frame <= 1)
            o->own_6B = 0;
    } else if (o->state == STATE_AT_REST && o->step == STALK_THROW_FOUR) {
        if (o->frame > 4 && o->own_6B == 0) {
            o->own_6B++;
            /* Speeds -4, -3, 3 and 4. A small hunter comes first on each side */
            speed = -4;
            for (i = 0; (u8)i <= 3; i++) {
                n = (i & 1) + 1;
                stalk_creature_send_hunter(o, 3 - n, speed, -n);
                speed++;
                if (speed == -2)
                    speed = 3;
            }
        } else if (o->frame <= 1)
            o->own_6B = 0;
    } else if (o->state == STATE_AT_REST && o->step == STALK_REST) {
        o->own_6B++;
        if (o->own_69 != 3 && o->own_6B > 252)
            o->own_69 = 3; /* the next throw starts with a hunter */
        o->speed_x = 0;
        o->speed_y = 0;
        if (o->frame > 12)
            o->frame = 3; /* loop */
        else if (o->frame <= 1)
            o->own_6B = 0;
    } else if (o->state == STATE_WALKING) {
        if (o->own_3E)
            o->own_6B++;
        if (o->own_6B > 253)
            script_go_to_label(o, LABEL_WALKED_LONG, 1);
        object_speed_from_step(o);
        object_follow_ground(o);
    }
}
