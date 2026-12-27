#ifndef LAST_FIGHT_H
#define LAST_FIGHT_H

#include "lib/sega_vdp.h"
#include "object.h"
#include "types.h"

/* A line of fire or a trail leaves Mr Dark at part 3 of his sprite on frame 22. The offsets are from the middle of
   that part to the x and y of the new object. */
#define THROWING_PART 3
#define THROWING_FRAME 22
#define THROWN_LEFT 96
#define THROWN_UP 128

/* Survives a lost life, so the player restarts in the same part of the fight. */
extern u8 last_fight_phase;
enum {
    LAST_FIGHT_NOT_BEGUN = 0,
    LAST_FIGHT_FIST_HOLDER = 1, /* the player's fist hangs on a rope out of reach */
    LAST_FIGHT_TRAILS = 2,
    LAST_FIGHT_ROUNDS = 3,  /* against the mixed bosses */
    LAST_FIGHT_LEAVING = 4, /* never set. Mr Dark would jump away and the fight end */
    LAST_FIGHT_OVER = 5
};

/* own_3C of a mixed boss */
enum {
    ROUND_NOT_BEGUN,
    ROUND_OVER, /* defeated, maybe still on the screen */
    ROUND_RUNNING
};

/* Object ids of the mixed bosses (-1 for none). */
extern s16 mixed_bird_id;
extern s16 mixed_stone_bird_id;
extern s16 mixed_viking_id;
extern s16 mixed_viking_2_id;

extern u8 trail_scene_text_shown;
extern u8 trail_scene_fully_visible; /* between the fade in and the fade out */
extern u8 trail_scene_glow_dying;    /* the red glow of the backdrop is fading */

/* 1 until the backdrop breaks */
extern s16 shards_start_pending;
extern u8 explosion_picture[70272]; /* what the shards are cut from */
#define EXPLOSION_PICTURE_MEMORY (VDP1_MEMORY + 0x61000)

/* bosses/last_fight.c */
void last_fight_update(Object *o);
void last_fight_take_hit(Object *o);
void last_fight_begin_throw(Object *o);
void fire_line_grow(Object *o);
void fire_line_touch_player(Object *o);
void last_fight_begin_third_part(Object *o);
void never_drawn_hide(Object *o);

/* bosses/last_fight_mixed_rounds.c */
void mixed_stone_bird_begin(void);
void mixed_vikings_begin(void);
void mixed_bird_begin(void);
void mixed_bird_update(Object *o);
void mixed_stone_bird_update(Object *o);
void mixed_viking_update(Object *o);
void mixed_viking_take_hit(Object *o);
void mixed_viking_shot_update(Object *o);

/* bosses/last_fight_trails.c */
void trail_scene_begin(Object *o);
s32 trail_scene_draw_text(void);
void trail_scene_update(Object *o);
void trail_piece_update(Object *o);
void trail_flame_update(Object *o);
void fist_carrier_update(Object *o);
void fist_carrier_give_fist(Object *o);

/* Bitmask for backdrop_flash (numbered from the left). */
enum {
    BACKDROP_SPRITE_1 = 1,
    BACKDROP_SPRITE_2 = 2,
    BACKDROP_SPRITE_3 = 4,
    BACKDROP_SPRITE_4 = 8,
    BACKDROP_SPRITE_5 = 16,
    BACKDROP_ALL_SPRITES = 31
};

/* bosses/last_fight_backdrop.c. Only backdrop_flash returns a value, but some callers were compiled as if they all
   did. */
s32 backdrop_colors_copy_to_vdp1(void);
s32 backdrop_draw(void);
s32 backdrop_start_flash(void);
s32 backdrop_flash(s32 pictures);
s32 backdrop_start_sweep(void);
s32 backdrop_sweep(u8 speed);
s32 backdrop_reset(void);
s32 backdrop_fade_glow(void);
s32 backdrop_flicker_glow(void);
s32 shards_update(void);
s32 shards_draw(void);

#endif
