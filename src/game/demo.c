/* When nobody presses Start at the title, game_run plays two of the six demos. A demo is an ordinary level in which
   the pad functions return recorded buttons, so abilities, hit points and button layout have to be those of the
   recording. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "progress.h"
#include "world_map.h"

#define DEMO_COUNT 6

extern s16 demo_worlds[DEMO_COUNT];
extern s16 demo_levels[DEMO_COUNT];
extern s16 demo_sizes[DEMO_COUNT];
extern u8 demo_records[DEMO_COUNT][300];

extern u8 saved_player_abilities[3];
extern ButtonConfig saved_button_config;

void demo_setup(void) {
    AbilityBits *abilities;
    s16 demo;

    demo_playing = 1;
    D_060A703C = 0;
    memcpy(saved_player_abilities, player_abilities, 3);
    abilities = (AbilityBits *)player_abilities;
    abilities->can_throw_fist = 1;
    abilities->can_hang = 1;
    abilities->can_helicopter = 1;
    abilities->can_super_helicopter = 1;
    abilities->bit3 = 0;
    abilities->bit2 = 0;
    abilities->can_plant_seed = 1;
    abilities->can_swing = 1;
    abilities->can_run = 1;
    abilities->is_small = 0;
    abilities->has_firefly = 0;
    abilities->forced_walk = 0;
    abilities->sides_swapped = 0;
    saved_button_config = button_config;
    button_config.jump_choice = BUTTON_B;
    button_config.fist_choice = BUTTON_A;
    button_config.action_choice = BUTTON_C;
    button_config.third_choice = BUTTON_C;
    button_config.jump_argument = 0;
    button_config.fist_argument = 0;
    button_config.action_argument = 0;
    button_config.third_argument = 0;
    buttons_bind();
    progress_flags[1] |= JOE_HAS_ASKED | POTION_GIVEN;
    world_exit_requested = 1;
    level_change_requested = 1;
    current_world = 0;
    current_level = 0;
    demo = demo_number;
    map_place = demo_worlds[demo];
    requested_level = demo_levels[demo];
    player.hit_points = 2;
    player_counters.max_hit_points = 2;
    player_counters.lives = 3;
    player_fist.power = 1;
    demo_state.playing = 1;
    demo_state.position = 0;
    demo_state.size = demo_sizes[demo];
    demo_state.buttons = demo_records[demo];
    frame_dividers_clear();
}

void demo_end(void) {
    if (demo_state.held_frames == demo_state.run_length)
        D_060AB638 = 180;
    else
        D_060AB638 = 1800;
    demo_playing = 0;
    D_060A703C = 0;
    player_init_level(1);
    memcpy(player_abilities, saved_player_abilities, 3);
    demo_state.playing = 0;
    demo_state.position = 0;
    demo_state.size = 0;
    demo_state.buttons = 0;
    world_exit_requested = 0;
    level_change_requested = 0;
    current_world = 0;
    current_level = 0;
    map_place = 0;
    requested_level = 0;
    progress_flags[1] &= ~(JOE_HAS_ASKED | POTION_GIVEN);
    button_config = saved_button_config;
    buttons_bind();
    UNDECLARED(vdp2_nbg3_picture_remove)();
    if (++demo_number == DEMO_COUNT)
        demo_number = 0;
}
