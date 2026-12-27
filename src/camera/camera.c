#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "player.h"

/* Tables of offsets (255 ends a table). The first one is in 1/128 pixel, so its terminator is 255 * 128. */
extern s16 first_shake_moves[63];
extern s16 second_shake_moves[49];

#define END_OF_SHAKE 255

/* A move of more than 48 pixels in one frame is undone. own_3E is the player's fall height. */
void player_limit_frame_move(void) {
    if (player_prev_state != PLAYER_IN_AIR && player.state == PLAYER_IN_AIR)
        player.own_3E = 0;
    if (ABS(player_prev_x - player.x) > 48 || ABS(player_prev_y - player.y) > 48) {
        player.x = player_prev_x;
        player.y = player_prev_y;
        object_update_screen_pos(&player);
    }
}

s16 camera_first_shake_offset(s16 step) {
    return signed_shift_right(first_shake_moves[step], 7);
}

void camera_run_first_shake(void) {
    s16 dy;

    if (camera_shake_step != 0) {
        dy = camera_first_shake_offset(camera_shake_step);
        camera_shake_step++;
        if (dy == END_OF_SHAKE) {
            dy = 0;
            camera_shake_step = 0;
        }
        camera_y += dy;
    }
}

void camera_run_second_shake_y(void) {
    s16 dy = second_shake_moves[camera_shake_y_step];

    if (dy != END_OF_SHAKE) {
        camera_y += dy;
        camera_shake_y_step++;
    } else {
        camera_shake_y_step = 0;
    }
}

void camera_run_second_shake_x(void) {
    s16 dx = second_shake_moves[camera_shake_x_step];

    if (dx != END_OF_SHAKE) {
        camera_x += dx;
        camera_shake_x_step++;
    } else {
        camera_shake_x_step = 0;
    }
}

/* Moves the camera by *dx and *dy plus the shakes and clamps it to the arena, which is the whole level outside a fight.
   What the clamping takes away is subtracted from *dx and *dy. */
void camera_apply_scroll(s16 *dx, s16 *dy) {
    /* The marker is still there, so nothing has scrolled for it. */
    if (*dy == SCROLL_DY_LOOK_UP)
        *dy = 0;
    if (current_world == WORLD_CANDY_CHATEAU && current_level == 4)
        *dx = 0;
    if (current_world == WORLD_CAVES && current_level == 11)
        *dx = 0;
    if (current_world == WORLD_CAVES && current_level == 3) {
        *dx = 0;
        *dy = 0;
    }
    camera_run_first_shake();
    if (camera_shake_x_step > 0)
        camera_run_second_shake_x();
    if (camera_shake_y_step > 0)
        camera_run_second_shake_y();
    camera_y += *dy;
    camera_x += *dx;
    if (camera_x < arena_x_min) {
        *dx += arena_x_min - camera_x;
        camera_x = arena_x_min;
        camera_follow_speed_x = 0;
    } else if (camera_x > arena_x_max) {
        *dx -= camera_x - arena_x_max;
        camera_x = arena_x_max;
        camera_follow_speed_x = 0;
    }
    if (camera_y < arena_y_min) {
        *dy += arena_y_min - camera_y;
        camera_y = arena_y_min;
        camera_follow_speed_y = 0;
    } else if (camera_y > arena_y_max) {
        *dy -= camera_y - arena_y_max;
        camera_y = arena_y_max;
        camera_follow_speed_y = 0;
    }
    object_update_screen_pos(&player);
}
