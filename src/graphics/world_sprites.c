#include "common.h"
#include "graphics.h"
#include "lib/libc.h"

/* offset in VDP1 memory */
#define SMALL_SPRITE 0x43000

#define SIZE(WIDTH, HEIGHT) (((WIDTH) >> 3 << 8) + (HEIGHT))

extern u8 logo_small_sprite[40]; /* 16 by 5 pixels, 16 colors */

void logo_small_sprite_draw(s16 x, s16 y) {
    DrawCommand *command;

    memcpy((void *)(vdp1_memory_address + SMALL_SPRITE), logo_small_sprite, sizeof logo_small_sprite);
    command = COMMAND;
    command->control = DRAW_SPRITE;
    command->mode = MODE_16_COLORS;
    command->color = COLOR_OBJECTS;
    command->character = IN_COMMAND(SMALL_SPRITE);
    command->size = SIZE(16, 5);
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

/* 144 by 48 pixels (loaded by sega_picture_load) */
void sega_picture_draw(void) {
    DrawCommand *command = COMMAND;

    command->control = DRAW_SPRITE;
    command->mode = MODE_16_COLORS;
    command->color = COLOR_OBJECTS;
    command->character = IN_COMMAND(SEGA_PICTURE);
    command->size = SIZE(144, 48);
    command->x = 88;
    command->y = 96;
    vdp1_command_cursor = (s32)(command + 1);
}

/* Never called. Stretches a sprite of the common sheet over a parallelogram with a corner at (x, y). Its top edge is
   (top_dx, top_dy), its left edge (side_dx, side_dy). */
void sprite_draw_on_corners(SpriteInfo *sprite, s16 x, s16 y, s32 top_dx, s32 top_dy, s32 side_dx, s32 side_dy,
                            u8 flip) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_DISTORTED_SPRITE, sprite, COLOR_OBJECTS, PALETTE_OF(sprite) | COLOR_OBJECTS, COMMON_SPRITES)
    if (flip == 0) {
        command->x = x;
        command->y = y;
        command->x2 = x + top_dx;
        command->y2 = y + top_dy;
        command->x3 = x + top_dx + side_dx;
        command->y3 = y + top_dy + side_dy;
        command->x4 = x + side_dx;
        command->y4 = y + side_dy;
    } else {
        command->x2 = x;
        command->y2 = y;
        command->x = x + top_dx;
        command->y = y + top_dy;
        command->x4 = x + top_dx + side_dx;
        command->y4 = y + top_dy + side_dy;
        command->x3 = x + side_dx;
        command->y3 = y + side_dy;
    }
    vdp1_command_cursor += CMD_BYTES;
}

void world_sprite_draw(SpriteInfo *sprite, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE, sprite, COLOR_OBJECTS, PALETTE_OF(sprite) | COLOR_OBJECTS, WORLD_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

void world_sprite_draw_flipped(SpriteInfo *sprite, s16 x, s16 y) {
    DrawCommand *command;

    FILL_IN_SPRITE(DRAW_SPRITE | DRAW_FLIP_X, sprite, COLOR_OBJECTS, PALETTE_OF(sprite) | COLOR_OBJECTS,
                   WORLD_SPRITES)
    command->x = x;
    command->y = y;
    vdp1_command_cursor = (s32)(command + 1);
}

/* Fills with color 0 of color RAM, which is only drawn because of the mode bit. Text lines use it as a backdrop. */
void box_draw_filled(s32 x, s32 y, s32 w, s32 h) {
    s32 left = x, top = y;
    DrawCommand *command = COMMAND;

    command->control = DRAW_POLYGON;
    command->mode = MODE_256_COLORS | MODE_DRAW_TRANSPARENT;
    x += w;
    y += h;
    command->color = COLOR_PRIORITY_THIRD;
    command->x = left;
    command->y = top;
    command->x2 = x;
    command->y2 = top;
    command->x3 = x;
    command->y3 = y;
    command->x4 = left;
    command->y4 = y;
    vdp1_command_cursor = (s32)(command + 1);
}
