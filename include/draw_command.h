/* VDP1 drawing commands */
#ifndef DRAW_COMMAND_H
#define DRAW_COMMAND_H

#include "types.h"

/* Offsets in halfwords for code that treats a command as an array */
enum {
    CMD_CONTROL,
    CMD_LINK,
    CMD_MODE,
    CMD_COLOR,
    CMD_CHARACTER,
    CMD_SIZE,
    CMD_X1,
    CMD_Y1,
    CMD_X2,
    CMD_Y2,
    CMD_X3,
    CMD_Y3,
    CMD_X4,
    CMD_Y4,
    CMD_GOURAUD,
    CMD_WORDS = 16,
    CMD_BYTES = 32
};

/* link, character and gouraud are offsets in VDP1 memory divided by 8 (see IN_COMMAND). The high byte of size is the
   width divided by 8, the low byte the height. The corners run clockwise from the upper left. A plain sprite uses only
   the first. */
typedef struct {
    s16 control;
    s16 link;
    s16 mode;
    s16 color;
    s16 character;
    s16 size;
    s16 x;
    s16 y;
    s16 x2;
    s16 y2;
    s16 x3;
    s16 y3;
    s16 x4;
    s16 y4;
    s16 gouraud;
    s16 unused;
} DrawCommand;

/* Control word */
enum {
    DRAW_SPRITE = 0,
    DRAW_DISTORTED_SPRITE = 2,
    DRAW_POLYGON = 4,
    DRAW_FLIP_X = 16,
    DRAW_FLIP_Y = 32,
    SET_SYSTEM_CLIPPING = 9,
    JUMP_ASSIGN = 0x1000, /* continues at link */
    JUMP_CALL = 0x2000,
    JUMP_RETURN = 0x3000, /* to the command after the call */
    JUMP_SKIP = 0x4000,   /* modifier: jump without executing this command */
    END_OF_LIST = 0x8000
};

#define IN_COMMAND(OFFSET) ((OFFSET) >> 3)

/* Mode word. Every mode but the last includes bit 7, which disables end codes, so a pixel of any value is drawn. */
enum {
    MODE_16_COLORS = 128,
    MODE_256_COLORS = 160,
    MODE_RGB = 168,
    MODE_RGB_GOURAUD = 172,
    MODE_DRAW_TRANSPARENT = 64 /* modifier: draws pixels of value 0 too */
};

/* Color word of a sprite with 16 or 256 colors: a color RAM index in the low 11 bits, then two bits that select a VDP2
   color calculation ratio and three that select a priority register. RGB sprites have no such bits and always use the
   first of each. */
enum {
    COLOR_RATIO_SECOND = 0x800,
    COLOR_PRIORITY_SECOND = 0x2000, /* above every scroll layer: text and status display */
    COLOR_PRIORITY_THIRD = 0x4000,  /* above the tiles: objects */
    COLOR_FRONT = COLOR_PRIORITY_SECOND | COLOR_RATIO_SECOND,
    COLOR_OBJECTS = COLOR_PRIORITY_THIRD | COLOR_RATIO_SECOND
};

/* Bits of the color word that select the palette of a 16-color sprite */
#define PALETTE_OF(SPRITE) ((SPRITE)->palette << 4)

/* Offsets of the sprite sheets in VDP1 memory. The common one is loaded once, the world's own with each world. */
#define COMMON_SPRITES 0x3000
#define WORLD_SPRITES 0x38D40
#define SEGA_PICTURE 0x43040

/* The next free command. vdp1_command_cursor is declared in graphics.h. */
#define COMMAND ((DrawCommand *)vdp1_command_cursor)

/* Sets everything but the position and leaves the command in the caller's variable "command". SHEET is COMMON_SPRITES
   or WORLD_SPRITES. */
#define FILL_IN_SPRITE(CONTROL, SPRITE, COLOR_FOR_256, COLOR_FOR_16, SHEET) \
    { \
        DrawCommand *start = COMMAND; \
        start->control = CONTROL; \
        if ((SPRITE)->color_type == 3) { \
            start->mode = MODE_256_COLORS; \
            start->color = COLOR_FOR_256; \
        } else { \
            start->mode = MODE_16_COLORS; \
            start->color = COLOR_FOR_16; \
        } \
    } \
    command = COMMAND; \
    command->character = IN_COMMAND((SPRITE)->pixels + (SHEET)); \
    command->size = (((SPRITE)->stored_width >> 3) << 8) + (SPRITE)->height;

#endif
