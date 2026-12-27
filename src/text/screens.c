/* Text screens: four unused pages, the lines before a level, the credits, and the final screen with the player. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

/* LENGTH is the number of bytes that are copied. This includes the terminating 0 unless the text was cut short. */
INCLUDE_ASM(main, text_page1_line0);

#define PAGE_TEXT(NAME, LENGTH) extern u8 NAME[LENGTH]
PAGE_TEXT(text_page1_line0, 19);
PAGE_TEXT(text_page1_line1, 44);
PAGE_TEXT(text_page1_line2, 43);
PAGE_TEXT(text_page1_line3, 40);
PAGE_TEXT(text_page1_line4, 42);
PAGE_TEXT(text_page1_line5, 32);
PAGE_TEXT(text_page2_line0, 21);
PAGE_TEXT(text_page2_line1, 41);
PAGE_TEXT(text_page2_line2, 45);
PAGE_TEXT(text_page2_line3, 31);
PAGE_TEXT(text_page2_line4, 34);
PAGE_TEXT(text_page2_line5, 44);
PAGE_TEXT(text_page3_line0, 31);
PAGE_TEXT(text_page3_line1, 36);
PAGE_TEXT(text_page3_line2, 39);
PAGE_TEXT(text_page3_line3, 43);
PAGE_TEXT(text_page3_line4, 30);
PAGE_TEXT(text_page3_line5, 37);
PAGE_TEXT(text_page4_line0, 42);
PAGE_TEXT(text_page4_line1, 32);
PAGE_TEXT(text_page4_line2, 45);
PAGE_TEXT(text_page4_line3, 33);
PAGE_TEXT(text_page4_line4, 45);
PAGE_TEXT(text_page4_line5, 46);
PAGE_TEXT(text_page4_line6, 44);

extern u8 text_page_line;
extern u8 text_page_line_frames; /* frames since it appeared */
extern u8 text_page_unread;      /* never read */

/* The cast through u32 hides the alignment of TEXT from the compiler. */
#define SET_PAGE_LINE(LINE, TEXT) memcpy(text_lines[LINE].text, (s16 *)(u32)TEXT, sizeof TEXT)

/* Never called. screen_step_number selects one of four pages. The pictures that belong to them are in the game too,
   but no screen shows them. */
void text_pages_init(void) {
    s16 i;

    text_boxes_clear();
    switch (screen_step_number) {
    case 1:
        SET_PAGE_LINE(0, text_page1_line0);
        SET_PAGE_LINE(1, text_page1_line1);
        SET_PAGE_LINE(2, text_page1_line2);
        SET_PAGE_LINE(3, text_page1_line3);
        SET_PAGE_LINE(4, text_page1_line4);
        SET_PAGE_LINE(5, text_page1_line5);
        break;
    case 2:
        SET_PAGE_LINE(0, text_page2_line0);
        SET_PAGE_LINE(1, text_page2_line1);
        SET_PAGE_LINE(2, text_page2_line2);
        SET_PAGE_LINE(3, text_page2_line3);
        SET_PAGE_LINE(4, text_page2_line4);
        SET_PAGE_LINE(5, text_page2_line5);
        break;
    case 3:
        SET_PAGE_LINE(0, text_page3_line0);
        SET_PAGE_LINE(1, text_page3_line1);
        SET_PAGE_LINE(2, text_page3_line2);
        SET_PAGE_LINE(3, text_page3_line3);
        SET_PAGE_LINE(4, text_page3_line4);
        SET_PAGE_LINE(5, text_page3_line5);
        break;
    case 4:
        SET_PAGE_LINE(0, text_page4_line0);
        SET_PAGE_LINE(1, text_page4_line1);
        SET_PAGE_LINE(2, text_page4_line2);
        SET_PAGE_LINE(3, text_page4_line3);
        SET_PAGE_LINE(4, text_page4_line4);
        SET_PAGE_LINE(5, text_page4_line5);
        SET_PAGE_LINE(6, text_page4_line6);
        break;
    }
    for (i = 0; text_lines[i].text[0]; i++) {
        text_lines[i].text_x = SCREEN_WIDTH / 2;
        text_lines[i].text_y = 254;
        text_lines[i].font = 2;
    }
    text_page_line = 0;
    text_page_unread = 1;
    text_page_line_frames = 0;
    text_page_over = 0;
}

/* Never called. */
void text_pages_update(void) {
    if (++text_page_line_frames == 80) {
        if (text_lines[++text_page_line].text[0] == 0)
            text_page_over = 1;
        text_page_line_frames = 0;
    }
}

INCLUDE_ASM(main, text_world1_start_line0);

#define START_TEXT(NAME, LENGTH) extern u8 NAME[LENGTH] __attribute__((aligned(2)))
START_TEXT(text_world1_start_line0, 37);
START_TEXT(text_world1_start_line1, 37);
START_TEXT(text_world3_start_line0, 28);
START_TEXT(text_world3_start_line1, 27);
START_TEXT(text_world3_start_line2, 31);
START_TEXT(text_world3_start_line3, 29);
START_TEXT(text_world4_start_line0, 36);
START_TEXT(text_world5_level3_line0, 31);
START_TEXT(text_world5_level3_line1, 23);
START_TEXT(text_world5_level11_line0, 32);

/* The lines for text_pairs_frame. After the last level the credits take their place. */
void level_start_texts_init(void) {
    s32 i;

    second_frame_count = 0;
    countdown_seconds = SECONDS_PER_PAIR;
    first_text_line = 0;
    text_boxes_clear();
    if (last_place_finished) {
        credits_reset();
        return;
    }
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        SET_LINE(0, text_world1_start_line0);
        SET_LINE(1, text_world1_start_line1);
        text_put_button_letter((s8 *)text_lines[1].text, button_config.action_choice, 11);
        break;
    case WORLD_BLUE_MOUNTAINS:
        SET_LINE(0, text_world3_start_line0);
        SET_LINE(1, text_world3_start_line1);
        SET_LINE(2, text_world3_start_line2);
        SET_LINE(3, text_world3_start_line3);
        text_put_button_letter((s8 *)text_lines[2].text, button_config.jump_choice, 11);
        text_put_button_letter((s8 *)text_lines[3].text, button_config.jump_choice, 7);
        break;
    case WORLD_PICTURE_CITY:
        music_play_world_4_intro();
        SET_LINE(0, text_world4_start_line0);
        break;
    case WORLD_CAVES:
        if (current_level == 3) {
            SET_LINE(0, text_world5_level3_line0);
            SET_LINE(1, text_world5_level3_line1);
        }
        if (current_level == 11)
            SET_LINE(0, text_world5_level11_line0);
        break;
    }
    for (i = 0; i < 5; i++) {
        if (text_lines[i * 2].text[0]) {
            text_lines[i * 2].text_x = SCREEN_WIDTH / 2;
            text_lines[i * 2].text_y = 187;
            text_lines[i * 2].font = 2;
        }
        if (text_lines[i * 2 + 1].text[0]) {
            text_lines[i * 2 + 1].text_x = SCREEN_WIDTH / 2;
            text_lines[i * 2 + 1].text_y = 202;
            text_lines[i * 2 + 1].font = 2;
        }
    }
}

/* CreditsLine.wait of the last line */
#define LAST_LINE 255

/* Lines on one picture. Then the screen ends and the next picture comes. */
#define LINES_PER_PAGE 20

extern s16 credits_wait_count; /* steps since the newest line started */

void credits_reset(void) {
    s16 i = -1;

    on_map_screen = 0;
    credits_first = 0;
    credits_last = 0;
    credits_wait_count = 0;
    screen_finished = 0;
    layer_picture_number = 0;
    D_060A4B5F = 0;
    do {
        i++;
        credits_lines[i].y = 244;
    } while (credits_lines[i].wait != LAST_LINE);
}

/* Moves the credits up by one pixel every other frame. "wait" is the distance a line travels before the next one
   starts. 0 stands for the line height of its font, values up to 100 count lines of 15 pixels, and larger ones are 85
   more than the distance in pixels. */
void credits_update(void) {
    CreditsLine *newest_line;
    s32 i;
    s16 line_wait;
    s16 steps;

    if (!last_place_finished)
        return;
    frame_dividers_advance();
    if (frame_divider[2])
        return;
    for (i = credits_first; i <= credits_last; i++)
        credits_lines[i].y--;
    credits_wait_count++;
    newest_line = &credits_lines[credits_last];
    line_wait = newest_line->wait;
    if (line_wait == 0) {
        switch (newest_line->font) {
        case 0:
            steps = 36;
            break;
        case 1:
            steps = 23;
            break;
        case 2:
            steps = 15;
            break;
        }
    } else if (line_wait == LAST_LINE)
        steps = 160;
    else if (line_wait > 100)
        steps = line_wait - 85;
    else
        steps = line_wait * 15;
    if (credits_wait_count >= steps) {
        credits_wait_count = 0;
        if (line_wait == LAST_LINE || ++credits_last % LINES_PER_PAGE == 0)
            UNDECLARED(fade_out_begin_without_sprites)();
    }
    if (credits_lines[credits_first].y < -4)
        credits_first++;
    if (fade_to_black == 1 && fade_frames_left == 0)
        screen_finished = 1;
}

/* The last screen of the game. The player stands in the middle and plays one long animation. */
void player_alone_screen_init(void) {
    screen_finished = 0;
    object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_SHOW);
    player.screen_x = SCREEN_WIDTH / 2 - player.offset_x;
    game_completed = 0;
}

INCLUDE_ASM(main, player_alone_upper_text);
extern s8 player_alone_upper_text[24];
extern s8 player_alone_lower_text[30];

#define TEXT_DRAW CALLED_AS(void (*)(), text_draw)

void player_alone_screen_update(void) {
    TEXT_DRAW(player_alone_upper_text, SCREEN_WIDTH / 2, player.screen_y + player.own_5E[0] - 60, 2, 0);
    TEXT_DRAW(player_alone_lower_text, SCREEN_WIDTH / 2, player.screen_y + player.own_5E[0] - 30, 2, 0);
    if (player.frame > 128)
        screen_finished = 1;
}
