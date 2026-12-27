/* The cheat codes of the pause screen. Each of the eight sequences has up to nine steps, and a step is a set of
   buttons that must be held at the same time. A set is stored as a count followed by the button numbers. */
#include "common.h"
#include "game.h"
#include "pad.h"

enum {
    NONE_HELD = 0,
    ALL_HELD = 1,
    SOME_HELD = 2
};

/* [sequence][step]. The first entry of row 0 is the number of steps. */
extern s16 button_sequences[8][10][16];
extern s16 button_sequence_steps_done;
extern s16 button_compare_result;
extern s16 buttons_held_before[16];

/* Never called. This variant of button_list_compare gives up at the first missing button. The inner loop reuses i,
   which is harmless because the function returns right after it. */
s16 button_list_compare_unused(s16 *held, s16 *wanted) {
    s16 result = NONE_HELD;
    s16 i;
    s16 j;
    s16 found;

    for (i = 1; i <= wanted[0]; i++) {
        found = 0;
        for (j = 1; j <= held[0]; j++) {
            if (wanted[i] == held[j]) {
                found = 1;
                result = SOME_HELD;
                break;
            }
        }
        if (!found) {
            if (button_compare_result != NONE_HELD) {
                for (i = 1; i <= buttons_held_before[0]; i++) {
                    found = 0;
                    for (j = 1; j <= held[0]; j++) {
                        if (held[j] == buttons_held_before[i]) {
                            found = 1;
                            break;
                        }
                    }
                    if (!found)
                        result = NONE_HELD;
                }
            }
            button_compare_result = result;
            return result;
        }
    }
    return ALL_HELD;
}

/* SOME_HELD drops to NONE_HELD if a button of the previous frame was let go. The player is then moving away from the
   full set. */
s16 button_list_compare(s16 *held, s16 *wanted) {
    s16 result = NONE_HELD;
    s16 all = 1;
    s16 i;
    s16 j;
    s16 found;

    for (i = 1; i <= wanted[0]; i++) {
        found = 0;
        for (j = 1; j <= held[0]; j++) {
            if (wanted[i] == held[j]) {
                found = 1;
                result = SOME_HELD;
                break;
            }
        }
        if (!found)
            all = 0;
    }
    if (all)
        return ALL_HELD;
    if (button_compare_result != NONE_HELD) {
        for (i = 1; i <= buttons_held_before[0]; i++) {
            found = 0;
            for (j = 1; j <= held[0]; j++) {
                if (held[j] == buttons_held_before[i]) {
                    found = 1;
                    break;
                }
            }
            if (!found)
                result = NONE_HELD;
        }
    }
    button_compare_result = result;
    return result;
}

void button_list_copy(s16 *dst, s16 *src) {
    s16 i;

    dst[0] = src[0];
    for (i = 1; i <= dst[0]; i++)
        dst[i] = src[i];
}

/* Returns the cheat number, from 1, in the frame that completes the last step, and -1 otherwise. There is no time
   limit between steps. A sequence is abandoned when all buttons are released in the middle of a step, or when the
   player holds neither a button of the next step nor one of the previous frame. */
s16 button_sequence_update(void) {
    s16 held[16];
    s16 i;

    for (i = 0; i < 15; i++)
        held[i] = -1;
    if (UNDECLARED(pad_list_held)(held)) {
        if (button_sequence_index == -1) {
            button_compare_result = NONE_HELD;
            for (i = 0; i < 8; i++) {
                if (button_list_compare(held, button_sequences[i][1]) == ALL_HELD)
                    goto found;
            }
            return -1;
        }
        /* i is the comparison result from here on. */
        i = button_list_compare(held, button_sequences[button_sequence_index][button_sequence_steps_done + 1]);
        if (i == ALL_HELD) {
            button_sequence_steps_done++;
            button_compare_result = NONE_HELD;
            button_list_copy(buttons_held_before, held);
            if (button_sequence_steps_done == button_sequences[button_sequence_index][0][0])
                return button_sequence_index + 1;
            return -1;
        }
        if (i == NONE_HELD) {
            if (button_list_compare(held, buttons_held_before) == NONE_HELD)
                button_sequence_index = -1;
        }
        button_list_copy(buttons_held_before, held);
        return -1;
    found:
        button_sequence_index = i;
        button_sequence_steps_done = 1;
        button_list_copy(buttons_held_before, held);
        return -1;
    }
    if (button_compare_result != NONE_HELD)
        button_sequence_index = -1;
    button_compare_result = NONE_HELD;
    return -1;
}

int always_one_first(void) {
    return 1;
}

int always_one_second(void) {
    return 1;
}
