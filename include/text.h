#ifndef TEXT_H
#define TEXT_H

#include "object.h"
#include "types.h"

typedef struct {
    SpriteInfo *sprites;
    u32 texture; /* address of the pixels in VDP1 memory */
    u8 count;
    u8 unused[3];
} FontData;

/* Slashes separate the lines of a centered text (see text/draw.c) */
typedef struct {
    u8 text[64];
    s16 x;          /* the box */
    s16 y;
    s16 w;
    s16 h;
    s16 text_x;     /* start of the text */
    s16 text_y;
    u8 font;        /* 0 to 2 (the largest first) */
    u8 boxed;
    u8 boxed_empty; /* no effect */
    u8 color;
} TextBox;

typedef struct {
    u8 *text;
    s16 x;
    s16 y;
    u8 font;
    u8 wait; /* distance to the next line (255 after the last, see credits_update) */
    u8 color;
    u8 unk_B;
} CreditsLine;

/* box_draw_clipped only draws BOX_FILLED. */
enum {
    BOX_EMPTY = 254,
    BOX_FILLED = 255
};

/* Font metrics in pixels. OVERLAP is taken off the width of every letter. */
#define TAKE_FONT_SIZES(FONT, LINE_HEIGHT, OVERLAP, SPACE) \
    if ((FONT) == 2) { \
        LINE_HEIGHT = 15; \
        OVERLAP = 1; \
        SPACE = 8; \
    } else if ((FONT) == 1) { \
        LINE_HEIGHT = 23; \
        OVERLAP = 3; \
        SPACE = 10; \
    } else { \
        LINE_HEIGHT = 36; \
        OVERLAP = 3; \
        SPACE = 12; \
    }

/* For text_pairs_frame */
#define SECONDS_PER_PAIR 5

/* For level_text_first_index and level_text_second_index */
#define NO_TEXT_LINE 255

extern FontData large_font_sprites; /* fonts 0 and 1 */
extern FontData small_font_sprites; /* font 2 */
extern u8 text_language;

extern TextBox text_lines[10]; /* unused lines have an empty text */
#define SET_LINE(LINE, TEXT) memcpy(text_lines[LINE].text, TEXT, sizeof TEXT)
/* First line of the pair that text_pairs_frame shows. fairy_update sets it to 1 while the previous line sinks off the
   screen. */
extern u8 first_text_line;
extern u8 text_screen_requested; /* runs text_pairs_run */

/* The object that uncovers the lines of the fairy */
extern s16 text_runner_id;

extern CreditsLine credits_lines[135];
extern u8 credits_first;  /* the lines on the screen */
extern u8 credits_last;
extern u8 text_page_over; /* only set by the unused text pages */

/* Countdown after a game over (255 while there is none). text_pairs_frame counts the seconds of a pair with it. */
extern s16 countdown_seconds;

/* text/number_to_text.c */
void number_to_text(s16 number, u8 *text, s16 base);

/* text/draw.c */
void box_draw_clipped(s16 x, s16 y, s16 w, s16 h, u8 type, u8 unused);
s16 font_letter_width(u8 font, s16 letter);
void text_draw(s8 *text, s16 x, s16 y, u8 font, u8 color);
void text_draw_running_colors(s8 *text, s16 x, s16 y, u8 font, u8 color);
void text_draw_wave(s8 *text, s16 x, s16 y, s16 phase, u8 font);
void text_line_draw(TextBox *line);

/* text/level_lines_draw.c */
void level_text_draw(void);

/* text/layout.c */
void text_boxes_clear(void);
u8 text_glyph_of_char(s8 character);
void text_glyph_shift_font1(u8 font, u8 *glyph);
s16 text_line_width(s8 *text, s16 i, s16 space, s16 overlap, u8 font);
void text_box_measure(TextBox *box);
void text_put_button_letter(s8 *text, s16 choice, s16 pos);

/* text/line_pairs.c */
s32 text_pairs_frame(void);
void text_pairs_run(void);

/* text/screens.c */
void level_start_texts_init(void);
void credits_reset(void);
void credits_update(void);
void player_alone_screen_init(void);
void player_alone_screen_update(void);

/* text/level_lines.c */
void player_set_vehicle_wanted(void);
void level_texts_init(void);

#endif
