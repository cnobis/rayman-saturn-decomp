/* A new life or full health is first shown by an object in the status display and takes effect when that object is
   done. Losing a hit point and the end of a level apply it early. */
#include "common.h"
#include "level.h"
#include "player.h"

/* Both ids are cleared before they are used as an index, so this writes in front of level_objects.list and the display
   object stays. The byte there belongs to the header of the level file and has the bit clear already. */
void player_take_pending_gains(void) {
    if (life_gain_object_id != -1) {
        life_gain_object_id = -1;
        player_add_life();
        level_objects.list[life_gain_object_id].flags &= ~OBJ_ALIVE;
    }
    if (full_health_object_id != -1) {
        full_health_object_id = -1;
        player.hit_points = FULL_HIT_POINTS;
        player_counters.max_hit_points = FULL_HIT_POINTS;
        level_objects.list[full_health_object_id].flags &= ~OBJ_ALIVE;
    }
}
