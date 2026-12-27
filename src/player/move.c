/* Tiles stop the player here only while he flies. In all other modes player_check_wall and object_follow_ground have
   already corrected the speed before these functions run. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "world_map.h"

#define EDGE_MARGIN 20 /* least distance of the player's center from the side of the screen */

enum {
    WAY_LEFT,
    WAY_RIGHT,
    WAY_UP,
    WAY_DOWN
};

#define IS_WALL(cell) (tile_flags[map[(cell) * 4 + 2]].is_wall)

/* The flying player is 3 by 3 tiles large. Within three pixels of a tile boundary the three tiles behind it are
   tested. */
s16 player_fly_blocked(s16 way) {
    s16 blocked;
    s16 x;
    s16 y;
    s32 cell;
    u8 *map;

    blocked = 0;
    if (player.flags & OBJ_FLIP)
        x = player.x + 70;
    else
        x = player.x + 58;
    y = player.y + 32;
    switch (way) {
    case WAY_UP:
        if ((s16)(y % 16) > 2)
            break;
        cell = (s16)(x >> 4) + level_map.w * (y >> 4);
        map = level_map.map;
        if (IS_WALL(cell))
            blocked = 1;
        cell++;
        if (IS_WALL(cell))
            blocked = 1;
        cell++;
        if (IS_WALL(cell))
            blocked = 1;
        break;
    case WAY_DOWN:
        if ((s16)(y % 16) <= 12)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 64) >> 4);
        map = level_map.map;
        if (IS_WALL(cell))
            blocked = 1;
        cell++;
        if (IS_WALL(cell))
            blocked = 1;
        cell++;
        if (IS_WALL(cell))
            blocked = 1;
        break;
    case WAY_LEFT:
        if ((s16)(x % 16) > 2)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 16) >> 4) - 1;
        map = level_map.map;
        if (IS_WALL(cell))
            blocked = 1;
        cell += level_map.w;
        if (IS_WALL(cell))
            blocked = 1;
        cell += level_map.w;
        if (IS_WALL(cell))
            blocked = 1;
        break;
    case WAY_RIGHT:
        if ((s16)(x % 16) <= 12)
            break;
        cell = (s16)(x >> 4) + level_map.w * ((y + 16) >> 4) + 3;
        map = level_map.map;
        if (IS_WALL(cell))
            blocked = 1;
        cell += level_map.w;
        if (IS_WALL(cell))
            blocked = 1;
        cell += level_map.w;
        if (IS_WALL(cell))
            blocked = 1;
        break;
    }
    return blocked;
}

/* The arena limits how far up he can go. A platform that lifts him against this limit hurts him. */
void player_move_up(void) {
    s16 margin;

    if (player_mode == MODE_FLYING && player_fly_blocked(WAY_UP))
        player.speed_y = 0;
    if (OBJECT_STEP(&player).flags & STEP_LOW || player.scale)
        margin = 40;
    else
        margin = 25;
    player.y += player.speed_y;
    if (player.y < arena_y_min - 20 - margin) {
        player.y = arena_y_min - 20 - margin;
        player.speed_y = 0;
        if (player.link != -1)
            player_take_hit(player.timer == -1, 0);
    }
    object_update_screen_pos(&player);
    scroll_dy = 0;
}

/* Falling below line 99 of the screen takes the camera along. */
void player_move_down(void) {
    if (player_mode == MODE_FLYING && player_fly_blocked(WAY_DOWN))
        player.speed_y = 0;
    player.y += player.speed_y;
    object_update_screen_pos(&player);
    if (player.state == PLAYER_IN_AIR) {
        if (arena_y_max - camera_y > player.speed_y && player.screen_y > 99)
            scroll_dy = player.speed_y;
        else
            scroll_dy = 0;
    }
}

/* Computes scroll_dx and scroll_dy after the player has moved. forced_scroll_x and forced_scroll_y are -1 unless the
   scroll signs of the level control that axis.

   Vertically the camera covers a quarter of the remaining distance per frame until the player's box is centered at line
   127. In the air and during a shake it moves only if he falls below that line or leaves the top of the screen. A super
   helicopter that has been lifted counts as standing.

   Horizontally he rests left of the center while heading right and right of it while heading left, to show more of what
   is ahead. camera_follow_speed_x is in 1/4 pixel and changes by one per frame. */
void camera_follow_player(void) {
    s16 rest_y;
    s16 limit;
    s16 rest_left;
    s16 rest_right;
    s16 way;
    Object *platform;

    if (player.state == PLAYER_SPECIAL && player.step == MOVE_LEVEL_DONE)
        return;
    if (forced_scroll_y == -1) {
        /* screen_y with his box centered at line 127 */
        rest_y = (player_box_h >> 1) - player.offset_y + 127;
        if ((player.state != PLAYER_IN_AIR || (player.step == AIR_SUPER_HELICOPTER && super_helicopter_was_lifted))
            && !camera_shake_step) {
            if (scroll_dy != SCROLL_DY_LOOK_UP || player_fine_speed_x) {
                way = player.screen_y - rest_y;
                scroll_dy = signed_shift_right(way, 2);
                /* Not faster than he moves, but 3 pixels are always allowed. */
                if (ABS(player.speed_y) <= ABS(scroll_dy)) {
                    limit = ABS(player.speed_y) >= 3 ? ABS(player.speed_y) : 3;
                    if (scroll_dy > 0)
                        scroll_dy = MIN(scroll_dy, limit);
                    else if (scroll_dy < 0)
                        scroll_dy = MAX(scroll_dy, -limit);
                    else if (way > 0)
                        scroll_dy = 1;
                    else if (way < 0)
                        scroll_dy = -1;
                }
            } else if (player.state != PLAYER_WALKING) {
                /* Looking up, until he is 48 pixels below his usual line */
                if (player.screen_y < rest_y + 48)
                    scroll_dy = -4;
                else
                    scroll_dy = 0;
            }
        } else if ((camera_y != arena_y_max && player.screen_y - player.speed_y > rest_y && player.speed_y > 0)
                   || (camera_y != arena_y_min && player.screen_y <= -player.own_5E[0] - 16 && player.speed_y < 0)) {
            if (player.speed_y <= 16)
                scroll_dy = player.speed_y;
            else
                scroll_dy = 0;
        }
    }
    if (forced_scroll_x == -1) {
        /* screen_x at rest by heading */
        rest_right = 112 - player.offset_x - camera_rest_shift_right;
        rest_left = 208 - player.offset_x + camera_rest_shift_left;
        if (player_fine_speed_x > 0 || player.speed_x > 0) {
            way = signed_shift_right(player.screen_x - rest_right, 2);
            if (camera_follow_speed_x > way)
                camera_follow_speed_x--;
            else if (camera_follow_speed_x < way)
                camera_follow_speed_x++;
        } else if (player_fine_speed_x < 0 || player.speed_x < 0) {
            way = signed_shift_right(player.screen_x - rest_left, 2);
            if (camera_follow_speed_x < way)
                camera_follow_speed_x++;
            else if (camera_follow_speed_x > way)
                camera_follow_speed_x--;
        } else if (player.flags & OBJ_FLIP) {
            /* standing still, the facing side counts */
            way = signed_shift_right(player.screen_x - rest_right, 2);
            if (camera_follow_speed_x > way)
                camera_follow_speed_x--;
            else if (camera_follow_speed_x < way)
                camera_follow_speed_x++;
        } else {
            way = signed_shift_right(player.screen_x - rest_left, 2);
            if (camera_follow_speed_x < way)
                camera_follow_speed_x++;
            else if (camera_follow_speed_x > way)
                camera_follow_speed_x--;
        }
        if (on_map_screen && ABS(camera_follow_speed_x) > 4)
            camera_follow_speed_x = camera_follow_speed_x > 0 ? 4 : -4;
        scroll_dx += signed_shift_right(camera_follow_speed_x, 2);
        /* beyond the resting position the camera moves along with him */
        if ((player.screen_x < rest_left && player.speed_x < 0) || (player.screen_x > rest_right && player.speed_x > 0))
            scroll_dx += player.speed_x;
    }
    if (forced_scroll_y == -1 && player.link != -1) {
        platform = &level_objects.list[player.link];
        if (type_flags[platform->type].fine_speed_y)
            scroll_dy += speed_to_frame_pixels(platform->speed_y);
        else
            scroll_dy += platform->speed_y;
        scroll_dy += platform->own_38;
    }
}

void player_move_right(void) {
    s16 limit;

    if (player_mode == MODE_FLYING && player_fly_blocked(WAY_RIGHT)) {
        player.speed_x = 0;
        player_fine_speed_x = 0;
    }
    player.x += player.speed_x;
    limit = camera_x + SCREEN_WIDTH - player.offset_x - EDGE_MARGIN;
    if (player.x > limit) {
        player.x = limit;
        player.speed_x = 0;
        player_fine_speed_x = 0;
        if (player.state != PLAYER_IN_AIR)
            player.speed_y = 0;
    }
    object_update_screen_pos(&player);
}

/* Differs from player_move_right: speed_x stays set at the edge, screen_x is not updated, and there is no limit while
   the screen scrolls by itself. */
void player_move_left(void) {
    s16 limit;

    if (player_mode == MODE_FLYING && player_fly_blocked(WAY_LEFT)) {
        player.speed_x = 0;
        player_fine_speed_x = 0;
    }
    player.x += player.speed_x;
    if (forced_scroll_x == -1) {
        limit = camera_x - (s16)(player.offset_x - EDGE_MARGIN);
        if (player.x < limit) {
            player.x = limit;
            player_fine_speed_x = 0;
            if (player.state != PLAYER_IN_AIR)
                player.speed_y = 0;
        }
    }
}

/* The climbing tiles of the Caves are slippery. He slides even at rest, and climbing up only slows the slide to a pixel
   every eighth frame. */
void player_slip_while_climbing(void) {
    if (current_world == WORLD_CAVES && player.state == PLAYER_CLIMBING) {
        switch (player.step) {
        case CLIMB_STOP:
        case CLIMB_REST:
            player.speed_y = 1;
            break;
        case CLIMB_UP:
            if (frame_divider[8] == 0)
                player.speed_y = 1;
            else
                player.speed_y = 0;
            break;
        case CLIMB_DOWN:
            player.speed_y = 2;
            break;
        }
    }
}

/* Ground at his feet on the way down, or overhead on the way up, takes him off the platform. */
void player_carried_check_tiles(void) {
    u8 rows;
    s16 tile;

    if (tile_flags[object_find_wall(&player, 0)].is_wall)
        player.speed_x = 0;
    rows = OBJECT_STEP(&player).flags & STEP_LOW ? 0 : 2;
    if (player.speed_y > 0) {
        /* at the feet before this frame's movement */
        player.y -= player.speed_y;
        tile = CALLED_AS(s32 (*)(s16, s16), tile_at)(player.x + player.offset_x, player.y + player.offset_y);
        player.y += player.speed_y;
    } else {
        tile = (u8)object_find_block_above(&player, rows);
    }
    if (tile_flags[tile].is_ground) {
        player.y -= player.speed_y;
        if (!tile_flags[player.tile_below].is_ground && player.speed_y < 0) {
            player.y += 4;
            player.speed_y = 0;
        } else {
            object_put_on_ground(&player);
        }
        player.speed_x = 0;
        player.link = -1;
    }
}

/* own_3A and own_38 are the movement of the part he stands on within the platform's animation. */
void player_follow_platform(void) {
    Object *platform = &level_objects.list[player.link];
    s16 dx;
    s16 dy;

    if (type_flags[platform->type].fine_speed_x)
        dx = speed_to_frame_pixels(platform->speed_x);
    else
        dx = platform->speed_x;
    if (type_flags[platform->type].fine_speed_y)
        dy = speed_to_frame_pixels(platform->speed_y);
    else
        dy = platform->speed_y;
    player.speed_x += dx;
    player.speed_x += platform->own_3A;
    player.speed_y = player.speed_y + platform->own_38 + dy;
    player_carried_check_tiles();
    if (!(platform->flags & OBJ_ACTIVE))
        player.link = -1;
}
