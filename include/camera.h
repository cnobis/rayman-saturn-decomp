/* The master CPU moves the camera. The slave CPU scrolls the VDP2 layers after it and keeps separate copies (the
   variables named scroll_). */
#ifndef CAMERA_H
#define CAMERA_H

#include "types.h"

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 224

/* Marker in scroll_dy while the player looks up. camera_follow_player replaces it with a real move. */
#define SCROLL_DY_LOOK_UP 255

extern s16 camera_x;      /* upper left corner of the screen in the level */
extern s16 camera_y;
extern s16 camera_x_max;
extern s16 camera_y_max;
extern s16 camera_prev_x;
extern s16 camera_prev_y;
extern s16 scroll_dx;     /* this frame's move */
extern s16 scroll_dy;

extern s16 camera_follow_speed_x;
extern s16 camera_follow_speed_y;
extern s16 camera_rest_shift_left; /* lead of the camera while the player heads left */
extern s16 camera_rest_shift_right;
extern s16 forced_scroll_x;        /* -1 while the camera follows the player */
extern s16 forced_scroll_y;

/* The camera has to be in this range for a boss fight to lock the arena. */
extern s16 arena_wanted_x_min;
extern s16 arena_wanted_x_max;
extern s16 arena_wanted_y_min;
extern s16 arena_wanted_y_max;

/* Positions in the tables of camera/camera.c. Writing 1 starts a shake. */
extern s16 camera_shake_step;
extern s16 camera_shake_x_step;
extern s16 camera_shake_y_step;

/* Copies for the slave CPU */
extern s16 scroll_world;
extern s16 scroll_with_level;
extern s16 scroll_background;
extern s16 scroll_camera_x;  /* clamped to the map */
extern s16 scroll_camera_y;
extern s16 scroll_last_camera_x;
extern s16 scroll_last_camera_y;
extern s16 scroll_map_width; /* in tiles */
extern s16 scroll_map_height;

/* Up to five bands of the background scroll at different speeds. */
extern s16 background_widths_by_world[7][8]; /* [world][background], in tiles */
extern s16 background_band_counts_by_world[][8];
/* [world - 1][background][band]: the line where the band ends, the divisor of its scroll position, the type of its
   sprites */
extern u16 background_bands[6][8][10][3];
extern s32 background_scroll_x;
extern s32 background_scroll_y;
extern s32 background_shown_y; /* in the frame on the screen */
extern s32 band_scroll_x[5];
/* Before the division (for the sprites of the band) */
extern s32 background_band_scrolls[5];
extern s32 loose_sprite_scroll_y; /* for the loose sprites of a level that scrolls vertically */

/* Scroll signs (see camera/forced_scroll.c) */
extern s16 scroll_marker_count;
extern s16 scroll_marker_ids[100];

extern u8 tile_palette_numbers[1000]; /* palette class from the level's .PLT file */

/* camera/tile_scroll.c */
void background_set_up_columns(void);
void background_set_up_bands(void);
void level_scroll_begin(void);
void slave_scroll_level(void);
void slave_scroll_background(void);

/* camera/camera.c */
void player_limit_frame_move(void);
void camera_apply_scroll(s16 *dx, s16 *dy);

/* camera/forced_scroll.c */
void camera_update_forced_scroll(void);

#endif
