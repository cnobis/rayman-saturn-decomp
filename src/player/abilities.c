/* The drumstick and the pan take abilities away for a while. The copy made here brings them back. */
#include "common.h"
#include "game.h"
#include "player.h"

/* Never entered. It holds the standing animation that is not in use. */
#define STAND_OTHER_REST 56

extern AbilityBits player_abilities_backup;

/* Switches between the usual standing pose and the one for boss fights. MOVE_WAIT shows the same pose. */
void player_swap_standing_anim(void) {
    Step **states = player.states;
    u8 first = states[PLAYER_STANDING][STAND_REST].anim;

    states[PLAYER_SPECIAL][MOVE_WAIT].anim = states[PLAYER_STANDING][STAND_OTHER_REST].anim;
    states[PLAYER_STANDING][STAND_REST].anim = states[PLAYER_STANDING][STAND_OTHER_REST].anim;
    states[PLAYER_STANDING][STAND_OTHER_REST].anim = first;
    standing_anim_swapped = 1 - standing_anim_swapped;
}

/* Leaves out the seven unused bits of the third byte. */
void player_abilities_back_up(void) {
    AbilityBits *kept = &player_abilities_backup;
    AbilityBits *current = (AbilityBits *)player_abilities;

    kept->can_throw_fist = current->can_throw_fist;
    kept->can_hang = current->can_hang;
    kept->can_helicopter = current->can_helicopter;
    kept->can_super_helicopter = current->can_super_helicopter;
    kept->bit3 = current->bit3;
    kept->bit2 = current->bit2;
    kept->can_plant_seed = current->can_plant_seed;
    kept->can_swing = current->can_swing;
    kept->can_run = current->can_run;
    kept->is_small = current->is_small;
    kept->has_firefly = current->has_firefly;
    kept->forced_walk = current->forced_walk;
    kept->sides_swapped = current->sides_swapped;
    kept->is_unhurt = current->is_unhurt;
    kept->is_changed_by_drumstick = current->is_changed_by_drumstick;
}

void player_abilities_restore(void) {
    AbilityBits *current = (AbilityBits *)player_abilities;
    AbilityBits *kept = &player_abilities_backup;

    current->can_throw_fist = kept->can_throw_fist;
    current->can_hang = kept->can_hang;
    current->can_helicopter = kept->can_helicopter;
    current->can_super_helicopter = kept->can_super_helicopter;
    current->bit3 = kept->bit3;
    current->bit2 = kept->bit2;
    current->can_plant_seed = kept->can_plant_seed;
    current->can_swing = kept->can_swing;
    current->can_run = kept->can_run;
    current->is_small = kept->is_small;
    current->has_firefly = kept->has_firefly;
    current->forced_walk = kept->forced_walk;
    current->sides_swapped = kept->sides_swapped;
    current->is_unhurt = kept->is_unhurt;
    current->is_changed_by_drumstick = kept->is_changed_by_drumstick;
}
