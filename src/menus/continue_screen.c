/* The seconds left are never drawn, only the number of continues. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"

s32 continue_screen_frame(void) {
    s32 done = 0;

    UNDECLARED(fade_update)();
    UNDECLARED(continue_screen_draw)();
    countdown_screen_update();
    pad_read();
    if (countdown_seconds == -1 || continue_screen_over != 0)
        done = 1;
    return done;
}

/* Called after every level, but does nothing unless the last life is lost. The still overwrites the level's
   background, which is loaded again at the end. */
void continue_screen_run(void) {
    if (player_counters.lives == 0 && game_over == 1 && game_completed == 0) {
        if (player_mode == MODE_DYING_IN_FLIGHT || player_abilities[1] & IS_SMALL) {
            vehicle_requested = 1;
            player = player_other_form;
            player_mode = MODE_NORMAL;
            player_abilities[1] &= ~IS_SMALL;
        }
        level_color_offset_red = 0;
        level_color_offset_green = 0;
        level_color_offset_blue = 0;
        UNDECLARED(cd_track_wait_protected)();
        UNDECLARED(vdp2_nbg3_picture_remove)();
        game_over_load_picture();
        music_play_countdown();
        UNDECLARED(fade_in_begin)();
        countdown_screen_init();
        UNDECLARED(run_screen)(continue_screen_frame);
        UNDECLARED(fade_out_and_wait)();
        countdown_screen_finish();
        music_play_nothing();
        sound_stop_all();
        level_background = level_background_pages[current_world][current_level - 1];
        background_page_loaded = -1;
        if (reset_requested == 0) {
            background_load_page(current_world, current_level, level_background);
        }
    }
}
