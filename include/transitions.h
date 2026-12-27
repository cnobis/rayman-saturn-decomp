/* Screen transitions. When a level ends or a vignette has been on display, the visible screen is rebuilt in software
   as an image in 15-bit color (transitions/picture.c) and cut into pieces (transitions/pieces.c). Every piece is a
   distorted sprite with a command of its own, and a transition is an animation of the corners of these sprites.

   Transitions run before the world map and in level_load, while the drive reads the files of the level. */
#ifndef TRANSITIONS_H
#define TRANSITIONS_H

#include "draw_command.h"
#include "sound.h"
#include "types.h"

/* transition_picture_type. The first value is for the vignette of a world. The next five describe what the screen of
   a finished level consists of. */
enum {
    TRANSITION_FROM_VIGNETTE = 0,
    TRANSITION_BACKGROUND_ALONE = 1, /* background without tiles */
    TRANSITION_BACKGROUND_WHOLE = 2, /* background and tiles */
    TRANSITION_BACKGROUND_BANDS = 3, /* bands that scroll separately, and tiles */
    TRANSITION_BACKGROUND_MIXED = 4, /* background blended over the sprites, and tiles */
    TRANSITION_BANDS_ALONE = 5,      /* bands without tiles */
    TRANSITION_VIGNETTE_SHOWN = 10   /* replaces TRANSITION_FROM_VIGNETTE after the first frame */
};

extern s16 transition_requested;
extern u8 transition_forbidden;  /* always 0. Other values suppress the transition at the end of a world. */
extern u16 transition_picture_type;
extern s16 transition_fade_step; /* per frame (added to all three color offsets) */

/* The image is larger than the screen, so that tiles can be copied whole even if an edge of the screen cuts them. The
   margin is 16 pixels at the left, top and bottom and 48 at the right. */
#define IMAGE_WIDTH 384
#define IMAGE_HEIGHT 256
#define IMAGE_BORDER 16
#define IMAGE_SCREEN_START (IMAGE_BORDER * IMAGE_WIDTH + IMAGE_BORDER) /* the upper left corner of the screen */
extern u16 *transition_image_buffer;
extern u16 *transition_image_pointer;

/* Palettes for building the image */
extern u16 *transition_tile_colors;
extern u16 *transition_colors_0; /* by palette number */
extern u16 *transition_colors_1;
extern u16 *transition_colors_2;
extern u16 *transition_colors_3;
extern u16 *transition_colors_4;
extern u16 *transition_colors_7;

/* 15-bit color with red in the lowest bits. DIRECT_COLOR distinguishes it from a palette index. */
#define DIRECT_COLOR 0x8000
#define RED(PIXEL) ((PIXEL) & 31)
#define GREEN(PIXEL) (((PIXEL) >> 5) & 31)
#define BLUE(PIXEL) (((PIXEL) >> 10) & 31)

/* Variables of BLEND_PIXEL */
extern s16 blend_new_red;
extern s16 blend_new_green;
extern s16 blend_new_blue;
extern s16 blend_old_red;  /* these also take the result */
extern s16 blend_old_green;
extern s16 blend_old_blue;
extern u8 blend_old_share; /* weight of the old pixel (in 1/32) */

#define BLEND_PIXEL(OLD, NEW) \
    blend_old_red = RED(OLD); \
    blend_old_green = GREEN(OLD); \
    blend_old_blue = BLUE(OLD); \
    blend_new_red = RED(NEW); \
    blend_new_green = GREEN(NEW); \
    blend_new_blue = BLUE(NEW); \
    blend_old_red = (blend_old_red * blend_old_share + blend_new_red * (32 - blend_old_share)) >> 5; \
    blend_old_green = (blend_old_green * blend_old_share + blend_new_green * (32 - blend_old_share)) >> 5; \
    blend_old_blue = (blend_old_blue * blend_old_share + blend_new_blue * (32 - blend_old_share)) >> 5; \
    OLD = (blend_old_blue << 10) + (blend_old_green << 5) + blend_old_red | DIRECT_COLOR;

extern u16 piece_rows;      /* the grid that the image is cut into */
extern u16 piece_columns;
extern u16 *piece_commands; /* in VDP1 memory */
/* x, y and depth of four corners per piece. Transitions with few pieces have their own layouts. */
extern s32 piece_corners[3480];
extern s16 piece_speeds[870]; /* x, y and depth */
extern s32 piece_angles[870]; /* around the three axes (256 to a turn) */
extern s16 piece_spins[870];  /* added to piece_angles */

/* CMD_ words of a command. The commands before the pieces set the clipping and the origin. */
#define COMMANDS_BEFORE_PIECES 2
#define COMMAND_WORD(NUMBER, WORD) piece_commands[(NUMBER) * CMD_WORDS + (WORD)]
#define PIECE_WORD(PIECE, WORD) piece_commands[(PIECE) * CMD_WORDS + (COMMANDS_BEFORE_PIECES * CMD_WORDS + (WORD))]

/* In transition_bounce this is the flat grid (11 rows of 21 points with x, y and depth). transition_fold_spin stores
   the x and y of its nine points. */
extern s32 transition_saved_points[693];
extern u16 bounce_screen_points[462]; /* x and y of the points of transition_bounce after projection */

/* Transitions are silent while a world is loaded. */
extern u8 transition_sound_number;  /* for effects with a series of notes */
extern s16 transition_sound_volume; /* 112, or 0 if the player has turned the sounds down */
extern u8 ripple_sound_turn;        /* only every second wave makes a sound */

#define TRANSITION_IS_SILENT \
    (transition_picture_type == TRANSITION_FROM_VIGNETTE || transition_picture_type == TRANSITION_VIGNETTE_SHOWN)

/* Notes that trigger the sound effects */
enum {
    KEY_FALL_FIRST = 78,
    KEY_FALL_LAST = 79,
    KEY_BOUNCE = 80,
    KEY_RIPPLE_FIRST = 81,
    KEY_RIPPLE_LAST = 85,
    KEY_SHATTER = 86,
    KEY_STACK = 87,
    KEY_OPEN = 88, /* also starts transition_bounce */
    KEY_FOLD = 89
};

/* 64 is the center between left and right. */
#define PLAY_TRANSITION_KEY(KEY, LEVEL) sound_note_on(0, 0, 0, KEY, -1, LEVEL, 64)

/* Scaled by 256. A turn has 256 steps. ANGLE must not be negative. */
#define SINE(ANGLE) sine_table[(ANGLE) % 256]

#define BLACKEN_SPRITES() vdp2_set_color_offset(0, LAYER_SPRITES, -255, -255, -255)

/* Numbers for transition_show */
enum {
    SHOW_ROLL_UP = 2,
    SHOW_ROLL_LEFT = 3,
    SHOW_OPEN_MIDDLE = 5,
    SHOW_FOLD_AND_SPIN = 6,
    SHOW_SHATTER = 11, /* also any number that is not listed */
    SHOW_TUMBLE = 13,
    SHOW_STACK_AND_SPIN = 14,
    SHOW_RIPPLE = 15,
    SHOW_FALL_APART = 16,
    SHOW_BOUNCE = 17,
    SHOW_HOLD = 18     /* in neither of the lists for random choice */
};

/* Always 1. transition_roll_left passes it on to the VDP2. */
extern s16 transition_sprite_type;

/* transitions/cells.c */
void transition_darken(void);
void transition_choose_colors(void);
void transition_copy_cell(u16 *cell, u16 *image, u16 n);
void transition_copy_indexed_cell(u8 *cell, u16 *image, u16 n);
void transition_blend_cell(u16 *cell, u16 *image, u16 n);
void transition_copy_cell_wide_row(u16 *cell, u16 *image, u16 n);

/* transitions/pieces.c */
void transition_show_frame(void);
void transition_cut_picture(void);
void transition_restore_vdp1_memory(void);
void transition_shatter_update(u16 n);
void transition_ripple_init(u16 *rest, u16 *moved, u16 *rings);
void transition_ripple_update(u16 rest[][2], u16 moved[][2], u16 *rings, u16 *time, u16 *wave);
void transition_ripple_write_pieces(u16 *grid);
void transition_bounce_write_pieces(void);

/* transitions/picture.c */
void transition_draw_picture(u16 mode);
void transition_prepare_world_end(void);
void transition_prepare_next_level(void);

/* transitions/moves_2_to_14.c */
void transition_roll_up(void);
void transition_roll_left(void);
void transition_open_middle(void);
void transition_fold_and_spin(void);
void transition_shatter(void);
void transition_tumble(void);
void transition_stack_and_spin(void);

/* transitions/moves_15_to_18.c */
void transition_show(u16 transition);

#endif
