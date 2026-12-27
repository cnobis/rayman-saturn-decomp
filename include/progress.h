/* Abilities and story flags. A saved game stores both sets. */
#ifndef PROGRESS_H
#define PROGRESS_H

#include "types.h"

/* current_world */
enum {
    WORLD_DREAM_FOREST = 1,
    WORLD_BAND_LAND = 2,
    WORLD_BLUE_MOUNTAINS = 3,
    WORLD_PICTURE_CITY = 4,
    WORLD_CAVES = 5,
    WORLD_CANDY_CHATEAU = 6
};

/* player_abilities[0] */
enum {
    CAN_SWING = 1,             /* by the fist from a ring */
    CAN_PLANT_SEED = 2,
    CAN_SUPER_HELICOPTER = 16, /* second jump press in the air, AIR_SUPER_HELICOPTER_START */
    CAN_HELICOPTER = 32,       /* the same with AIR_HELICOPTER_START (for 50 frames) */
    CAN_HANG = 64,             /* on ledges */
    CAN_THROW_FIST = 128
};

/* player_abilities[1]. SIDES_SWAPPED and FORCED_WALK are masks of two-bit fields. While SIDES_SWAPPED is not 0, left
   and right on the pad are exchanged and two lights follow the player. The forced walk is a run to the right. It goes
   from BEGIN to MIDDLE by itself, and with both bits set it ends as soon as the player is on the ground. */
enum {
    IS_UNHURT = 1,    /* takes no damage */
    SIDES_SWAPPED_BEGIN = 2,
    SIDES_SWAPPED = 6,
    FORCED_WALK_BEGIN = 8,
    FORCED_WALK_MIDDLE = 16,
    FORCED_WALK = 24,
    HAS_FIREFLY = 32, /* Joe's light for the dark cave */
    IS_SMALL = 64,
    CAN_RUN = 128
};

/* player_abilities[2] */
enum {
    IS_CHANGED_BY_DRUMSTICK = 128 /* the drumstick has hit the player and made him small */
};

/* progress_flags[0] */
enum {
    MR_DARK_DEFEATED = 1,
    MR_SKOPS_DEFEATED = 2,
    SPACE_MAMA_DEFEATED = 4,
    VIKING_DEFEATED = 8,
    MR_STONE_DEFEATED = 16,
    MR_SAX_DEFEATED = 32,
    RED_MOSKITO_DEFEATED = 64,
    MOSKITO_DEFEATED = 128
};

/* progress_flags[1]. A new game keeps bits 0 to 3. */
enum {
    POTION_GIVEN = 16,
    JOE_PLUG_IN = 32,
    JOE_HAS_ASKED = 64
};

typedef struct {
    u8 can_throw_fist : 1;
    u8 can_hang : 1;
    u8 can_helicopter : 1;
    u8 can_super_helicopter : 1;
    u8 bit3 : 1;
    u8 bit2 : 1;
    u8 can_plant_seed : 1;
    u8 can_swing : 1;

    u8 can_run : 1;
    u8 is_small : 1;
    u8 has_firefly : 1;
    u8 forced_walk : 2;
    u8 sides_swapped : 2;
    u8 is_unhurt : 1;

    u8 is_changed_by_drumstick : 1;
    u8 rest : 7;
} AbilityBits;

#endif
