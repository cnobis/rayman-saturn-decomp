#include "common.h"
#include "game.h"
#include "menus.h"
#include "pad.h"

void button_config_set_defaults(void) {
    current_save_slot = 0;
    if (button_config_saved == 0) {
        button_config.jump_choice = BUTTON_C;
        button_config.fist_choice = BUTTON_B;
        button_config.third_choice = BUTTON_X;
        button_config.action_choice = BUTTON_A;
        button_config.music_volume = 13;
        button_config.effects_volume = 13;
        button_config.stereo = 1;
        button_config.jump_argument = 0;
        button_config.fist_argument = 0;
        button_config.action_argument = 0;
        button_config.third_argument = 0;
        buttons_bind();
    }
}

void progress_flags_clear(void) {
    progress_flags[0] = 0;
    progress_flags[1] &= 15;
}
