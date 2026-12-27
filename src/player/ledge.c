/* A ledge is a ground tile in front of the hands with a free cell above it. The player's own column must be free for
   four cells from the hands down, or three if he is small. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "progress.h"

/* x and y are a point in the player's column at the height of the ledge. */
void player_grab_ledge(s16 x, s16 y) {
    s32 above;
    u8 inset;
    s32 side;

    if (player.state == PLAYER_IN_AIR && player.step == AIR_HIT)
        player.timer = 90;
    object_set_state_and_step(&player, PLAYER_HANGING, HANG_GRAB);
    above = UNDECLARED(scale_length)(player.scale, 32);
    inset = 7;
    if (player_abilities[1] & IS_SMALL)
        inset = 3;
    side = player.flags & OBJ_FLIP ? 16 - inset : inset;
    if (player.scale)
        above += 37;
    player.y = (y >> 4 << 4) - above;
    player.x = (x >> 4 << 4) - player.offset_x + (s16)(side - 1);
    player.speed_y = 0;
    player.speed_x = 0;
    player.own_3E = 0;
    player.counts[0] = 0;
    player.counts[1] = 0;
    player.link = -1;
    player_fine_speed_x = 0;
    air_frames = 0;
}

s16 level_cell_is_open(s32 cell) {
    return !tile_flags[level_map.map[cell * 4 + 2]].is_ground;
}

s16 level_cell_is_ground(s32 cell) {
    return tile_flags[level_map.map[cell * 4 + 2]].is_ground;
}

/* At full size the column behind him is tried as well, because his center may already be over the ledge. */
void player_try_ledge(void) {
    s16 x;
    s16 column;
    s16 y;
    s16 dir;
    s32 cell;
    s32 width;
    s32 ahead_above;
    s32 ahead;
    s32 ahead_below;
    s32 ahead_below2;
    s32 below;
    s32 below2;
    s32 below3;

    if (!(player_abilities[0] & CAN_HANG))
        return;
    if (player_abilities[1] & FORCED_WALK)
        return;
    x = player.x + player.offset_x;
    column = x >> 4;
    if (column <= 0)
        return;
    if (column > level_map.w - 2)
        return;
    y = player.y + player.own_5E[0] + 32;
    if (player.scale != 0) {
        scale_set_origin(x, player.y + player.offset_y);
        y = scale_y(player.scale, y);
    }
    dir = player.flags & OBJ_FLIP ? 1 : -1;
    cell = column + (y >> 4) * level_map.w;
    width = level_map.w;
    ahead_above = cell - width + dir;
    if (ahead_above < 0)
        return;
    below = cell + width;
    below2 = below + width;
    below3 = below2 + width;
    ahead = cell + dir;
    ahead_below2 = below2 + dir;
    ahead_below = below + dir;
    if (player.scale != 0)
        below3 = below2;
    if (!level_cell_is_ground(ahead) && !level_cell_is_ground(ahead_below) && !level_cell_is_ground(ahead_below2))
        return;
    if (player.state != PLAYER_IN_AIR)
        return;
    if (air_frames <= 8)
        return;
    if (level_cell_is_open(cell) && level_cell_is_open(below2) && level_cell_is_open(below)
        && level_cell_is_open(ahead_above) && level_cell_is_open(below3) && level_cell_is_ground(ahead)) {
        player_grab_ledge(x, y);
        return;
    }
    if (player.scale != 0)
        return;
    if (column <= 1 && (player.flags & OBJ_FLIP))
        return;
    if (column > level_map.w - 3 && !(player.flags & OBJ_FLIP))
        return;
    if (level_cell_is_open(cell - dir) && level_cell_is_open(below2 - dir) && level_cell_is_open(below - dir)
        && level_cell_is_open(ahead_above - dir) && level_cell_is_open(below3 - dir)
        && level_cell_is_ground(ahead - dir))
        player_grab_ledge(x - dir * 16, y);
}

void player_start_fall(void) {
    if (player_rides_pan) {
        if (player.state == PLAYER_STANDING && player.step == STAND_SLIDE)
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_SLIDE_JUMP);
        else
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_PAN_JUMP);
    } else {
        /* He crawled backward, so he turns to fall the way he moved. */
        if (player.state == PLAYER_WALKING && player.step == WALK_CRAWL_BACK)
            PLAYER_FLAGS->flip = !PLAYER_FLAGS->flip;
        if (player.state == PLAYER_HANGING)
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_TOP);
        else if (ABS(player.speed_x) <= 2)
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_WALK_OFF);
        else
            object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_RUN_OFF);
    }
    air_frames = 0;
    air_move_timer = -1;
    player.counts[0] = 0;
    player.counts[1] = 0;
    player.link = -1;
    jump_button_phase = 0;
    player_fist.charging = 0;
    player_decide_keep_speed();
}
