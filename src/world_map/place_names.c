/* The name of the place slides in at the bottom of the map and the name of its world at the top. Both come from the
   right. The old names leave across the bottom and top edges. */
#include "common.h"
#include "game.h"
#include "lib/libc.h"
#include "saves.h"
#include "text.h"
#include "world_map.h"

#define TEXT_START_X 450 /* off the right edge */
#define TEXT_END_X 160   /* centered */

/* At a save place these replace the name of the world. The first is for a game without a save, the second goes before
   and after the name of the save. The alignment decides how the compiler copies it. */
extern u8 map_unsaved_game_text[4];
extern u8 map_save_name_frame[4] __attribute__((aligned(2)));
extern u8 map_world1_text[20];
extern u8 map_world2_text[12];
extern u8 map_world3_text[20];
extern u8 map_world4_text[16];
extern u8 map_world5_text[20];
extern u8 map_world6_text[16];

/* The strings are shorter than the 48 bytes copied. */
void map_set_place_text(void) {
    TextBox *line = text_lines;

    memcpy(line, map_places[map_place].text, 48);
    line->font = 2;
    line->text_x = TEXT_START_X;
    line->text_y = 204;
    line->boxed_empty = 0;
    line->boxed = 1;
    text_box_measure(line);
    line->y -= 6;
    line->w += 10;
    line->h += 6;
    line->color = map_places[map_place].text_color;
}

INCLUDE_ASM(main, map_unsaved_game_text);

#define SET_SAVE_NAME(game) \
    memcpy(name, map_save_name_frame, 2); \
    libc_strcat(name, &save_names[((game) - 1) * 4]); \
    libc_strcat(name, map_save_name_frame); \
    memcpy(text_lines[MAP_LINE_WORLD].text, name, 48)

void map_set_world_text(void) {
    u8 name[76];
    u8 color;

    switch (map_places[map_place].world) {
    case WORLD_OF_SAVE_PLACES:
        color = map_places[map_place].text_color;
        switch (current_save_slot) {
        case 0:
            memcpy(text_lines[MAP_LINE_WORLD].text, map_unsaved_game_text, 48);
            break;
        case 1:
            SET_SAVE_NAME(1);
            break;
        case 2:
            SET_SAVE_NAME(2);
            break;
        case 3:
            SET_SAVE_NAME(3);
            break;
        }
        break;
    case WORLD_DREAM_FOREST:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world1_text, 48);
        color = 7;
        break;
    case WORLD_BAND_LAND:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world2_text, 48);
        color = 4;
        break;
    case WORLD_BLUE_MOUNTAINS:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world3_text, 48);
        color = 13;
        break;
    case WORLD_PICTURE_CITY:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world4_text, 48);
        color = 0;
        break;
    case WORLD_CAVES:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world5_text, 48);
        color = 2;
        break;
    case WORLD_CANDY_CHATEAU:
        memcpy(text_lines[MAP_LINE_WORLD].text, map_world6_text, 48);
        color = 1;
        break;
    }
    text_lines[MAP_LINE_WORLD].font = 1;
    text_lines[MAP_LINE_WORLD].text_x = TEXT_START_X;
    text_lines[MAP_LINE_WORLD].text_y = 40;
    text_lines[MAP_LINE_WORLD].boxed_empty = 0;
    text_lines[MAP_LINE_WORLD].boxed = 1;
    text_lines[MAP_LINE_WORLD].color = color;
    text_box_measure(&text_lines[MAP_LINE_WORLD]);
    text_lines[MAP_LINE_WORLD].w += 10;
    text_lines[MAP_LINE_WORLD].h += 2;
}

void map_init_texts(void) {
    text_boxes_clear();
    map_set_place_text();
    map_set_world_text();
    text_lines[MAP_LINE_OLD_PLACE].text_x = TEXT_END_X;
    text_lines[MAP_LINE_OLD_PLACE].text_y = 250;
    text_lines[MAP_LINE_OLD_PLACE].boxed = 0;
    text_lines[MAP_LINE_OLD_PLACE].boxed_empty = 0;
    text_lines[MAP_LINE_OLD_WORLD].text_x = TEXT_END_X;
    text_lines[MAP_LINE_OLD_WORLD].text_y = -50;
    text_lines[MAP_LINE_OLD_WORLD].boxed = 0;
    text_lines[MAP_LINE_OLD_WORLD].boxed_empty = 0;
}

void map_change_texts(void) {
    TextBox *old_text = &text_lines[MAP_LINE_OLD_PLACE];

    memcpy(old_text, &text_lines[MAP_LINE_PLACE], sizeof(TextBox));
    map_set_place_text();
    if (map_places[map_place].world != map_places[map_start_place].world) {
        old_text = &text_lines[MAP_LINE_OLD_WORLD];
        memcpy(old_text, &text_lines[MAP_LINE_WORLD], sizeof(TextBox));
        map_set_world_text();
    }
}

void map_slide_texts(void) {
    if (text_lines[MAP_LINE_PLACE].text_x > TEXT_END_X) {
        text_lines[MAP_LINE_PLACE].text_x -= 6;
        text_lines[MAP_LINE_PLACE].x -= 6;
    }
    if (text_lines[MAP_LINE_WORLD].text_x > TEXT_END_X) {
        text_lines[MAP_LINE_WORLD].text_x -= 6;
        text_lines[MAP_LINE_WORLD].x -= 6;
    }
    if (text_lines[MAP_LINE_OLD_PLACE].text_y <= 303) {
        text_lines[MAP_LINE_OLD_PLACE].text_y += 2;
        text_lines[MAP_LINE_OLD_PLACE].y += 2;
    }
    if (text_lines[MAP_LINE_OLD_WORLD].text_y > -60) {
        text_lines[MAP_LINE_OLD_WORLD].text_y -= 2;
        text_lines[MAP_LINE_OLD_WORLD].y -= 2;
    }
}
