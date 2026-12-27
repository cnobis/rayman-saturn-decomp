/* The light of the firefly in level 4 of the caves is a small picture on NBG3. It follows the player, or his fist in
   flight. It lags behind, because it steers toward the target of four frames ago and changes its speed by only one
   pixel per frame. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "graphics.h"
#include "level.h"
#include "player.h"

#define MAX_SPEED 8

extern s16 firefly_brightness_step;     /* 1 or -1 */
extern s16 firefly_x;                   /* in the level */
extern s16 firefly_y;
extern s16 firefly_speed_x;
extern s16 firefly_speed_y;
extern s16 firefly_screen_x;            /* on the screen */
extern s16 firefly_screen_y;
extern s16 firefly_target_x_history[4]; /* ring buffers */
extern s16 firefly_target_y_history[4];
extern s16 firefly_history_index;       /* the oldest entry */

void firefly_init(void) {
    s16 x;
    s16 y;
    u8 i;

    UNDECLARED(vdp2_nbg3_picture_setup)();
    nbg3_color_offset = -60;
    firefly_brightness_step = -1;
    firefly_x = x = player.x + player.offset_x;
    firefly_y = y = player.y + player.own_5E[0] - 16;
    firefly_speed_x = 0;
    firefly_speed_y = 0;
    firefly_screen_x = x - scroll_camera_x;
    firefly_screen_y = y - scroll_camera_y;
    for (i = 0; i < 4; i++) {
        firefly_target_x_history[i] = firefly_x;
        firefly_target_y_history[i] = firefly_y;
    }
    firefly_history_index = 0;
}

/* The brightness goes back and forth between about -60 and -70, which gives a slight flicker. */
void firefly_update(void) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 old_x;
    s16 old_y;
    s16 dx;
    s16 dy;
    Object *o;

    vdp2_set_color_calc_ratio(LAYER_NBG3, 7);
    vdp2_set_color_offset(1, LAYER_NBG3, nbg3_color_offset, nbg3_color_offset, nbg3_color_offset);
    if (nbg3_color_offset < -70 || nbg3_color_offset > -60)
        firefly_brightness_step = -firefly_brightness_step;
    nbg3_color_offset += firefly_brightness_step;
    o = &level_objects.list[fist_id];
    old_x = firefly_target_x_history[firefly_history_index];
    old_y = firefly_target_y_history[firefly_history_index];
    if (player_fist.flying) {
        firefly_target_x_history[firefly_history_index] = o->x + o->offset_x;
        firefly_target_y_history[firefly_history_index] = o->y + o->offset_y;
    } else {
        object_part_box(&player, 2, &x, &y, &w, &h);
        firefly_target_x_history[firefly_history_index] = player.x + player.offset_x;
        firefly_target_y_history[firefly_history_index] = player.y + player.own_5E[0] - 4;
        /* Replaces the two values above. (w > 1) was probably meant to be (w >> 1). */
        firefly_target_x_history[firefly_history_index] = x + (w > 1);
        firefly_target_y_history[firefly_history_index] = y + (h > 1);
    }
    firefly_history_index = (firefly_history_index + 1) & 3;
    dx = old_x - firefly_x - firefly_speed_x;
    if (dx)
        dx = dx > 0 ? 1 : -1;
    dy = old_y - firefly_y - firefly_speed_y;
    if (dy)
        dy = dy > 0 ? 1 : -1;
    firefly_speed_x += dx;
    if (firefly_speed_x > MAX_SPEED)
        firefly_speed_x = MAX_SPEED;
    if (firefly_speed_x < -MAX_SPEED)
        firefly_speed_x = -MAX_SPEED;
    firefly_speed_y += dy;
    if (firefly_speed_y > MAX_SPEED)
        firefly_speed_y = MAX_SPEED;
    if (firefly_speed_y < -MAX_SPEED)
        firefly_speed_y = -MAX_SPEED;
    firefly_x += firefly_speed_x;
    firefly_y += firefly_speed_y;
    firefly_screen_x = firefly_x - scroll_camera_x;
    if (firefly_screen_x < -150)
        firefly_screen_x = -150;
    if (firefly_screen_x > 440)
        firefly_screen_x = 440;
    firefly_screen_y = firefly_y - scroll_camera_y;
    /* The scroll moves the layer the other way. (260, 264) is roughly the center of the picture within it. */
    layer_select(LAYER_NBG3);
    layer_set_position(0, 0, 0);
    layer_move((260 - firefly_screen_x) * 65536.0, (264 - firefly_screen_y) * 65536.0, 0);
    layer_finish();
}
