/* The lines that the fairy speaks in five levels, and the runner that uncovers each line as it runs along it.
   level_text_draw shows them in place of the status display. */
#include "common.h"
#include "game.h"
#include "level.h"
#include "lib/libc.h"
#include "object_types.h"
#include "pad.h"
#include "text.h"

/* The leading slash is only needed to find the centered box. After that the line is drawn from the left edge of the
   box, so the slash becomes a space. */
void level_texts_prepare(void) {
    s16 i;

    for (i = 0; i < 10; i++) {
        if (strlen((char *)text_lines[i].text)) {
            text_lines[i].font = 2;
            text_lines[i].text_x = 150;
            text_lines[i].text_y = 202;
            text_lines[i].color = 6;
            text_lines[i].boxed = 0;
            text_lines[i].boxed_empty = 0;
            text_box_measure(&text_lines[i]);
            text_lines[i].text_x = text_lines[i].x;
            text_lines[i].text[0] = ' ';
        } else
            text_lines[i].boxed = 0;
    }
    level_text_first_index = NO_TEXT_LINE;
    level_text_second_index = NO_TEXT_LINE;
}

/* Reserves an idle runner. fairy_update puts it at the left edge of the screen and moves it when a line begins. */
void text_runner_prepare(void) {
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;

    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_TEXT_RUNNER && !(o->flags & OBJ_ALIVE)) {
            o->flags &= ~OBJ_ALIVE;
            o->flags &= ~OBJ_ACTIVE;
            o->speed_x = 8;
            o->speed_y = 0;
            o->frame = 0;
            o->flags |= OBJ_FLIP;
            text_runner_id = o->id;
            return;
        }
    }
}

/* Called by world_run at the start of a level. */
void player_set_vehicle_wanted(void) {
    if (game_over == 0) {
        if (vehicle_object_id != -1)
            vehicle_requested = 1;
        else
            vehicle_requested = 0;
    }
}

/* LENGTH includes the terminating 0. */
INCLUDE_ASM(main, text_world1_level3_line0);

#define LEVEL_TEXT(NAME, LENGTH) extern u8 NAME[LENGTH] __attribute__((aligned(4)))
LEVEL_TEXT(text_world1_level3_line0, 15);
LEVEL_TEXT(text_world1_level3_line1, 24);
LEVEL_TEXT(text_world1_level3_line2, 28);
LEVEL_TEXT(text_world1_level3_line3, 17);
LEVEL_TEXT(text_world1_level3_line4, 30);
LEVEL_TEXT(text_world1_level3_line5, 35);
LEVEL_TEXT(text_world1_level3_line6, 14);
LEVEL_TEXT(text_world1_level3_line7, 30);
LEVEL_TEXT(text_world1_level3_line8, 23);
LEVEL_TEXT(text_world1_level3_line9, 24);
LEVEL_TEXT(text_world1_level8_line0, 27);
LEVEL_TEXT(text_world1_level8_line1, 34);
LEVEL_TEXT(text_world1_level8_line5, 33);
LEVEL_TEXT(text_world1_level17_line0, 39);
LEVEL_TEXT(text_world1_level17_line1, 31);
LEVEL_TEXT(text_world1_level17_line2, 28);
LEVEL_TEXT(text_world1_level17_line3, 24);
LEVEL_TEXT(text_world1_level17_line5, 26);
LEVEL_TEXT(text_world1_level17_line6, 18);
LEVEL_TEXT(text_world1_level17_line7, 27);
LEVEL_TEXT(text_world2_level11_line0, 30);
LEVEL_TEXT(text_world2_level11_line1, 28);
LEVEL_TEXT(text_world2_level11_line2, 22);
LEVEL_TEXT(text_world2_level11_line3, 28);
LEVEL_TEXT(text_world2_level11_line7, 28);
LEVEL_TEXT(text_world2_level11_line8, 18);
LEVEL_TEXT(text_world2_level11_line9, 25);
LEVEL_TEXT(text_world3_level11_line0, 26);
LEVEL_TEXT(text_world3_level11_line1, 33);
LEVEL_TEXT(text_world3_level11_line2, 34);
LEVEL_TEXT(text_world3_level11_line5, 25);
LEVEL_TEXT(text_world3_level11_line7, 31);

/* Lines 5 and up are spoken after the player has received the new skill. */
void level_texts_init(void) {
    level_text_first_index = NO_TEXT_LINE;
    if (!demo_playing)
        demo_state.playing = 0;
    level_has_texts = 0;
    text_boxes_clear();
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        switch (current_level) {
        case 3:
            level_has_texts = 1;
            SET_LINE(0, text_world1_level3_line0);
            SET_LINE(1, text_world1_level3_line1);
            SET_LINE(2, text_world1_level3_line2);
            SET_LINE(3, text_world1_level3_line3);
            SET_LINE(4, text_world1_level3_line4);
            SET_LINE(5, text_world1_level3_line5);
            SET_LINE(6, text_world1_level3_line6);
            SET_LINE(7, text_world1_level3_line7);
            SET_LINE(8, text_world1_level3_line8);
            SET_LINE(9, text_world1_level3_line9);
            text_put_button_letter((s8 *)text_lines[7].text, button_config.fist_choice, 11);
            break;
        case 8:
            level_has_texts = 1;
            SET_LINE(0, text_world1_level8_line0);
            SET_LINE(1, text_world1_level8_line1);
            SET_LINE(5, text_world1_level8_line5);
            break;
        case 17:
            level_has_texts = 1;
            SET_LINE(0, text_world1_level17_line0);
            SET_LINE(1, text_world1_level17_line1);
            SET_LINE(2, text_world1_level17_line2);
            SET_LINE(3, text_world1_level17_line3);
            SET_LINE(5, text_world1_level17_line5);
            SET_LINE(6, text_world1_level17_line6);
            SET_LINE(7, text_world1_level17_line7);
            text_put_button_letter((s8 *)text_lines[7].text, button_config.fist_choice, 17);
            break;
        }
        break;
    case WORLD_BAND_LAND:
        if (current_level == 11) {
            level_has_texts = 1;
            SET_LINE(0, text_world2_level11_line0);
            SET_LINE(1, text_world2_level11_line1);
            SET_LINE(2, text_world2_level11_line2);
            SET_LINE(3, text_world2_level11_line3);
            SET_LINE(7, text_world2_level11_line7);
            SET_LINE(8, text_world2_level11_line8);
            SET_LINE(9, text_world2_level11_line9);
            text_put_button_letter((s8 *)text_lines[9].text, button_config.jump_choice, 16);
        }
        break;
    case WORLD_BLUE_MOUNTAINS:
        if (current_level == 11) {
            level_has_texts = 1;
            SET_LINE(0, text_world3_level11_line0);
            SET_LINE(1, text_world3_level11_line1);
            SET_LINE(2, text_world3_level11_line2);
            SET_LINE(5, text_world3_level11_line5);
            SET_LINE(7, text_world3_level11_line7);
            text_put_button_letter((s8 *)text_lines[7].text, button_config.action_choice, 14);
        }
        break;
    }
    if (level_has_texts) {
        level_texts_prepare();
        text_runner_prepare();
    }
}
