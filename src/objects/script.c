/* The script interpreter. A script is bytecode that tells an object where to walk, how long to wait and which state to
   take. The current opcode is in o->command, and the update function of the object's type acts on it.

   script_commands holds three functions per opcode. read loads the operands into the object, skip steps over them, run
   executes the command. Each leaves script_pos on the last byte of the command. run returns 1 if the next command
   follows in the same frame and 0 if the script pauses.

   Outside events such as a wall or the player make the object jump to a label with script_go_to_label. Labels are found
   by scanning the script. Only the BY_TABLE opcodes use the positions stored in script_labels. */
#include "common.h"
#include "object.h"
#include "script.h"

/* Conditions of COMMAND_TEST. The first five compare with a second operand. */
enum {
    TEST_FLIP = 0,
    TEST_CHANCE = 1,      /* true with a probability of 1 in operand + 1 */
    TEST_PLAYER_SIDE = 2, /* the flip that faces the player */
    TEST_STATE = 3,
    TEST_STEP = 4,
    TEST_NOTICED = 70,
    TEST_MARKED = 71,
    TEST_SCRIPT_OFF = 72
};

typedef u8 ScriptRoutine(Object *o);

typedef struct {
    ScriptRoutine *read;
    ScriptRoutine *skip;
    ScriptRoutine *run;
} ScriptCommand;

extern ScriptCommand script_commands[34];

#define LABEL_POSITION(o) (o)->script_labels[(o)->script_arg]

/* script_depth is -1 while the stack is empty. */
#define STACK_POSITION(o) (o)->script_stack[(o)->script_depth][0]
#define STACK_COUNT(o) (o)->script_stack[(o)->script_depth][1]

u8 script_read_command(Object *o);
void script_push_position(Object *o, u8 count);

void script_pop_position(Object *o) {
    o->script_pos = STACK_POSITION(o);
    o->script_depth--;
}

s16 script_signed_byte(u8 byte) {
    s16 signed_value;

    if (byte > 127) {
        signed_value = byte - 256;
    } else {
        signed_value = byte;
    }
    return signed_value;
}

u8 script_read_nothing(void) {
    return 0;
}

u8 script_read_byte(Object *o) {
    o->script_pos++;
    o->script_arg = o->script[o->script_pos];
    return 0;
}

u8 script_read_test(Object *o) {
    o->script_pos++;
    o->script_arg = o->script[o->script_pos];
    switch (o->script_arg) {
    case TEST_FLIP ... TEST_STEP:
        o->script_pos++;
        o->own_3C = o->script[o->script_pos];
        break;
    case TEST_NOTICED ... TEST_SCRIPT_OFF:
        break;
    }
    return 0;
}

/* A coordinate is stored as two signed bytes, value / 100 and the remainder. */
u8 script_read_position(Object *o) {
    o->script_pos++;
    o->script_arg = script_signed_byte(o->script[o->script_pos]);
    o->script_pos++;
    o->own_3E = script_signed_byte(o->script[o->script_pos]);
    return 0;
}

/* Duration, x speed and y speed */
u8 script_read_speeds(Object *o) {
    o->script_pos++;
    o->script_arg = o->script[o->script_pos];
    o->script_pos++;
    o->timer = script_signed_byte(o->script[o->script_pos]);
    o->script_pos++;
    o->link = script_signed_byte(o->script[o->script_pos]);
    return 0;
}

/* Loads the first command of the script in place of COMMAND_END. */
u8 script_read_end(Object *o) {
    o->script_pos = -1;
    script_read_command(o);
    return 1;
}

u8 script_skip_nothing(void) {
    return 0;
}

u8 script_skip_byte(Object *o) {
    o->script_pos += 1;
    return 0;
}

u8 script_skip_test(Object *o) {
    switch (o->script[++o->script_pos]) {
    case TEST_FLIP ... TEST_STEP:
        o->script_pos++;
        break;
    case TEST_NOTICED ... TEST_SCRIPT_OFF:
        break;
    }
    return 0;
}

u8 script_skip_position(Object *o) {
    o->script_pos += 2;
    return 0;
}

u8 script_skip_speeds(Object *o) {
    o->script_pos += 3;
    return 0;
}

/* Wrapping around lets a search find labels that lie before its starting point. */
u8 script_skip_end(Object *o) {
    o->script_pos = -1;
    script_skip_command(o);
    return 1;
}

/* Becomes a wait for script_arg runs of the animation. */
u8 script_run_play_animation(Object *o) {
    o->anim_change = 1;
    o->command = COMMAND_WAIT;
    o->script_arg = object_anim_frames_left(o, o->script_arg) - 1;
    return 0;
}

u8 script_run_table_call(Object *o) {
    script_push_position(o, 1);
    o->script_pos = LABEL_POSITION(o);
    return 1;
}

/* Also COMMAND_JUMP_BY_TABLE_2, the duplicate of COMMAND_JUMP_BY_TABLE. The conditional jumps below have duplicates
   with code of their own. */
u8 script_run_table_jump(Object *o) {
    o->script_pos = LABEL_POSITION(o);
    return 1;
}

u8 script_run_table_jump_if_true(Object *o) {
    if (o->flags & OBJ_SCRIPT_TEST)
        o->script_pos = LABEL_POSITION(o);
    return 1;
}

u8 script_run_table_jump_if_false(Object *o) {
    if (!(o->flags & OBJ_SCRIPT_TEST))
        o->script_pos = LABEL_POSITION(o);
    return 1;
}

u8 script_run_table_jump_if_true_2(Object *o) {
    if (o->flags & OBJ_SCRIPT_TEST)
        o->script_pos = LABEL_POSITION(o);
    return 1;
}

u8 script_run_table_jump_if_false_2(Object *o) {
    if (!(o->flags & OBJ_SCRIPT_TEST))
        o->script_pos = LABEL_POSITION(o);
    return 1;
}

/* For the opcodes that the type's update function carries out. */
u8 script_run_rest(Object *o) {
    return 0;
}

u8 script_run_set_x(Object *o) {
    o->x = o->script_arg * 100 + o->own_3E;
    return 1;
}

u8 script_run_set_y(Object *o) {
    o->y = o->script_arg * 100 + o->own_3E;
    return 1;
}

/* 0 because script_go_to_label has already run what follows the label. */
u8 script_run_jump(Object *o) {
    script_go_to_label(o, o->script_arg, 1);
    return 0;
}

u8 script_run_set_state(Object *o) {
    object_set_state(o, o->script_arg);
    o->speed_x = 0;
    o->speed_y = 0;
    return 1;
}

u8 script_run_set_step(Object *o) {
    object_set_step(o, o->script_arg);
    o->speed_x = 0;
    o->speed_y = 0;
    return 1;
}

u8 script_run_skip(Object *o) {
    s16 i, count;

    count = o->script_arg;
    for (i = 0; i < count; i++)
        script_skip_command(o);
    return 1;
}

u8 script_run_label(Object *o) {
    return 1;
}

u8 script_run_repeat_begin(Object *o) {
    script_push_position(o, o->script_arg);
    return 1;
}

u8 script_run_call(Object *o) {
    script_push_position(o, 1);
    script_go_to_label(o, o->script_arg, 1);
    return 0;
}

u8 script_run_return(Object *o) {
    script_pop_position(o);
    return 1;
}

u8 script_run_repeat_end(Object *o) {
    if (--STACK_COUNT(o) > 0)
        o->script_pos = STACK_POSITION(o);
    else
        o->script_depth--;
    return 1;
}

/* Unreachable, because script_read_end replaces the opcode. */
u8 script_run_end(Object *o) {
    o->script_pos = -1;
    return 1;
}

u8 script_run_jump_if_true(Object *o) {
    if (o->flags & OBJ_SCRIPT_TEST) {
        script_go_to_label(o, o->script_arg, 1);
        return 0;
    }
    return 1;
}

u8 script_run_jump_if_false(Object *o) {
    if (o->flags & OBJ_SCRIPT_TEST)
        return 1;
    script_go_to_label(o, o->script_arg, 1);
    return 0;
}

u8 script_run_skip_if_true(Object *o) {
    s16 i, count;

    if (o->flags & OBJ_SCRIPT_TEST) {
        count = o->script_arg;
        for (i = 0; i < count; i++)
            script_skip_command(o);
    }
    return 1;
}

u8 script_run_skip_if_false(Object *o) {
    s16 i, count;

    if (!(o->flags & OBJ_SCRIPT_TEST)) {
        count = o->script_arg;
        for (i = 0; i < count; i++)
            script_skip_command(o);
    }
    return 1;
}

u8 script_run_set_test_flag(Object *o) {
    OBJECT_FLAGS(o)->script_test = o->script_arg;
    return 1;
}

u8 script_run_test(Object *o) {
    u8 flip;

    switch (o->script_arg) {
    case TEST_NOTICED:
        if (object_player_in_zone(o))
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    case TEST_MARKED:
        if (OBJECT_FLAGS(o)->marked)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    case TEST_SCRIPT_OFF:
        if (!OBJECT_FLAGS(o)->script_on)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    case TEST_FLIP:
        if (OBJECT_FLAGS(o)->flip == o->own_3C)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    case TEST_CHANCE:
        if (random_up_to(o->own_3C))
            OBJECT_FLAGS(o)->script_test = 0;
        else
            OBJECT_FLAGS(o)->script_test = 1;
        break;
    case TEST_PLAYER_SIDE:
        /* Turn to the player for the comparison and back. */
        flip = OBJECT_FLAGS(o)->flip;
        object_face_player(o);
        if (OBJECT_FLAGS(o)->flip == o->own_3C)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        OBJECT_FLAGS(o)->flip = flip;
        break;
    case TEST_STATE:
        if (o->state == o->own_3C)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    case TEST_STEP:
        if (o->step == o->own_3C)
            OBJECT_FLAGS(o)->script_test = 1;
        else
            OBJECT_FLAGS(o)->script_test = 0;
        break;
    }
    return 1;
}

u8 script_read_command(Object *o) {
    o->command = o->script[++o->script_pos];
    return script_commands[o->command].read(o);
}

/* Like reading, this sets o->command. script_go_to_label depends on it. */
u8 script_skip_command(Object *o) {
    o->command = o->script[++o->script_pos];
    return script_commands[o->command].skip(o);
}

/* script_arg is the number of frames left for the current command. */
void script_update(Object *o) {
    if (o->script != 0) {
        if (OBJECT_FLAGS(o)->script_on && --o->script_arg == -1) {
            for (;;) {
                script_read_command(o);
                if (!script_commands[o->command].run(o))
                    break;
            }
        }
    } else
        o->command = COMMAND_NONE;
}

void script_push_position(Object *o, u8 count) {
    o->script_depth++;
    STACK_POSITION(o) = o->script_pos;
    STACK_COUNT(o) = count;
}

/* Scans forward until it finds the label or is back at the start, in which case the label does not exist and nothing is
   run. `run` executes the commands behind the label at once, even if the script is switched off. Without it the object
   is left with COMMAND_NONE. */
void script_go_to_label(Object *o, u8 label, u8 run) {
    s16 start = o->script_pos;
    u8 was_on = OBJECT_FLAGS(o)->script_on;

    do {
        script_skip_command(o);
    } while (o->script_pos != start && (o->command != COMMAND_LABEL || o->script[o->script_pos] != label));
    if (run) {
        if (o->script_pos != start) {
            OBJECT_FLAGS(o)->script_on = 1;
            o->script_arg = 0;
            script_update(o);
            OBJECT_FLAGS(o)->script_on = was_on;
        }
    } else {
        o->command = COMMAND_NONE;
    }
}

/* COMMAND_RETURN brings the script back to its present position. */
void script_call_label(Object *o, u8 label, u8 run) {
    script_push_position(o, 1);
    script_go_to_label(o, label, run);
}
