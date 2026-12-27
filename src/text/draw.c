/* Text drawing. There are three fonts, 0 being the largest, and fonts 0 and 1 share a sprite sheet. y is the
   baseline.

   A slash starts a new line that is centered on x, so centered texts begin and end with one. Among the first two
   characters it does not advance the baseline. */
#include "common.h"
#include "arithmetic.h"
#include "graphics.h"
#include "text.h"

extern u8 large_letter_widths[48];
extern u8 medium_letter_widths[52];
extern u8 small_letter_widths[51];

/* Palettes for text_draw_running_colors */
extern u8 text_colors_row_16[8];
extern u8 text_colors_row_32[8];
extern u8 text_colors_row_48[8];
extern u8 text_colors_row_64[8];
extern u8 text_colors_row_80[10];
extern u8 text_colors_start;      /* index of the first letter's color */
extern u8 text_colors_call_count; /* text_colors_start moves on every fifth call */

void box_draw_clipped(s16 x, s16 y, s16 w, s16 h, u8 type, u8 unused) {
    if (x < 0) {
        w = w + x;
        x = 0;
    } else if (x > SCREEN_WIDTH)
        x = SCREEN_WIDTH;
    if (x + w > SCREEN_WIDTH)
        w = SCREEN_WIDTH - x;
    if (y < 0) {
        h = h + y;
        y = 0;
    } else if (y > SCREEN_HEIGHT)
        y = SCREEN_HEIGHT;
    if (y + h > SCREEN_HEIGHT)
        h = SCREEN_HEIGHT - y;
    if (w > 0 && h > 0 && type == BOX_FILLED)
        box_draw_filled(x, y, w, h);
}

/* Never called. Numbers the digits differently from text_glyph_of_char. */
u8 letter_from_character_unused(s8 character) {
    u8 letter;

    if ((u8)(character - 'a') <= 25)
        letter = character - 'a' + 4;
    else if ((u8)(character - 'A') <= 25)
        letter = character - 'A' + 4;
    else if ((u8)(character - '0') <= 9)
        letter = character - '0' + 30;
    else {
        switch (character) {
        case '?':
            letter = 1;
            break;
        case '!':
            letter = 2;
            break;
        case '.':
            letter = 3;
            break;
        case ' ':
        default:
            letter = 0;
            break;
        }
    }
    return letter;
}

s16 letter_width_in_font(s16 letter, u8 font) {
    s16 width;

    switch (font) {
    case 2:
        width = small_letter_widths[letter];
        break;
    case 1:
        width = medium_letter_widths[letter];
        break;
    default:
        width = large_letter_widths[letter];
        break;
    }
    return width;
}

s16 font_letter_width(u8 font, s16 letter) {
    return letter_width_in_font(letter, font);
}

/* Never called. */
s16 text_width(s8 *text, u8 font) {
    s16 width = 0;
    s8 i;

    for (i = 0; text[i] != 0; i++)
        width += letter_width_in_font(text_glyph_of_char(text[i]), font);
    return width;
}

/* The loops of the next three functions. TAKE_CHARACTER moves the pen for a slash or a space and leaves the glyph to
   draw in "letter" (0 for none). */
#define TAKE_CHARACTER \
    if (text[i] == '/') { \
        pen_x = x - (text_line_width(text, i, space, overlap, font) >> 1); \
        if (i > 1) \
            baseline += line_height; \
        letter = 0; \
    } else if (text[i] == ' ') { \
        pen_x += space; \
        letter = 0; \
    } else { \
        letter = text_glyph_of_char(text[i]); \
    }

#define DRAW_LETTER(COLOR, DROP) \
    letter_width = font_letter_width(font, letter); \
    text_glyph_shift_font1(font, &letter); \
    switch (font) { \
    case 0: \
    case 1: \
        sprite = &large_font_sprites.sprites[letter]; \
        sprite_draw_in_color(COLOR, sprite, pen_x, baseline - sprite->height + (DROP)); \
        break; \
    case 2: \
        sprite = &small_font_sprites.sprites[letter]; \
        sprite_draw_in_color(COLOR, sprite, pen_x, baseline - sprite->height + (DROP)); \
        break; \
    default: \
        break; \
    } \
    pen_x += letter_width - overlap;

/* Without the cast of the color this compiles differently. */
void text_draw(s8 *text, s16 x, s16 y, u8 font, u8 color) {
    u8 letter;
    s16 line_height;
    s16 overlap;
    s16 space;
    s16 pen_x;
    s16 i;
    s16 letter_width;
    s16 baseline;
    SpriteInfo *sprite;

    letter = 0;
    TAKE_FONT_SIZES(font, line_height, overlap, space)
    pen_x = x;
    baseline = y;
    if (text[0] != 0) {
        for (i = 0; text[i] != 0; i++) {
            TAKE_CHARACTER
            if (letter != 0) {
                DRAW_LETTER((s16)color, 0)
            }
        }
    }
}

/* The letters cycle through a row of palettes that color selects. Every fifth call shifts the row by one, so the
   colors run along the text. All texts share the counter and speed each other up. */
void text_draw_running_colors(s8 *text, s16 x, s16 y, u8 font, u8 color) {
    u8 letter;
    u8 *colors;
    u8 next_color;
    s16 line_height;
    s16 overlap;
    s16 space;
    u8 color_count;
    s16 i;
    s16 letter_width;
    s16 baseline;
    SpriteInfo *sprite;
    s16 pen_x;

    letter = 0;
    switch (color) {
    case 32:
        colors = text_colors_row_32;
        color_count = 6;
        break;
    case 48:
        colors = text_colors_row_48;
        color_count = 6;
        break;
    case 64:
        colors = text_colors_row_64;
        color_count = 6;
        break;
    case 80:
        colors = text_colors_row_80;
        color_count = 10;
        break;
    case 16:
    default:
        colors = text_colors_row_16;
        color_count = 6;
        break;
    }
    TAKE_FONT_SIZES(font, line_height, overlap, space)
    pen_x = x;
    baseline = y;
    if (text_colors_start >= color_count)
        text_colors_start = 0;
    if (text[0] != 0) {
        next_color = text_colors_start;
        for (i = 0; text[i] != 0; i++) {
            TAKE_CHARACTER
            if (letter != 0) {
                if (colors) {
                    color = colors[next_color];
                    next_color++;
                    if (next_color >= color_count)
                        next_color = 0;
                }
                DRAW_LETTER(color, 0)
            }
        }
        if (text_colors_call_count == 5) {
            if (++text_colors_start >= color_count)
                text_colors_start = 0;
            text_colors_call_count = 0;
        }
        text_colors_call_count++;
    }
}

/* Every letter hangs up to 16 pixels below its place, an eighth of a wave after the previous one. The caller advances
   phase. */
void text_draw_wave(s8 *text, s16 x, s16 y, s16 phase, u8 font) {
    u8 letter;
    s16 letter_width;
    s16 line_height;
    s16 overlap;
    s16 space;
    s16 pen_x;
    s16 i;
    s16 baseline;
    SpriteInfo *sprite;

    letter = 0;
    TAKE_FONT_SIZES(font, line_height, overlap, space)
    pen_x = x;
    baseline = y;
    if (text[0] != 0) {
        for (i = 0; text[i] != 0; i++) {
            TAKE_CHARACTER
            if (letter != 0) {
                DRAW_LETTER(11, signed_shift_right(__builtin_abs(cosine_table[(phase + (i << 5)) % 257]), 5))
            }
        }
    }
}

/* The box extends 3 pixels beyond the text on both sides. boxed_empty has no visible effect because BOX_EMPTY draws
   nothing. */
void text_line_draw(TextBox *line) {
    s16 x = line->x;
    s16 y = line->y;
    s16 w = line->w;
    s16 h = line->h;

    if (line->boxed)
        box_draw_clipped(x - 3, y, w + 6, h, BOX_FILLED, line->boxed_empty);
    else if (line->boxed_empty)
        box_draw_clipped(x - 3, y, w + 6, h, BOX_EMPTY, line->boxed_empty);
    text_draw((s8 *)line->text, line->text_x, line->text_y, line->font, line->color);
}
