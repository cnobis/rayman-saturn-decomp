/* The marks are sprites of the first map object, the digits those of the status display. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "menus.h"
#include "player.h"
#include "saves.h"
#include "text.h"
#include "world_map.h"

/* map_place_objects[0] */
enum {
    SPRITE_CHOSEN = 1, /* beside the source of a copy */
    SPRITE_CURSOR = 2,
    SPRITE_CONTINUES = 57
};

/* status_digits_object and the object status_sprites_id */
enum {
    SPRITE_LIVES = 27,
    SPRITE_DIGITS = 28 /* 0 to 9 */
};

#define SAVE_LINE_Y(line) (save_menu_first_row_y + (line) * (save_menu_row_gap + 23))

/* The alignment decides how the compiler copies the prefix and the go text. */
extern s8 time_limit_heading_text[8];
extern s8 time_limit_count_prefix[2] __attribute__((aligned(2)));
extern s8 time_limit_count_suffix[16];
extern s8 time_limit_go_text[8] __attribute__((aligned(4)));
extern s8 time_limit_text_color;
extern s8 time_limit_color_change; /* 1 or -1 */

/* used if text_language is not 0 */
extern s8 continue_end_first_text[16];
extern s8 continue_end_second_text[12];

extern s8 save_menu_line_end_text[4]; /* after the percentage of cages */

void save_menu_marks_draw(void) {
    Object *o = map_place_objects;
    u16 height;

    object_sprite_draw(&o->sprites, SPRITE_CURSOR, 10, SAVE_LINE_Y(menu_cursor_row - 1) - 20, 0);
    height = o->sprites[SPRITE_CURSOR].height;
    object_sprite_draw(&o->sprites, SPRITE_CURSOR, (save_menu_action - 1) * 100 + 20,
                       menu_first_line_y - ((height >> 1) + 11), 0);
    if (save_menu_copy_source != 0)
        object_sprite_draw(&o->sprites, SPRITE_CHOSEN, 10, SAVE_LINE_Y(save_menu_copy_source - 1) - 20, 0);
}

void save_question_mark_draw(void) {
    object_sprite_draw(&map_place_objects->sprites, SPRITE_CURSOR, 120, (question_choice - 1) * 22 + 141, 0);
}

void save_device_mark_draw(void) {
    object_sprite_draw(&map_place_objects->sprites, SPRITE_CURSOR, 100, (question_choice - 1) * 22 + 141, 0);
}

INCLUDE_ASM(main, time_limit_heading_text);

/* The player is hidden for the first 100 frames, while a blinking line gives the number of Tings. The go text is up
   from frame 121 to 160. The color of the line runs back and forth between 1 and 5. */
void time_limit_draw(s16 frames) {
    s8 line[40];
    s8 number[4];
    Object *o;

    o = &level_objects.list[status_sprites_id];
    if (frames != NO_TIME_LIMIT) {
        text_draw(time_limit_heading_text, 268, 186, 2, 7);
        object_sprite_draw(&o->sprites, frames / 600 + SPRITE_DIGITS, 270, 188, 1);
        object_sprite_draw(&o->sprites, (s16)(frames / 60) % 10 + SPRITE_DIGITS, 285, 188, 1);
        if (level_frame_count <= 100) {
            player.flags &= ~OBJ_ACTIVE;
            memcpy(line, time_limit_count_prefix, 2);
            UNDECLARED(number_to_text)(timed_tings_left, number, 10);
            libc_strcat(line, number);
            libc_strcat(line, time_limit_count_suffix);
            if (frame_divider[8] <= 3) {
                time_limit_text_color += time_limit_color_change;
                if (time_limit_text_color > 5) {
                    time_limit_color_change = -time_limit_color_change;
                    time_limit_text_color = 5;
                } else if (time_limit_text_color == 0) {
                    time_limit_color_change = -time_limit_color_change;
                    time_limit_text_color = 1;
                }
                if (!game_paused)
                    text_draw(line, 160, 112, 2, time_limit_text_color);
            }
        } else if (level_frame_count > FRAMES_BEFORE_CLOCK && level_frame_count <= 160) {
            memcpy(line, time_limit_go_text, 7);
            if (!game_paused)
                text_draw(line, 160, 112, 0, 8);
        }
    }
}

INCLUDE_ASM(main, continue_end_first_text);

void continue_screen_draw(void) {
    s16 tens;
    s16 ones;

    tens = continues_left / 10;
    ones = continues_left % 10;
    if (countdown_seconds == COUNTDOWN_NONE) {
        if (text_language)
            text_draw(continue_end_first_text, 181, 182, 2, 0);
        else
            text_draw(continue_end_second_text, 181, 182, 2, 0);
    } else {
        object_sprite_draw(&status_digits_object.sprites, SPRITE_LIVES, 146, 162, 1);
        box_draw_clipped(146, 162, 22, 34, BOX_FILLED, 0);
        object_sprite_draw(&status_digits_object.sprites, tens + SPRITE_DIGITS, 188, 162, 1);
        object_sprite_draw(&status_digits_object.sprites, ones + SPRITE_DIGITS, 203, 162, 1);
    }
    object_draw_parts(&player);
    object_draw_parts(&continue_screen_object);
    if (map_place_objects->flags & OBJ_ALIVE)
        object_draw(map_place_objects);
}

INCLUDE_ASM(main, save_menu_line_end_text);

#define DRAW_IN_LINE(o, sprite) \
    object_sprite_draw(&(o)->sprites, sprite, x, SAVE_LINE_Y(line) - 23, 1); \
    x += (o)->sprites[sprite].width

/* The two digits that are not drawn with DRAW_IN_LINE advance x by the width of a fixed digit (0 and then 9). */

void save_menu_game_draw(s16 x, s16 line) {
    Object *signs = map_place_objects;
    s16 tens;
    s16 ones;
    s16 hundreds;
    s16 percent;

    tens = save_slot_summaries[line][SUMMARY_LIVES] / 10 + SPRITE_DIGITS;
    ones = save_slot_summaries[line][SUMMARY_LIVES] % 10 + SPRITE_DIGITS;
    DRAW_IN_LINE(&status_digits_object, SPRITE_LIVES);
    DRAW_IN_LINE(&status_digits_object, tens);
    object_sprite_draw(&status_digits_object.sprites, ones, x, SAVE_LINE_Y(line) - 23, 1);
    ones = save_slot_summaries[line][SUMMARY_CONTINUES] % 10 + SPRITE_DIGITS;
    x += status_digits_object.sprites[SPRITE_DIGITS].width;
    x += 10;
    DRAW_IN_LINE(signs, SPRITE_CONTINUES);
    object_sprite_draw(&status_digits_object.sprites, ones, x, SAVE_LINE_Y(line) - 23, 1);
    percent = save_slot_summaries[line][SUMMARY_CAGES] * 100 / CAGE_COUNT;
    hundreds = percent / 100 + SPRITE_DIGITS;
    tens = percent / 10 % 10 + SPRITE_DIGITS;
    ones = percent % 10 + SPRITE_DIGITS;
    x += status_digits_object.sprites[SPRITE_DIGITS + 9].width;
    x += 10;
    DRAW_IN_LINE(&status_digits_object, hundreds);
    DRAW_IN_LINE(&status_digits_object, tens);
    DRAW_IN_LINE(&status_digits_object, ones);
    text_draw(save_menu_line_end_text, x, SAVE_LINE_Y(line), 1, 3);
}

void options_mark_draw(void) {
    Object *o = map_place_objects;

    if (options_cursor == OPTION_CLOSE)
        object_sprite_draw(&o->sprites, SPRITE_CURSOR, 90,
                           OPTION_LINE_Y(options_cursor - 1) - 4, 0);
    else
        object_sprite_draw(&o->sprites, SPRITE_CURSOR, 20,
                           OPTION_LINE_Y(options_cursor) - 15, 0);
}

/* Empty. save_show_plug_in_pad calls it. */
void message_stub(void) {
}
