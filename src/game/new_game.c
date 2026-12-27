#include "common.h"
#include "game.h"
#include "level.h"
#include "lib/libc.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "saves.h"
#include "world_map.h"

void game_reset_progress(void) {
    s16 i;

    level_change_requested = 1;
    world_exit_requested = 1;
    player_counters.lives = 3;
    player.hit_points = 2;
    player.flags &= ~OBJ_MARKED;
    player_fist.power = 1;
    level_entered_anew = 1;
    game_over = 0;
    continues_left = 5;
    button_config.stereo = 1;
    button_config.music_volume = 10;
    button_config.effects_volume = 10;
    libc_memset(save_map_place_bytes, 0, sizeof save_map_place_bytes);
    libc_memset(object_done_bits, 0, sizeof object_done_bits);
    player_clear_abilities();
    map_places[0].flags |= PLACE_OPEN;
    map_places[0].flags &= ~PLACE_OPENING;
    map_places[0].flags &= ~PLACE_PATHS_DRAWN;
    map_places[0].done_count = 0;
    for (i = 1; i < PLACE_COUNT; i++) {
        map_places[i].flags &= ~PLACE_OPEN;
        map_places[i].flags &= ~PLACE_OPENING;
        map_places[i].flags &= ~PLACE_PATHS_DRAWN;
        map_places[i].done_count = 0;
    }
    save_slot_summaries[menu_cursor_row - 1][SUMMARY_LIVES] = 3;
    save_slot_summaries[menu_cursor_row - 1][SUMMARY_TINGS] = 0;
    save_slot_summaries[menu_cursor_row - 1][SUMMARY_CAGES] = 0;
    save_slot_summaries[menu_cursor_row - 1][SUMMARY_CONTINUES] = 5;
    /* One byte short. The last one covers levels 25 to 32 of Candy Chateau, which do not exist. */
    for (i = 0; i < 23; i++)
        timed_level_won_bits[i] = 0;
    progress_flags_clear();
    game_prepare_for_map();
}
