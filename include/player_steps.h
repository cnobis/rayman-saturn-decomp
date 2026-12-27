#ifndef PLAYER_STEPS_H
#define PLAYER_STEPS_H

/* Steps of the player by state. The missing numbers are never used or hold a single loose part of the body. */

/* Same numbers in every state that can throw */
enum {
    FIST_WIND_UP = 11,
    FIST_WOUND_UP = 12, /* charging */
    FIST_THROW = 13
};

/* PLAYER_STANDING */
enum {
    STAND_REST = 0,
    STAND_REST_2 = 1, /* the three rest steps run in turn and look the same */
    STAND_REST_3 = 2,
    STAND_TEETER = 3, /* facing the drop */
    STAND_LAND = 8,
    STAND_LIE = 15, /* prone */
    STAND_GRIMACE = 18, /* action button, until he can run */
    STAND_SKID_START = 36, /* end of a run */
    STAND_SKID = 37,
    STAND_SKID_END = 38,
    STAND_SETTLE = 39,
    STAND_SLIDE = 40, /* slippery ground or the pan */
    STAND_SLIDE_START = 41,
    STAND_SLIDE_END = 42,
    STAND_LAND_ROLL = 43, /* after a running jump */
    STAND_CRAWL_END = 47,
    STAND_CRAWL_BACK_END = 48,
    STAND_TEETER_BACK = 49, /* the drop is behind him */
    STAND_LIE_TURN = 50,
    STAND_LIE_TURN_2 = 51,
    STAND_LAND_SLIDE = 52,
    STAND_LAND_SLIDE_END = 53, /* after AIR_PAN_JUMP */
    STAND_LOOK_ROUND = 59, /* after 500 idle frames */
    STAND_GET_UP = 60,
    STAND_HIT_LYING = 61, /* hit with no room to stand */
    STAND_IDLE_2 = 62,
    STAND_IDLE_3 = 63
};

/* PLAYER_WALKING */
enum {
    WALK_NORMAL = 0,
    WALK_RUN = 3,
    WALK_TURN = 4,
    WALK_TURN_END = 5,
    WALK_LAND_ROLL = 7, /* lands running */
    WALK_CRAWL_START = 8,
    WALK_CRAWL_BACK_START = 9,
    WALK_CRAWL = 10,
    WALK_CRAWL_BACK = 11
};

/* PLAYER_IN_AIR */
enum {
    AIR_JUMP = 0,
    AIR_TOP = 1, /* no longer rising, or let go of a ledge */
    AIR_FALL = 2,
    AIR_HELICOPTER_START = 3, /* lasts 50 frames */
    AIR_HELICOPTER = 4,
    AIR_HELICOPTER_END = 5,
    AIR_HIT = 8,
    AIR_DIE = 9, /* falls off the screen */
    AIR_SUPER_HELICOPTER_START = 14,
    AIR_SUPER_HELICOPTER = 15,
    AIR_SUPER_HELICOPTER_END = 16,
    AIR_RUN_JUMP = 17,
    AIR_RUN_JUMP_2 = 18,
    AIR_ROLL = 19,
    AIR_WALK_OFF = 24, /* over an edge without a jump */
    AIR_SLIDE_JUMP_START = 25, /* jump on the pan while it slides */
    AIR_SLIDE_JUMP = 26,
    AIR_PAN_JUMP_START = 27, /* any other jump on the pan */
    AIR_PAN_JUMP = 28,
    AIR_SLIDE_THROW = 29,
    AIR_PAN_THROW = 30,
    AIR_PLUNGE = 31, /* on TILE_PLUNGE */
    AIR_RUN_OFF = 32,
    AIR_CRAWL_OFF = 33
};

/* PLAYER_SPECIAL */
enum {
    MOVE_SIT_DAZED = 0, /* the ground shook */
    MOVE_LIE_DOWN = 6,
    MOVE_PAY_START = 9, /* ten Tings for the magician */
    MOVE_PAY = 10,
    MOVE_PAY_END = 11,
    MOVE_CHEER = 12,
    MOVE_PLANT_SEED = 16,
    MOVE_WAIT = 20, /* at player_target_x */
    MOVE_WALK_TO = 21,
    MOVE_DIE = 22, /* falls apart into stars */
    MOVE_LEVEL_DONE = 23,
    MOVE_CONTINUE_START = 24, /* 24 to 31 are for the continue countdown */
    MOVE_CONTINUE_TRUDGE = 25,
    MOVE_CONTINUE_STOP = 26,
    MOVE_CONTINUE_WAIT = 27,
    MOVE_CONTINUE_LAND = 28,
    MOVE_CONTINUE_FLIP = 29,
    MOVE_CONTINUE_CARTWHEEL = 30,
    MOVE_CONTINUE_JOLT = 31,
    MOVE_DIE_SHRINK = 32, /* on TILE_KILLS */
    MOVE_LISTEN = 34, /* to the fairy */
    MOVE_GIFT_START = 35, /* the fairy gives an ability */
    MOVE_GIFT = 36,
    MOVE_GIFT_END = 37,
    MOVE_DIE_COLLAPSE = 38, /* touched the ground with IS_UNHURT set */
    MOVE_SHOW = 40, /* on the text screens */
    MOVE_NO_CONTINUE = 50, /* countdown screen with no continue left */
    MOVE_NO_CONTINUE_2 = 51,
    MOVE_WORLD_DONE = 52 /* when level_ending is set */
};

/* PLAYER_CLIMBING */
enum {
    CLIMB_STOP = 0, /* leads to CLIMB_REST */
    CLIMB_REST = 1,
    CLIMB_UP = 2,
    CLIMB_DOWN = 3
};

/* PLAYER_HANGING */
enum {
    HANG_GRAB = 0,
    HANG_REST = 1
};

/* PLAYER_SWINGING */
enum {
    SWING_GRAB = 0,
    SWING_TURN = 1
};

/* PLAYER_FLYING */
enum {
    FLY_SLOW = 0,
    FLY_CRUISE = 1,
    FLY_SPEED_UP = 2, /* the screen starts to scroll fast */
    FLY_SLOW_DOWN = 3,
    FLY_FAST = 5,
    FLY_START = 6,
    FLY_BRAKE = 7,
    FLY_HIT = 8,
    FLY_LEVEL_DONE = 14
};

#endif
