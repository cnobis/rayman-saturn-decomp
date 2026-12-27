#ifndef PLATFORMS_H
#define PLATFORMS_H

#include "object.h"
#include "types.h"

/* Object ids (-1 if the level has none) */
extern s16 ridden_moskito_id;
extern s16 roped_slab_id;
extern s16 water_leader_id; /* the piece whose timer applies to the whole row */

/* The water surface is made of objects side by side. Five of them are enough to wrap around the screen. */
#define WATER_PIECE_WIDTH 101
#define WATER_PIECES 5

/* own_3E of the two objects in a pair of cymbals */
enum {
    PAIR_STILL,   /* until the player steps on (cymbal_pair_start) */
    PAIR_MOVING,
    PAIR_CALLING, /* has stopped and pulls the other one over */
    PAIR_COMING,  /* the one being pulled */
    PAIR_MEETING, /* the clap */
    PAIR_PARTING  /* until both are on a turn mark */
};

/* platforms/surfaces.c */
void object_carry(Object *o);

/* platforms/cymbals.c */
void cymbals_update(Object *o);
void cymbal_pair_update(Object *o);

/* platforms/maraca.c */
void maraca_update(Object *o);

/* platforms/ridden_moskito.c */
void ridden_moskito_update(Object *o);
void ridden_moskito_set_screen_position(s16 preset);

/* platforms/water.c */
void water_update(Object *o);

/* platforms/pencil_waves.c */
void pencil_wave_update(Object *o);

/* platforms/ridden_pan.c */
void ridden_pan_carry_rider(Object *o);

/* platforms/roped_slab.c */
void rope_weight_take_hit(Object *o);
void roped_slab_press_down(Object *o);
void rope_hit_mark_update(Object *o);

/* platforms/plums.c */
void plum_update(Object *o);

/* platforms/reactions.c */
void object_update_as_platform(Object *o);

/* platforms/cymbals_start.c */
void cymbal_pair_start(Object *o);

/* platforms/roped_slab_weight.c */
void rope_weight_wound_slab(Object *o);
void rope_hit_mark_show(s16 x, s16 y);

/* platforms/water_height.c */
s16 water_height_at(s16 x);

/* platforms/saucer.c */
void saucer_update(Object *o);
void saucer_sign_update(Object *o);
void saucer_lever_flip_sign(Object *o);
void saucer_set_off(Object *o);

#endif
