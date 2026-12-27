/* The ending shows the player alone under two lines of text, then the movie, a still during which the game is saved,
   and six stills with the credits scrolling over them. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"

#define LAST_ENDING_PICTURE 5

void credits_draw(void) {
    u32 i;
    CreditsLine *line;

    for (i = credits_first; i <= credits_last; i++) {
        line = &credits_lines[i];
        text_draw((s8 *)line->text, line->x, line->y, line->font, line->color);
    }
}

/* Never called. The credits without the stills, which A, B or C can end. */
s16 credits_frame(void) {
    s32 was_over;
    s16 over;

    pad_read();
    UNDECLARED(fade_update)();
    credits_update();
    credits_draw();
    was_over = screen_finished;
    screen_finished = 0;
    if (pad_a_or_c() || UNDECLARED(pad_b_live)()) {
        screen_finished = 1;
        layer_picture_number = LAST_ENDING_PICTURE;
    }
    over = screen_finished || was_over;
    return over;
}

u8 ending_player_frame(void) {
    frame_dividers_advance();
    UNDECLARED(fade_update)();
    pad_read();
    shards_draw();
    UNDECLARED(object_draw_parts)(&player);
    object_animate(&player);
    player_alone_screen_update();
    return screen_finished;
}

void ending_pictures_run(void) {
    UNDECLARED(ending_pictures_show)();
}

/* Never called. text_boxes_clear leaves no lines to show, so the screen would stay empty for its four seconds. */
void text_pairs_run_stub(void) {
    layer_picture_number = 0;
    UNDECLARED(fade_in_begin)();
    second_frame_count = 0;
    countdown_seconds = 4;
    first_text_line = 0;
    text_boxes_clear();
    UNDECLARED(run_screen)(text_pairs_frame);
    UNDECLARED(fade_out_and_wait)();
}

void ending_player_run(void) {
    UNDECLARED(fade_in_begin)();
    player_alone_screen_init();
    UNDECLARED(run_screen)(ending_player_frame);
    UNDECLARED(fade_out_and_wait)();
}

/* world_run calls this after every level. Only level 4 of Candy Chateau gets here with last_place_finished set, so
   the test of requested_level always passes. */
void ending_run(void) {
    player_follower_first = 0;
    player_follower_second = 0;
    if (last_place_finished) {
        music_play_menu();
        if (requested_level > 1) {
            ending_player_run();
            UNDECLARED(movie_play_ending)();
        }
        UNDECLARED(ending_save_picture_show)();
        ending_pictures_run();
    }
    screen_finished = 0;
}
