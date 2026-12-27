/* Each of the four actions holds a pointer to the pad function of its button, and the argument for it. */
#include "common.h"
#include "menus.h"
#include "pad.h"
#include "text.h"

/* 4 bytes apart */
extern u8 button_name_texts[22];

/* Without the local pointer this compiles differently. */
#define BIND(SLOT, ARGUMENT_FIELD, QUERY, ARGUMENT) \
    do { \
        ButtonConfig *config = &button_config; \
        config->queries[SLOT] = QUERY; \
        config->ARGUMENT_FIELD = ARGUMENT; \
    } while (0)

/* The options offer no button for the third action, and here it is limited to A, B, C and X. */
void buttons_bind(void) {
    PadTest *query_a = (PadTest *)pad_a;
    s16 argument_a = 0;
    PadTest *query_b = (PadTest *)pad_b;
    s16 argument_b = 0;
    PadTest *query_c = (PadTest *)pad_c;
    s16 argument_c = 0;
    PadTest *query_x = (PadTest *)pad_x;
    s16 argument_x = 0;
    PadTest *query_y = (PadTest *)pad_y;
    s16 argument_y = 0;
    PadTest *query_z = (PadTest *)pad_z;
    s16 argument_z = 0;

    switch ((u16)button_config.jump_choice) {
    case BUTTON_A:
        BIND(0, jump_argument, query_a, argument_a);
        break;
    case BUTTON_B:
        BIND(0, jump_argument, query_b, argument_b);
        break;
    case BUTTON_C:
        BIND(0, jump_argument, query_c, argument_c);
        break;
    case BUTTON_X:
        BIND(0, jump_argument, query_x, argument_x);
        break;
    case BUTTON_Y:
        BIND(0, jump_argument, query_y, argument_y);
        break;
    case BUTTON_Z:
        BIND(0, jump_argument, query_z, argument_z);
        break;
    }
    switch ((u16)button_config.fist_choice) {
    case BUTTON_A:
        BIND(1, fist_argument, query_a, argument_a);
        break;
    case BUTTON_B:
        BIND(1, fist_argument, query_b, argument_b);
        break;
    case BUTTON_C:
        BIND(1, fist_argument, query_c, argument_c);
        break;
    case BUTTON_X:
        BIND(1, fist_argument, query_x, argument_x);
        break;
    case BUTTON_Y:
        BIND(1, fist_argument, query_y, argument_y);
        break;
    case BUTTON_Z:
        BIND(1, fist_argument, query_z, argument_z);
        break;
    }
    switch ((u16)button_config.third_choice) {
    case BUTTON_A:
        BIND(2, third_argument, query_a, argument_a);
        break;
    case BUTTON_B:
        BIND(2, third_argument, query_b, argument_b);
        break;
    case BUTTON_C:
        BIND(2, third_argument, query_c, argument_c);
        break;
    case BUTTON_X:
        BIND(2, third_argument, query_x, argument_x);
        break;
    }
    switch ((u16)button_config.action_choice) {
    case BUTTON_A:
        BIND(3, action_argument, query_a, argument_a);
        break;
    case BUTTON_B:
        BIND(3, action_argument, query_b, argument_b);
        break;
    case BUTTON_C:
        BIND(3, action_argument, query_c, argument_c);
        break;
    case BUTTON_X:
        BIND(3, action_argument, query_x, argument_x);
        break;
    case BUTTON_Y:
        BIND(3, action_argument, query_y, argument_y);
        break;
    case BUTTON_Z:
        BIND(3, action_argument, query_z, argument_z);
        break;
    }
}

INCLUDE_ASM(main, button_name_texts);

void text_draw_button_name(s16 button, s16 x, s16 y, u8 font) {
    switch (button) {
    case BUTTON_A:
        UNDECLARED(text_draw)(button_name_texts, x, y, font, 0);
        break;
    case BUTTON_B:
        UNDECLARED(text_draw)(button_name_texts + 4, x, y, font, 14);
        break;
    case BUTTON_C:
        UNDECLARED(text_draw)(button_name_texts + 8, x, y, font, 8);
        break;
    case BUTTON_X:
        UNDECLARED(text_draw)(button_name_texts + 12, x, y, font, 1);
        break;
    case BUTTON_Y:
        UNDECLARED(text_draw)(button_name_texts + 16, x, y, font, 2);
        break;
    case BUTTON_Z:
        UNDECLARED(text_draw)(button_name_texts + 20, x, y, font, 4);
        break;
    }
}
