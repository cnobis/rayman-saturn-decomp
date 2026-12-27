/* Shows lines of text over a picture (two at a time). A level requests it with text_screen_requested. The world map
   runs it before level 11 of Picture City and of the caves. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "pad.h"
#include "sound.h"
#include "text.h"

#define LINES_OVER 10 /* first_text_line after the last pair */

/* Both values have the same effect. */
enum {
    REDRAW_NOTHING = 0,
    REDRAW_FIRST = 1,
    REDRAW_NEXT = 2
};
extern u8 text_pairs_redraw;

void text_pairs_draw(void) {
    u32 i = first_text_line;
    TextBox *first = &text_lines[i];
    TextBox *line;

    if (first->text[0] == 0)
        return;
    line = first;
    /* A while loop compiles differently here. */
next:
    if (i > first_text_line + 1)
        return;
    UNDECLARED(text_line_draw)(line);
    line++;
    i++;
    if (line->text[0])
        goto next;
}

/* A pair stays for five seconds, but A, C or Start can end it after two. It is drawn only once, since the frame
   buffer keeps its contents. Returns 1 after the last pair. */
s32 text_pairs_frame(void) {
    s16 done;
    s16 result;

    pad_read();
    UNDECLARED(fade_update)();
    /* The two tests joined with || compile differently. */
    if (text_pairs_redraw == REDRAW_FIRST)
        goto draw;
    if (text_pairs_redraw == REDRAW_NEXT) {
    draw:
        *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
        UNDECLARED(vignette_draw_centered)();
        UNDECLARED(draw_list_begin)();
        text_pairs_draw();
        draw_list_end();
        frame_change_wait();
        *vdp1_tv_mode_register = FRAME_CLEAR_IN_VBLANK;
        *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
        frame_change_wait();
        *vdp1_tv_mode_register = 0;
        *vdp1_frame_change_register = FRAME_CHANGE_ONCE;
        text_pairs_redraw = REDRAW_NOTHING;
    }
    if (++second_frame_count == 60) {
        countdown_seconds--;
        second_frame_count = 0;
    }
    done = 0;
    if (((pad_a_or_c() || UNDECLARED(pad_start_flag)())
         && countdown_seconds <= SECONDS_PER_PAIR - 2)
        || countdown_seconds <= 0)
        done = 1;
    if (done) {
        if (text_lines[first_text_line + 2].text[0] == 0) {
            first_text_line = LINES_OVER;
        } else {
            done = 0;
            first_text_line += 2;
            countdown_seconds = SECONDS_PER_PAIR;
            text_pairs_redraw = REDRAW_NEXT;
        }
    }
    result = 0;
    if (done && first_text_line == LINES_OVER)
        result = 1;
    return result;
}

/* The first fade is skipped when the world map runs this. */
void text_pairs_run(void) {
    sound_pause();
    if ((u16)(current_world - WORLD_PICTURE_CITY) > 1 || current_level != 11)
        UNDECLARED(fade_out_and_wait)();
    UNDECLARED(vignette_show)();
    /* The text is drawn once and has to survive in the frame buffer. */
    UNDECLARED(vdp1_shrink_erase_area)();
    fade_in_begin();
    level_start_texts_init();
    vdp2_set_priority(LAYER_SPRITES, 7);
    text_pairs_redraw = REDRAW_FIRST;
    UNDECLARED(run_screen)(text_pairs_frame);
    UNDECLARED(fade_out_and_wait)();
    text_screen_requested = 0;
    screen_finished = 0;
    UNDECLARED(vignette_restore_layers)();
    sound_resume();
    fade_in_begin();
    vdp2_set_priority(LAYER_SPRITES, 3);
    UNDECLARED(vdp1_restore_erase_area)();
}
