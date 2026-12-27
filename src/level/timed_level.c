/* The side levels are won by taking every Ting before the time runs out. The reward is a life, but only the first time.
   The Tings themselves are collected in pending_ting_count and added to the player's count back in the main level. */
#include "common.h"
#include "arithmetic.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "object.h"
#include "player.h"
#include "sound.h"

u8 timed_level_is_won(s32 world, s32 level) {
    world = (world - 1) << 4;
    return bits_test(timed_level_won_bits, level + (world + world - 1));
}

void timed_level_set_won(s32 world, s32 level) {
    world = (world - 1) << 4;
    bits_set(timed_level_won_bits, level + (world + world - 1));
}

/* Taking the last Ting sets screen_frame_count to -32 (player_touch_objects). The result screen starts when it gets
   to -1. */
void timed_level_update_win(void) {
    if (screen_frame_count < 0)
        screen_frame_count++;
    if (screen_frame_count == -1) {
        screen_frame_count++;
        level_entered_anew = 0;
        music_play_level_done();
        UNDECLARED(vdp2_hide_nbg0)();
        UNDECLARED(vdp2_hide_nbg1)();
        UNDECLARED(run_screen)(time_result_screen_update);
        player_counters.ting_count = tings_before_timed_level;
        tings_before_timed_level = 0;
        timed_level_set_won(current_world, current_level);
    }
}

/* One Ting every four frames. The life for a hundred comes with a sparkle on the status display, or at once if no
   sparkle object is free. */
void player_add_pending_tings(void) {
    if (level_has_time_limit == 0 && pending_ting_count != 0 && frame_divider[4] == 0) {
        pending_ting_count--;
        player_counters.ting_count++;
        if (player_counters.ting_count > 99) {
            player_counters.ting_count -= 100;
            if ((life_gain_object_id = sparkle_allocate_on_screen()) == -1)
                player_add_life();
        }
    }
}

void timed_levels_clear_won(void) {
    s32 i;

    for (i = 0; i < 24; i++)
        timed_level_won_bits[i] = 0;
}
