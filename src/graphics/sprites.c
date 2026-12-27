/* Appends sprites of the common sheet to the command list. The in_front variants lie above every layer, the others
   only above the tiles of the level. */
#include "common.h"
#include "graphics.h"

/* color RAM index of the 16 text palettes */
#define TEXT_COLORS 0x700

/* Corner N of the command (clockwise from the upper left). It receives the same corner of the sprite. */
#define CORNER_X(N) ((s16 *)command)[CMD_X1 + 2 * (N) - 2]
#define CORNER_Y(N) ((s16 *)command)[CMD_Y1 + 2 * (N) - 2]

/* The arguments name the corner of the sprite that goes to each corner of its rectangle on the screen. */
#define PLACE_CORNERS(UPPER_RIGHT, LOWER_RIGHT, LOWER_LEFT, UPPER_LEFT, WIDTH, HEIGHT) { \
    DrawCommand *command = COMMAND; \
    CORNER_X(UPPER_RIGHT) = x + (WIDTH); \
    CORNER_Y(UPPER_RIGHT) = y; \
    CORNER_X(LOWER_RIGHT) = x + (WIDTH); \
    CORNER_Y(LOWER_RIGHT) = y + (HEIGHT); \
    CORNER_X(LOWER_LEFT) = x; \
    CORNER_Y(LOWER_LEFT) = y + (HEIGHT); \
    CORNER_X(UPPER_LEFT) = x; \
    CORNER_Y(UPPER_LEFT) = y; \
}

/* Used for the frame around the world map. */
void sprite_draw_turned(SpriteInfo *s, s16 x, s16 y, u8 turn) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_DISTORTED_SPRITE, s, COLOR_OBJECTS, PALETTE_OF(s) | COLOR_OBJECTS, COMMON_SPRITES)
    switch (turn) {
    case 1: /* 90 degrees clockwise */
        PLACE_CORNERS(1, 2, 3, 4, s->height, s->width)
        break;
    case 2: /* 180 degrees */
        PLACE_CORNERS(4, 1, 2, 3, s->width, s->height)
        break;
    case 3: /* 90 degrees counterclockwise */
        PLACE_CORNERS(3, 4, 1, 2, s->height, s->width)
        break;
    case 4: /* keeps the corners of the command that was here before */
        break;
    case 5: /* mirrored about the diagonal from the upper left */
        PLACE_CORNERS(4, 3, 2, 1, s->height, s->width)
        break;
    case 7: /* mirrored about the other diagonal */
        PLACE_CORNERS(2, 1, 4, 3, s->height, s->width)
        break;
    case 6: /* upside down */
        PLACE_CORNERS(3, 2, 1, 4, s->width, s->height)
        break;
    }
    vdp1_command_cursor += CMD_BYTES;
}

void sprite_draw(SpriteInfo *s, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE, s, COLOR_OBJECTS, PALETTE_OF(s) | COLOR_OBJECTS, COMMON_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

/* color selects a text palette. It has no effect on sprites with 256 colors. */
void sprite_draw_in_color(s32 color, SpriteInfo *s, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE, s, TEXT_COLORS | COLOR_FRONT, ((color << 4) + TEXT_COLORS) | COLOR_FRONT,
                   COMMON_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

void sprite_draw_in_front(SpriteInfo *s, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE, s, COLOR_FRONT, PALETTE_OF(s) | COLOR_FRONT, COMMON_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

void sprite_draw_flipped(SpriteInfo *s, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE | DRAW_FLIP_X, s, COLOR_OBJECTS, PALETTE_OF(s) | COLOR_OBJECTS, COMMON_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

void sprite_draw_in_front_flipped(SpriteInfo *s, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE | DRAW_FLIP_X, s, COLOR_FRONT, PALETTE_OF(s) | COLOR_FRONT, COMMON_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}
