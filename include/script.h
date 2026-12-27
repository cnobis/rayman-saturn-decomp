/* Scripts are bytecode in the level file: an opcode, its operands, the next opcode. */
#ifndef SCRIPT_H
#define SCRIPT_H

#include "object.h"

/* The first five, COMMAND_SPEEDS and COMMAND_NONE stay in o->command for the number of frames in their first operand,
   and the object's update function carries them out. The others are executed at once. BY_TABLE opcodes look up their
   label in script_labels, the plain ones search the script for it. */
enum {
    COMMAND_GO_LEFT = 0,
    COMMAND_GO_RIGHT = 1,
    COMMAND_WAIT = 2,
    COMMAND_GO_UP = 3,
    COMMAND_GO_DOWN = 4,
    COMMAND_SET_STEP = 5,
    COMMAND_SKIP = 6,            /* as many commands as the operand says */
    COMMAND_7 = 7,               /* lasts like the first five (meaning unknown) */
    COMMAND_SET_STATE = 8,
    COMMAND_REPEAT_BEGIN = 9,
    COMMAND_REPEAT_END = 10,
    COMMAND_LABEL = 11,
    COMMAND_JUMP = 12,
    COMMAND_CALL = 13,           /* until COMMAND_RETURN */
    COMMAND_RETURN = 14,
    COMMAND_JUMP_IF_TRUE = 15,   /* by the last test */
    COMMAND_JUMP_IF_FALSE = 16,
    COMMAND_TEST = 17,
    COMMAND_SET_TEST = 18,       /* sets the test result directly */
    COMMAND_PLAY_ANIMATION = 19, /* turns into COMMAND_WAIT for that many runs */
    COMMAND_SPEEDS = 20,         /* in timer and link */
    COMMAND_SET_X = 21,
    COMMAND_SET_Y = 22,
    COMMAND_JUMP_BY_TABLE = 23,
    COMMAND_JUMP_BY_TABLE_2 = 24,
    COMMAND_CALL_BY_TABLE = 25,
    COMMAND_JUMP_BY_TABLE_IF_TRUE = 26,
    COMMAND_JUMP_BY_TABLE_IF_FALSE = 27,
    COMMAND_JUMP_BY_TABLE_IF_TRUE_2 = 28,
    COMMAND_JUMP_BY_TABLE_IF_FALSE_2 = 29,
    COMMAND_NONE = 30,           /* also for objects without a script */
    COMMAND_SKIP_IF_TRUE = 31,
    COMMAND_SKIP_IF_FALSE = 32,
    COMMAND_END = 33             /* restarts the script */
};

/* Common to most walkers. All other label numbers are private to a type. */
enum {
    LABEL_GO_LEFT = 2,
    LABEL_GO_RIGHT = 3
};

/* No label chosen */
#define NO_LABEL 255

/* objects/script.c */
u8 script_skip_command(Object *o);
void script_update(Object *o);
void script_go_to_label(Object *o, u8 label, u8 run);
void script_call_label(Object *o, u8 label, u8 run);

#endif
