/* The VDP1 command list is double buffered: the chip draws one list while the CPU writes the other.

   Everything drawn between draw_list_begin and draw_list_end is appended at vdp1_command_cursor. The VDP1 always starts
   at offset 0 of its memory, which holds a clipping command, an origin command and then the first list. To show the
   second list, draw_list_end turns the clipping command into a jump. The jump bypasses the origin command, and the VDP1
   goes on using the origin of the previous frame.

   The slave CPU writes a third list with the drifting dots. The distant ones are called as a subroutine before the
   objects are drawn, and the near ones are chained to the end of the frame's list. */
#include "common.h"
#include "effects.h"
#include "graphics.h"
#include "lib/libc.h"

/* Offsets in VDP1 memory */
#define FIRST_LIST (2 * CMD_BYTES)
#define SECOND_LIST 0x1800
#define SECOND_LIST_FAR 0x7D000 /* while draw_list_second_far is set */

/* Templates that are copied into the lists */
enum {
    MODEL_CLIPPING,
    MODEL_ORIGIN,
    MODEL_END
};
extern DrawCommand draw_list_models[3];
#define MODEL_WORD(MODEL, WORD) ((s16 *)draw_list_models)[(MODEL) * CMD_WORDS + (WORD)]

extern s8 draw_list_back;           /* the list being written (0 or 1) */
extern s16 dots_call_link;          /* link word for the distant dots */
extern s16 dots_end_jump_words[2];  /* control and link word of the jump to the near dots */
extern s16 draw_lists_closed_count; /* never read */

void draw_list_terminate(void);

/* Fills the 192 slots in front of the second list, and as many behind, with commands that draw nothing. Only
   draw_lists_reset uses it, and nothing calls that. */
void draw_lists_init(void) {
    s16 *first_list;
    s16 *second_list;
    u8 i;

    first_list = (s16 *)vdp1_memory_address;
    first_list[CMD_CONTROL] = MODEL_WORD(MODEL_CLIPPING, CMD_CONTROL);
    first_list[CMD_LINK] = MODEL_WORD(MODEL_CLIPPING, CMD_LINK);
    second_list = (s16 *)(vdp1_memory_address + SECOND_LIST);
    second_list[CMD_CONTROL] = MODEL_WORD(MODEL_CLIPPING, CMD_CONTROL);
    second_list[CMD_LINK] = MODEL_WORD(MODEL_CLIPPING, CMD_LINK);
    for (i = 1; i < SECOND_LIST / CMD_BYTES; i++) {
        first_list += CMD_WORDS;
        first_list[CMD_CONTROL] = MODEL_WORD(MODEL_ORIGIN, CMD_CONTROL);
        first_list[CMD_LINK] = MODEL_WORD(MODEL_ORIGIN, CMD_LINK);
        first_list[CMD_MODE] = MODE_256_COLORS;
        second_list += CMD_WORDS;
        second_list[CMD_CONTROL] = MODEL_WORD(MODEL_ORIGIN, CMD_CONTROL);
        second_list[CMD_LINK] = MODEL_WORD(MODEL_ORIGIN, CMD_LINK);
        second_list[CMD_MODE] = MODE_256_COLORS;
    }
}

void draw_lists_reset(void) {
    memcpy((void *)vdp1_memory_address, draw_list_models, sizeof draw_list_models);
    frame_change_wait();
    frame_change_wait();
    draw_lists_init();
}

void draw_list_begin_far(void) {
    if (draw_list_back)
        vdp1_command_cursor = vdp1_memory_address + SECOND_LIST_FAR;
    else
        vdp1_command_cursor = vdp1_memory_address + FIRST_LIST;
}

void draw_list_begin(void) {
    if (draw_list_second_far)
        draw_list_begin_far();
    else if (draw_list_back)
        vdp1_command_cursor = vdp1_memory_address + SECOND_LIST;
    else
        vdp1_command_cursor = vdp1_memory_address + FIRST_LIST;
}

void draw_list_add_dots_call(void) {
    DrawCommand *command = COMMAND;

    command->control = JUMP_SKIP | JUMP_CALL;
    command->link = dots_call_link;
    command->color = 0;
    command->character = 0;
    command->size = 0;
    vdp1_command_cursor = (s32)(command + 1);
}

void draw_list_terminate(void) {
    DrawCommand *command;

    if (dots_drawing_on == 1) {
        command = COMMAND;
        command->control = dots_end_jump_words[0];
        command->link = dots_end_jump_words[1];
    } else {
        command = COMMAND;
        command->control = draw_list_models[MODEL_END].control;
        command->link = draw_list_models[MODEL_END].link;
    }
    vdp1_command_cursor += CMD_BYTES;
    draw_lists_closed_count++;
}

/* Points the VDP1 at the list just written and makes the other one the back list. */
#define SWAP_LISTS(SECOND_OFFSET) \
    if (draw_list_back) { \
        draw_list_models[MODEL_CLIPPING].control = SET_SYSTEM_CLIPPING | JUMP_ASSIGN; \
        draw_list_models[MODEL_CLIPPING].link = IN_COMMAND(SECOND_OFFSET); \
        memcpy((void *)vdp1_memory_address, &draw_list_models[MODEL_CLIPPING], CMD_BYTES); \
    } else { \
        draw_list_models[MODEL_CLIPPING].control = SET_SYSTEM_CLIPPING; \
        draw_list_models[MODEL_CLIPPING].link = IN_COMMAND(SECOND_OFFSET); \
        memcpy((void *)vdp1_memory_address, &draw_list_models[MODEL_CLIPPING], CMD_BYTES); \
        memcpy((void *)(vdp1_memory_address + CMD_BYTES), &draw_list_models[MODEL_ORIGIN], CMD_BYTES); \
    } \
    draw_list_back = 1 - draw_list_back;

/* No value is returned, but some callers were compiled as if there were one. */
s32 draw_list_end(void) {
    if (draw_list_second_far) {
        draw_list_end_far();
    } else {
        draw_list_terminate();
        SWAP_LISTS(SECOND_LIST)
    }
}

s32 draw_list_end_far(void) {
    draw_list_terminate();
    SWAP_LISTS(SECOND_LIST_FAR)
}
