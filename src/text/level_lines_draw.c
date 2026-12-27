#include "common.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "text.h"

#define BAND_BOTTOM_Y 174
#define LETTER_WIDTH 7 /* roughly (in the small font) */

/* Draws a band along the top and the bottom and up to two lines of text. The current line is cut off at the runner,
   and a box beneath the runner covers what is left of the last letter. The previous line is still sinking off the
   screen at that time. */
void level_text_draw(void) {
    TextBox line;
    Object *runner;
    s16 x;
    s32 text_start;

    box_draw_clipped(0, 0, SCREEN_WIDTH, 20, BOX_FILLED, 0);
    box_draw_clipped(0, BAND_BOTTOM_Y, SCREEN_WIDTH, SCREEN_HEIGHT - BAND_BOTTOM_Y, BOX_FILLED, 0);
    if (level_text_first_index != NO_TEXT_LINE) {
        runner = &level_objects.list[text_runner_id];
        memcpy(&line, &text_lines[level_text_first_index], sizeof line);
        if (line.text[0]) {
            if (runner->flags & OBJ_ALIVE) {
                runner->screen_y = 204 - runner->offset_y;
                x = runner->screen_x + runner->offset_x;
                if (x - 8 > line.x && x < line.x + line.w) {
                    text_start = line.x + 8;
                    line.text[(s16)((x - text_start) / LETTER_WIDTH)] = 0;
                    text_line_draw(&line);
                } else if (x >= line.x + line.w) {
                    text_line_draw(&line);
                }
                box_draw_clipped(x, runner->screen_y + runner->offset_y - 20, 30, 18, BOX_FILLED, 0);
                object_draw(runner);
            } else {
                text_line_draw(&line);
            }
        }
    }
    if (level_text_second_index != NO_TEXT_LINE) {
        memcpy(&line, &text_lines[level_text_second_index], sizeof line);
        if (line.text[0])
            text_line_draw(&line);
    }
}
