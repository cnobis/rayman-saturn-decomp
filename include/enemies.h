/* Enemies and hazards. type_routines_init installs the _update functions and a few others by object type, and
   object_update runs them once per frame. fist_check_hits calls the _take_hit functions, object_react_to_player the
   _notice_player ones. */
#ifndef ENEMIES_H
#define ENEMIES_H

#include "object.h"
#include "types.h"

#define LABEL_AT_MARK 99 /* script label for arriving at a turn mark */

/* Steps in STATE_AT_REST that the stone men, the stone guards and their rocks share */
enum {
    STONE_STAND = 0,
    STONE_NOTICE = 1,
    STONE_THROW_OVERHEAD = 2, /* lobs a rock */
    STONE_SEND_SPARK = 6,     /* after striking the ground */
    STONE_IDLE = 8,           /* holding a hammer */
    STONE_THROW_AIMED = 9,    /* at the player */
    STONE_CROUCH = 11,        /* before a jump */
    STONE_LET_ROLL = 13,      /* drops a rock that rolls away */
    STONE_STAND_SIDEWAYS = 14
};

/* The same in STATE_IN_AIR */
enum {
    ROCK_FALLS = 0,
    ROCK_AIMED = 1,           /* toward own_3A, own_38 */
    ROCK_TOSSED = 2,
    STONE_JUMP = 3
};

/* Movement of the dark creature (bits of own_69) */
enum {
    DARK_WAVES = 1,          /* sine wave around start_y */
    DARK_WALKS = 2,
    DARK_FLIES = 4,          /* at the script's speeds, turn marks lead to LABEL_AT_MARK */
    DARK_FLIES_THROUGH = 8,  /* the same but ignores turn marks */
    DARK_CHARGES = 16        /* rises, waits, then flies off horizontally */
};

/* Steps of a rock piece (one for each direction of flight) */
enum {
    PIECE_UP_LEFT = 9,
    PIECE_UP_RIGHT = 10,
    PIECE_LEFT = 11,
    PIECE_RIGHT = 12,
    PIECE_DOWN_LEFT = 13,
    PIECE_DOWN_RIGHT = 14
};

/* Steps of both green insects in STATE_AT_REST */
enum {
    INSECT_HIT = 2,
    INSECT_DIE = 3,
    INSECT_RECOVER = 4,
    INSECT_TURN = 7,
    INSECT_STAND = 8,
    INSECT_DUCK = 9,
    INSECT_STAY_LOW = 10,
    INSECT_STRIKE = 11,
    INSECT_RISE = 12
};

/* type in stalk_creature_send_hunter */
enum {
    SENDS_HUNTER = 1,
    SENDS_SMALL_HUNTER = 2
};

/* Step flags of the green insects */
enum {
    MAY_DUCK = 32,
    MAY_STRIKE = 64,
    MAY_JUMP = 128
};

extern s16 pirate_ship_id; /* -1 if the level has none */
extern s16 splash_ids[10]; /* used by object_show_splash */
extern u8 splash_count;

/* enemies/beetle.c */
void beetle_hit_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h);
void beetle_update(Object *o);
void beetle_take_hit(Object *o);
void beetle_notice_player(Object *o);
void icicle_steer_to_player(Object *o);

/* enemies/dark_creature.c */
void dark_eye_put_at(Object *src);
void dark_creature_update(Object *o);

/* enemies/scripted_walkers.c */
void walker_update(Object *o);
void walking_thrower_walk(Object *o);
void stone_man_walk(Object *o);
void stone_cap_update(Object *o);
void object_follow_script_speeds(Object *o);
void trumpet_update(Object *o);

/* enemies/hot_rocks.c */
void rock_piece_update(Object *o);
void hot_rock_update(Object *o);

/* enemies/stalk_creature.c */
void stalk_creature_update(Object *o);

/* enemies/insects.c */
void mimic_insect_update(Object *o);
void jumping_insect_update(Object *o);

/* enemies/eyes.c */
void eyes_aim_and_fire(Object *o);

/* enemies/drumstick.c */
void drumstick_update(Object *o);

/* enemies/flying_clowns.c */
void bomb_flyer_hovering_update(Object *o);
void bomb_flyer_update(Object *o);
void diving_flyer_update(Object *o);

/* enemies/cloud_shot.c */
void cloud_shot_update(Object *o);

/* enemies/rain_cloud.c */
void rain_cloud_update(Object *o);
void lightning_update(Object *o);

/* enemies/drum_and_peppers.c */
void walking_drum_update(Object *o);
void pepper_update(Object *o);

/* enemies/stone_guard.c */
void stone_guard_walking_update(Object *o);
void stone_guard_update(Object *o);

/* enemies/turning_fish.c */
void nosed_fish_update(Object *o);
void tusked_fish_update(Object *o);

/* enemies/player_echo.c */
void player_echo_repeat(Object *o);

/* enemies/pirate_ship.c */
void pirate_ship_release_group(Object *o);

/* enemies/water_ball.c */
void water_ball_update(Object *o);

/* enemies/hazards.c */
void standing_hazard_update(Object *o);
void hit_point_sign_update(Object *o);
void dark_eye_keep_speed(Object *o);

/* enemies/cannon_helmet.c */
void cannon_helmet_set_riding(Object *o, u8 riding);
void cannon_helmet_follow_ship(Object *o);
void cannon_helmet_update(Object *o);
void cannon_helmet_take_hit(Object *o, s16 type);
void cannon_helmet_notice_player(Object *o);
void bomb_update(Object *o);

/* enemies/pirate.c */
void pirate_join_ship(Object *o);
void pirate_notice_player(Object *o);
void pirate_update(Object *o);
void pirate_take_hit(Object *o);
void thrown_ring_update(Object *o);

/* enemies/pan_flyers.c */
void pan_flyer_update(Object *o);
void pan_flyer_take_hit(Object *o);
void pan_flyer_notice_player(Object *o);

/* enemies/leaping_fish.c */
void object_show_splash(Object *o);
void leaping_fish_remove_companions(Object *o);
void leaping_fish_update(Object *o);

/* enemies/throwers.c */
void bullet_set_step_speeds(Object *o);
void object_throw_rock_pieces(Object *o);
void object_break_apart(Object *o);
void bandit_throw(Object *o);
void object_throw_rock_or_spark(Object *o, s16 speed_y, u8 same_way);
void stone_man_update(Object *o);
void stone_man_sparking_update(Object *o);
void stone_guard_throw(Object *guard, s16 how);
void stone_guard_update_standing(Object *o);
void walking_thrower_update(Object *o);

/* enemies/attacks.c */
void hammer_clown_shake_player(Object *o);
void water_clown_update_throw(Object *o);
void trumpet_update_push(Object *o);
void object_throw_boulder_piece(Object *boulder, s16 step); /* step is 7, 8 or 9 */
void object_burst_into_boulder_pieces(Object *boulder);
void bomb_flyer_send_bomb(Object *clown);
void stalk_creature_send_hunter(Object *creature, s16 type, s16 speed_x, s16 speed_y);

/* enemies/lightning.c */
void lightning_send(s16 x, s16 y, s16 dir); /* dir is 0 to 35 (see eyes.c) */

/* enemies/fist_reactions.c */
void wary_hunter_update(Object *o);
void jumping_insect_avoid_fist(Object *o);

#endif
