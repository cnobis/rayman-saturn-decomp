#include "common.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"

/* side in object_side_is_blocked */
enum {
    SIDE_LEFT = 0,
    SIDE_RIGHT = 1,
    SIDE_ABOVE = 2,       /* both upper corners */
    SIDE_ACROSS = 3       /* lower left and upper right corner */
};

#define DRUMSTICK_STRIKE 4 /* the head lands on frame 14 */

#define CELL_TILE(column, row) level_map.map[(level_map.w * (row) + (column)) * 4 + 2]

/* Never called. Tests for walls beside an object ten tiles tall. */
s16 object_side_is_blocked(Object *o, s16 side) {
    s16 blocked = 0;
    s16 y;
    s16 i;
    s32 above_left;
    s32 below_left;
    s32 left;
    s32 right;
    s32 column;

    switch (side) {
    case SIDE_ABOVE:
        above_left = (o->x + o->offset_x - 8) >> 4;
        if (tile_flags[CELL_TILE(above_left, o->y >> 4)].is_wall)
            blocked = 1;
        if (tile_flags[level_map.map[(((o->x + o->offset_x + 7) >> 4) + level_map.w * (o->y >> 4)) * 4 + 2]].is_wall)
            blocked = 1;
        break;
    case SIDE_ACROSS:
        below_left = (o->x + o->offset_x - 8) >> 4;
        if (tile_flags[CELL_TILE(below_left, (o->y + 154) >> 4)].is_wall)
            blocked = 1;
        right = column = (o->x + o->offset_x + 7) >> 4; /* dead store to column */
        if (tile_flags[CELL_TILE(right, o->y >> 4)].is_wall)
            blocked = 1;
        break;
    case SIDE_LEFT:
        y = 6;
        for (i = 0; i <= 9; i++) {
            left = (o->x + o->offset_x - 16) >> 4;
            if (tile_flags[CELL_TILE(left, (o->y + y) >> 4)].is_wall)
                blocked = 1;
            y += 16;
        }
        break;
    case SIDE_RIGHT:
        y = 6;
        for (i = 0; i <= 9; i++) {
            column = (o->x + o->offset_x + 16) >> 4;
            if (tile_flags[CELL_TILE(column, (o->y + y) >> 4)].is_wall)
                blocked = left = right = 1; /* dead stores to left and right */
            y += 16;
        }
        break;
    }
    return blocked;
}

/* dust_show_pair takes its position from the object, so y moves down to the head of the drumstick for the call. */
void drumstick_update(Object *o) {
    object_follow_command(o);
    if (o->step == DRUMSTICK_STRIKE && o->frame == 14 && frame_divider[OBJECT_STEP(o).timing >> 4] == 0
        && o->screen_x > -160 && o->screen_x < 250 && o->screen_y <= 123) {
        o->y += 86;
        dust_show_pair(o);
        o->y -= 86;
    }
}
