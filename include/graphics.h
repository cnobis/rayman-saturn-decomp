#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "camera.h"
#include "draw_command.h"
#include "lib/sega_vdp.h"
#include "object.h"
#include "types.h"

/* NBG0 shows the tiles of a level, NBG1 its background. NBG3 is only used for the light of the firefly. */
#define LEVEL_LAYERS (LAYER_SPRITES | LAYER_NBG1 | LAYER_NBG0)

/* Enough to turn any color black */
#define OFFSET_TO_BLACK (-256)

/* 16 by 16 pixels in 15-bit color */
#define TILE_BYTES 512

extern s32 vdp1_memory_address;
extern s32 vdp1_command_cursor; /* the next free command */
/* Set while the second command list is at the end of VDP1 memory (see graphics/draw_lists.c) */
extern s8 draw_list_second_far;
extern s32 frame_buffer_address; /* 512 halfwords per line */
extern u16 *vdp1_tv_mode_register;
extern u16 *vdp1_frame_change_register;

/* The VDP1 draws into one frame buffer while the other is displayed. */
#define FRAME_CHANGE_EACH_VBLANK 0 /* swap at every vblank */
#define FRAME_CHANGE_ONCE 3        /* swap at the next vblank only */
#define FRAME_CLEAR_IN_VBLANK 8    /* for the TV mode register: erase during vblank */

extern u8 fade_running;
extern s8 fade_to_black;
extern s16 fade_frames_left;
extern u8 fade_held; /* the count runs on, but the colors stay */

/* Current color offset of the sprites and the two layers of the level */
extern s16 color_offset_red;
extern s16 color_offset_green;
extern s16 color_offset_blue;
extern s16 nbg3_color_offset; /* one value for red, green and blue */

extern s16 nbg0_scroll_x;
extern s16 nbg0_scroll_y;
extern LayerSettings nbg3_settings;
extern s16 usual_cycle_patterns[8]; /* VRAM accesses of the VDP2 while NBG3 is off */
extern s16 wave_first_line;         /* the screen waves below this line (-1000 for none) */
extern s16 lava_screen_y;

/* The cymbals. Half of each pair is drawn in front of the player. */
extern u8 split_object_count;
extern s16 split_object_ids[11];

/* Animation of the shared gouraud table in graphics/background_sprites.c */
extern s16 gouraud_gray_index;
extern s16 gouraud_gray_change; /* 1 or -1 */
extern s16 gouraud_gray_frames; /* since the last step */

extern s16 status_sprites_id;       /* object with the digits and symbols */
extern Object status_digits_object; /* digits of the menus and the countdown */

extern s16 new_world_loaded;
extern s16 ending_picture_layer; /* 0 for NBG0, 1 for NBG1 */

/* Sprite palettes that are part of the program */
extern u16 world1_sprite_colors[256];
extern u16 world1_sprite_colors_2[256];
extern u16 world1_sprite_colors_3[256];
extern u16 world1_level16_sprite_colors[256];
extern u16 world2_sprite_colors[256];
extern u16 world2_sprite_colors_2[256];
extern u16 world3_sprite_colors[256];
extern u16 world4_sprite_colors[256];
extern u16 world4_sprite_colors_2[256];
extern u16 world4_level4_11_sprite_colors[256];
extern u16 world5_sprite_colors[256];
extern u16 world5_sprite_colors_2[256];
extern u16 world6_sprite_colors[256];
extern u16 world6_sprite_colors_2[256];
extern u16 world6_sprite_colors_3[256];
extern u16 world6_sprite_colors_4[256];

/* graphics/layers_on_off.c */
void vdp2_show_nbg0(void);
void vdp2_hide_nbg0(void);
void vdp2_show_nbg1(void);
void vdp2_hide_nbg1(void);

/* graphics/fades.c */
void fade_in_begin(void);
void fade_in_begin_without_sprites(void);
void fade_out_begin_without_sprites(void);
void fade_out_begin(void);
void fade_update(void);
void fade_out_and_wait(void);
void fade_in_and_wait(void);

/* graphics/picture_layers.c */
void vdp1_shrink_erase_area(void);
void vdp1_restore_erase_area(void);
void vdp2_nbg3_picture_setup(void);
void vdp2_nbg3_picture_remove(void);
s32 vdp1_wait_draw_end(void);
void vdp2_map_picture(u8 w, u8 h, const char *unused, s16 layer);

/* graphics/back_color.c */
void vdp2_set_back_color(u16 color);

/* graphics/world_sprites.c */
void logo_small_sprite_draw(s16 x, s16 y);
void sega_picture_draw(void);
void world_sprite_draw(SpriteInfo *sprite, s16 x, s16 y);
void world_sprite_draw_flipped(SpriteInfo *sprite, s16 x, s16 y);
void box_draw_filled(s32 x, s32 y, s32 w, s32 h);

/* graphics/draw_lists.c */
void draw_list_begin_far(void);
void draw_list_begin(void);
void draw_list_add_dots_call(void);
s32 draw_list_end(void);
s32 draw_list_end_far(void);

/* graphics/vignette.c */
void vignette_draw_centered(void);
void vignette_show_for_loading(void);
void vignette_show(void);
void vdp2_set_level_priorities(void);
void vignette_restore_layers(void);

/* graphics/sprites.c */
void sprite_draw_turned(SpriteInfo *s, s16 x, s16 y, u8 turn);
void sprite_draw(SpriteInfo *s, s16 x, s16 y);
void sprite_draw_in_color(s32 color, SpriteInfo *s, s16 x, s16 y);
void sprite_draw_in_front(SpriteInfo *s, s16 x, s16 y);
void sprite_draw_flipped(SpriteInfo *s, s16 x, s16 y);
void sprite_draw_in_front_flipped(SpriteInfo *s, s16 x, s16 y);

/* graphics/object_parts.c */
void title_object_draw(void);
void object_draw_parts(Object *o);
void object_draw_parts_in_front(Object *o);
void object_draw(Object *o);
void object_sprite_draw(SpriteInfo **sprites, u8 number, s16 x, s16 y, u8 flip_when);
void object_sprite_draw_in_front(SpriteInfo **sprites, u8 number, s16 x, s16 y, u8 flip_when);

/* graphics/status_display.c */
void hit_point_bar_draw(Object *o);
void status_display_draw(s16 time_left);
void status_draw_number_3_digits(s16 n, s16 x, s16 y);

/* graphics/objects_draw.c */
void object_draw_plain(Object *o);
void hit_point_bar_draw_active(void);
void objects_draw(void);

/* graphics/background_sprites.c */
void background_pieces_draw(void);
void background_pieces_draw_world3(void);
void loose_sprites_draw_vertical(void);
void loose_sprites_set_y(void);
void background_panels_draw(void);
void loose_sprites_draw_horizontal(void);

/* graphics/dotted_line.c */
void dotted_line_walk(void (*plot)(s16 x, s16 y), s16 x0, s16 y0, s16 x1, s16 y1, s32 gap, s16 percent);

/* graphics/layer_maps.c */
void vdp2_nbg0_scroll_y(s16 scroll);
void vdp2_nbg0_map_title_strip(void);
s32 level_scroll_set_up_layer(void);
void vdp2_nbg1_map_for_columns(void);
void vdp2_nbg1_map_for_pictures(void);
void vdp2_nbg1_map_for_bands(void);
void vdp2_nbg1_show_picture(s32 w, s32 h);

/* graphics/status_digits.c */
void player_counters_split_digits(void);

#endif
