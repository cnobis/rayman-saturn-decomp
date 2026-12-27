#include "common.h"
#include "game.h"
#include "text.h"

extern s8 demo_text[22];
extern s8 demo_notice_text[12];
extern s32 demo_text_on;

INCLUDE_ASM(main, demo_text);

/* Blinks at the bottom of the screen (24 frames on and 24 off). */
void demo_text_draw(void) {
    if (frame_divider[24] == 1)
        demo_text_on = 1 - demo_text_on;
    if (demo_text_on)
        text_draw(demo_text, 160, 198, 2, 7);
}

INCLUDE_ASM(main, demo_notice_text);

void demo_draw_notice(void) {
    text_draw(demo_notice_text, 160, 40, 2, 7);
}
