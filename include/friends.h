#ifndef FRIENDS_H
#define FRIENDS_H

#include "object.h"
#include "types.h"

/* -1 if the level has none */
extern s16 fairy_id;
extern s16 musician_id;

extern s16 joe_triggered;    /* the player has come near him, or the plug was in when the level began */
extern s16 joe_armed;        /* from his step 10 until his text screen */
extern s16 joe_plug_was_hit;

/* friends/fairy.c */
void photographer_update(Object *o);
void small_form_insect_heal(Object *o);
void fairy_update(Object *o);

/* friends/joe_sign.c */
void joe_sign_update(Object *o);

/* friends/joe.c */
void joe_ball_update(Object *o);
void joe_update(Object *o);

/* friends/musician.c */
void musician_update(Object *o);

/* friends/cage_opened.c */
void cage_opened_send_up(Object *source);

/* friends/magician.c */
s16 side_level_of(u8 level);
void magician_update(Object *o);

/* friends/seeds.c */
void tarayzan_update(Object *o);
void player_start_planted_seed(void);

/* friends/cage_and_seal.c */
void cage_opened_update(Object *o);
void cage_update(Object *o);
void seal_update(Object *o);
void seal_run_while_held(void);
void seal_show(void);

/* friends/potion_and_dust.c */
void potion_send_up(Object *src);
void fairy_dust_show_at_object(Object *src);

#endif
