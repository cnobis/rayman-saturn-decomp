#include "common.h"
#include "lib/libc.h"
#include "text.h"

/* Glyph numbers */
#define LETTER_A 4
#define DIGIT_0 34

/* The sprites of font 1 follow those of font 0 on the same sheet. */
#define FONT_1_SPRITES 50

/* These calls pass the glyph as a byte and take a 32-bit result. */
#define WIDTH_OF_LETTER CALLED_AS(s32 (*)(u8, u8), font_letter_width)

INCLUDE_ASM(main, empty_text);
extern u8 empty_text[1];

void text_boxes_clear(void) {
    s32 i;

    for (i = 0; i < 10; i++) {
        text_lines[i].text[0] = empty_text[0];
        text_lines[i].boxed = 0;
        text_lines[i].boxed_empty = 0;
    }
}

/* Returns 0 for a character without a glyph. There are no capitals. */
u8 text_glyph_of_char(s8 character) {
    u8 glyph = 0;

    if ((u8)(character - 'a') <= 25)
        glyph = character - 'a' + LETTER_A;
    if ((u8)(character - '0') <= 9)
        glyph = character - '0' + DIGIT_0;
    switch (character) {
    case '?':
        glyph = 1;
        break;
    case '!':
        glyph = 2;
        break;
    case '.':
        glyph = 3;
        break;
    case ':':
        glyph = 44;
        break;
    case '\'':
        glyph = 45;
        break;
    case '#':
        glyph = 48;
        break;
    case '*':
        glyph = 49;
        break;
    case '|':
        glyph = 50;
        break;
    case '^':
    case '~':
        glyph = 47;
        break;
    case '%':
        glyph = 46;
        break;
    /* a, o and u with umlauts and the pound sign (in the DOS character set) */
    case (s8)0x84:
        glyph = 30;
        break;
    case (s8)0x94:
        glyph = 32;
        break;
    case (s8)0x81:
        glyph = 33;
        break;
    case (s8)0x9C:
        glyph = 31;
        break;
    }
    return glyph;
}

void text_glyph_shift_font1(u8 font, u8 *glyph) {
    if (font == 1)
        *glyph += FONT_1_SPRITES;
}

/* Width of the line that follows the slash at i. */
s16 text_line_width(s8 *text, s16 i, s16 space, s16 overlap, u8 font) {
    s16 width = 0;
    u8 glyph;

    while (text[++i] != 0) {
        if (text[i] == '/')
            break;
        if (text[i] == ' ')
            width += space;
        else if ((glyph = text_glyph_of_char(text[i])) != 0)
            width += WIDTH_OF_LETTER(font, glyph) - overlap;
    }
    return width;
}

/* The box is as wide as the widest line. A centered text has one slash more than it has lines. */
void text_box_measure(TextBox *box) {
    s8 text[100];
    s16 widest;
    s16 lines;
    s16 line_width;
    s16 letters;
    s16 most_letters; /* counted, but never used */
    s16 centered;
    s16 line_height;
    s16 overlap;
    u8 font;
    s16 space;
    s16 i;
    u8 glyph;
    s32 width;

    widest = 0;
    lines = 0;
    line_width = 0;
    letters = 0;
    most_letters = 0;
    centered = 0;
    font = box->font;
    TAKE_FONT_SIZES(font, line_height, overlap, space)
    memcpy(text, box->text, sizeof box->text);
    if (text[0] != 0) {
        for (i = 0; text[i] != 0; i++) {
            if (text[i] == '/') {
                lines++;
                centered = 1;
                if (line_width > widest)
                    widest = line_width;
                if (letters > most_letters)
                    most_letters = letters;
                line_width = 0;
                letters = 0;
                glyph = 0;
            } else if (text[i] == ' ') {
                glyph = 0;
                line_width += space;
                letters++;
            } else {
                glyph = text_glyph_of_char(text[i]);
            }
            if (glyph != 0) {
                width = WIDTH_OF_LETTER(font, glyph);
                width -= overlap;
                letters++;
                line_width += width;
            }
        }
        if (lines == 0) {
            widest = line_width;
            lines++;
        } else {
            lines--;
        }
        if (centered)
            box->x = box->text_x - (widest >> 1);
        else
            box->x = box->text_x;
        box->w = widest + 2;
        box->y = box->text_y - line_height + 2;
        box->h = lines * line_height - 2;
    }
}

/* Puts the name of a button into a help text. choice is a setting from button_config. With pos 255 the letter
   replaces the last dollar sign of the text. */
void text_put_button_letter(s8 *text, s16 choice, s16 pos) {
    s8 i;

    if (pos == 255) {
        for (i = 0; text[i]; i++)
            if (text[i] == '$')
                pos = i;
    }
    if (pos == 255)
        return;
    switch (choice) {
    case 0:
        text[pos] = 'a';
        break;
    case 1:
        text[pos] = 'b';
        break;
    case 2:
        text[pos] = 'c';
        break;
    case 3:
        text[pos] = 'x';
        break;
    case 6:
        text[pos] = 'y';
        break;
    case 7:
        text[pos] = 'z';
        break;
    }
}
