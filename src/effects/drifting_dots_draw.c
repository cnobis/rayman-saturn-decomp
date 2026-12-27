/* The dots lie at eight depths (0 is the nearest). Farther ones have smaller shapes.

   The slave CPU fills in a command list that only the dots use. The first part takes depths 3 to 7 and is called from
   the frame's list before the objects. The part for depths 0 to 2 is chained to the end of it. */
#include "common.h"
#include "arithmetic.h"
#include "draw_command.h"
#include "effects.h"
#include "game.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"

/* Ten sprites of 8 by 8 pixels (one byte per pixel). The offsets are in VDP1 memory. */
#define SHAPES 0x6D700
#define SHAPE_BYTES 64

#define LIST 0x6D980
#define LIST_COMMANDS 520
#define NEAR_LIST_FIRST 420 /* start of the near part */

/* Returns to the frame's list without drawing */
#define CONTROL_RETURN (JUMP_SKIP | JUMP_RETURN)

extern u16 dots_list_buffer[LIST_COMMANDS * CMD_WORDS]; /* built here, then copied to VDP1 memory */
extern u16 dots_command_model[CMD_WORDS];               /* 8 by 8 pixels, 256 colors */
extern u16 dots_last_command_model[CMD_WORDS];
extern u32 dots_list_address;                           /* address of LIST */
extern s16 dots_listed_count;                           /* in the current part */

void dots_copy_shape(u8 *target, u8 *source) {
    u8 i;

    for (i = 0; i < SHAPE_BYTES; i++) {
        target[i] = source[i];
    }
}

/* Draws the shapes pixel by pixel from the smallest to the largest. The index into cell is row * 8 + column. Each shape
   starts from the previous one and only sets what changes. */
void dots_write_shapes(void) {
    u8 cell[SHAPE_BYTES];
    u8 *target = (u8 *)(VDP1_MEMORY + SHAPES);
    u16 i;

    for (i = 0; i < SHAPE_BYTES; i++)
        cell[i] = 0;
    cell[1] = 6;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = 7;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = 4;
    cell[8] = 5;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[0] = 6;
    cell[1] = cell[8] = 7;
    cell[9] = 8;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[0] = 0;
    cell[1] = cell[8] = cell[10] = cell[17] = 6;
    cell[9] = 8;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = cell[10] = 2;
    cell[8] = cell[17] = 3;
    cell[2] = 4;
    cell[9] = 5;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = cell[8] = 0;
    cell[2] = cell[11] = 2;
    cell[3] = cell[9] = cell[18] = 3;
    cell[10] = cell[16] = cell[25] = 4;
    cell[17] = 5;
    cell[24] = 6;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[3] = 0;
    cell[24] = 0;
    cell[1] = cell[2] = cell[8] = cell[11] = cell[16] = cell[19] = cell[25] = cell[26] = 6;
    cell[9] = cell[10] = cell[17] = cell[18] = 7;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = cell[2] = cell[8] = cell[11] = cell[16] = cell[19] = cell[25] = cell[26] = 6;
    cell[9] = cell[10] = cell[17] = cell[18] = 8;
    dots_copy_shape(target, cell);
    target += SHAPE_BYTES;
    cell[1] = cell[8] = 0;
    cell[2] = cell[3] = cell[16] = cell[21] = cell[24] = cell[29] = cell[42] = cell[43] = 6;
    cell[9] = cell[12] = cell[33] = cell[36] = 7;
    cell[10] = cell[11] = cell[17] = cell[18] = cell[19] = cell[20] = 8;
    cell[25] = cell[26] = cell[27] = cell[28] = cell[34] = cell[35] = 8;
    dots_copy_shape(target, cell);
}

/* Prepares the commands, so that a frame only fills in control, character and position. There are 412 far dots and
   100 near ones, but the near part begins at NEAR_LIST_FIRST and not at 412. The last eight commands are therefore
   never initialized and are copied as they happen to be. */
void dots_init_list(void) {
    u16 i;

    for (i = 0; i < 412; i++)
        memcpy(&dots_list_buffer[i * CMD_WORDS], dots_command_model, CMD_BYTES);
    for (i = 412; i < 512; i++) {
        memcpy(&dots_list_buffer[i * CMD_WORDS], dots_last_command_model, CMD_BYTES);
        dots_list_buffer[i * CMD_WORDS] = END_OF_LIST;
    }
    dots_list_buffer[CMD_CONTROL] = CONTROL_RETURN;
    dots_list_buffer[CMD_LINK] = 4;
    memcpy((void *)(VDP1_MEMORY + LIST), dots_list_buffer, LIST_COMMANDS * CMD_BYTES);
}

/* "first" is the start of the part. Dots in row 0 or column 0 are dropped as well. */
void dots_add(u16 x, u16 y, u16 first, u8 shape) {
    DrawCommand *command;
    u16 count;
    s32 index;
    u32 list;

    if (x <= 319 && x != 0 && y <= 223 && y != 0) {
        count = dots_listed_count;
        index = count + first;
        list = dots_list_address;
        command = (DrawCommand *)(index * CMD_BYTES + list);
        command->control = DRAW_SPRITE;
        command->character = (s32)(shape * SHAPE_BYTES + SHAPES) >> 3;
        command->x = x;
        command->y = y;
        dots_listed_count = count + 1;
    }
}

#define ADD_DEPTH(FIRST_COMMAND, SHAPE) \
    for (i = first; i < last; i++) { \
        dots_add((dot->x * scale >> 8) + shift_x, (dot->y * scale >> 8) + shift_y, FIRST_COMMAND, SHAPE); \
        dot++; \
    }

/* Behind the objects. The scaling origin is shared with everything else that is scaled and has to be restored. */
void dots_draw_far(void) {
    s16 shrink;
    s16 shift_x;
    s16 left;
    s16 depth;
    s16 saved_x;
    s16 saved_y;
    s16 last;
    s16 shift_y;
    s16 scale;
    s16 first;
    s16 i;
    DriftingDot *dot;

    dots_listed_count = 0;
    saved_x = scale_origin_x;
    saved_y = scale_origin_y;
    scale_set_origin(DOTS_VANISHING_X, DOTS_VANISHING_Y);
    for (left = 6, depth = 3, shrink = DOTS_DEPTH_STEP; shrink < 6 * DOTS_DEPTH_STEP;
         depth++, shrink += DOTS_DEPTH_STEP) {
        left--;
        scale = 0x10000 / (shrink + 256);
        shift_x = scale_origin_x - scale_origin_x * scale / 256;
        shift_y = scale_origin_y - scale_origin_y * scale / 256;
        first = dots_depth_first[depth];
        dot = &drifting_dots[first];
        last = dots_shown_counts[depth] + first;
        if (current_world != WORLD_DREAM_FOREST) {
            if (left == 5) {
                ADD_DEPTH(0, 7)
            } else if (left == 4) {
                ADD_DEPTH(0, 4)
            } else if (left == 3) {
                ADD_DEPTH(0, 3)
            } else if (left == 2) {
                ADD_DEPTH(0, 1)
            } else {
                ADD_DEPTH(0, 0)
            }
        } else {
            if (left == 5) {
                ADD_DEPTH(0, 5)
            } else if (left > 2) {
                ADD_DEPTH(0, 2)
            } else {
                ADD_DEPTH(0, 0)
            }
        }
    }
    scale_origin_x = saved_x;
    scale_origin_y = saved_y;
    ((DrawCommand *)dots_list_address)[(u16)dots_listed_count].control = CONTROL_RETURN;
}

/* In front of the objects. Depths 0 and 1 have negative scales, so they are enlarged. */
void dots_draw_near(void) {
    s16 shrink;
    s16 shift_x;
    s16 depth;
    s16 saved_x;
    s16 saved_y;
    s16 last;
    s16 shift_y;
    s16 scale;
    s16 first;
    s16 i;
    DriftingDot *dot;

    dots_listed_count = 0;
    saved_x = scale_origin_x;
    saved_y = scale_origin_y;
    scale_set_origin(DOTS_VANISHING_X, DOTS_VANISHING_Y);
    for (depth = 0, shrink = DOTS_NEAREST_SCALE; shrink < DOTS_DEPTH_STEP; depth++, shrink += DOTS_DEPTH_STEP) {
        first = dots_depth_first[depth];
        dot = &drifting_dots[first];
        scale = 0x10000 / (shrink + 256);
        shift_x = scale_origin_x - scale_origin_x * scale / 256;
        shift_y = scale_origin_y - scale_origin_y * scale / 256;
        last = dots_shown_counts[depth] + first;
        if (current_world != WORLD_DREAM_FOREST) {
            if (depth == 0) {
                ADD_DEPTH(NEAR_LIST_FIRST, 9)
            } else {
                ADD_DEPTH(NEAR_LIST_FIRST, 8)
            }
        } else {
            ADD_DEPTH(NEAR_LIST_FIRST, 6)
        }
    }
    scale_origin_x = saved_x;
    scale_origin_y = saved_y;
    ((DrawCommand *)dots_list_address)[(u16)dots_listed_count + NEAR_LIST_FIRST].control = END_OF_LIST;
}
