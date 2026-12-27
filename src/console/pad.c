/* Pad input. pad_read samples the buttons once per frame, and most of the game tests them with the functions below.
   buttons_bind stores four of these in button_config (one for each action that the player can assign to a button).

   All of them return 0 during a fade. While a demo plays, the directions and the six face buttons come from the
   recording, and everything else reads as released. */
#include "common.h"
#include "console.h"
#include "game.h"
#include "graphics.h"
#include "lib/sega_vdp.h"
#include "pad.h"

/* Button numbers of pad_list_held and the button sequences */
enum {
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_A,
    KEY_B,
    KEY_C,
    KEY_X,
    KEY_Y,
    KEY_Z,
    KEY_L,
    KEY_R
};

/* The bits of a demo stand for actions, and playback translates them with the button assignment. demo_pack_pad ignores
   the assignment and always takes A for the fist, B for the jump, C for the action button and X for the third. */
enum {
    DEMO_FIST = 1,
    DEMO_JUMP = 2,
    DEMO_ACTION = 4,
    DEMO_THIRD = 8,
    DEMO_LEFT = 16,
    DEMO_RIGHT = 32,
    DEMO_UP = 64,
    DEMO_DOWN = 128
};

extern s16 pad_buttons_sampled; /* from any kind of peripheral (never read) */

extern s16 demo_a_held;
extern s16 demo_b_held;
extern s16 demo_c_held; /* also Y */
extern s16 demo_x_held; /* also Z */
extern s16 demo_left_held;
extern s16 demo_right_held;
extern s16 demo_up_held;
extern s16 demo_down_held;

#define ANSWER(IN_DEMO, BUTTON) \
    if (fade_frames_left != 0)  \
        return 0;               \
    return demo_state.playing ? (IN_DEMO) : (BUTTON)

/* console_check_exit_and_reset reads pad_held during the vblank interrupt. */
#define PAD_HELD_NOW (*(volatile s16 *)&pad_held)

/* Confirms in the menus and skips screens. This and the next two functions return 0 or 1. The others return the bit of
   pad_held. */
s32 pad_a_or_c(void) {
    ANSWER(0, (PAD_HELD_NOW & PAD_A) || (PAD_HELD_NOW & PAD_C));
}

s16 pad_b_live(void) {
    ANSWER(0, (pad_held >> 8) & 1);
}

s16 pad_start_flag(void) {
    ANSWER(0, (pad_held >> 11) & 1);
}

s16 pad_up(s32 unused) {
    ANSWER(demo_up_held, pad_held & PAD_UP);
}

s16 pad_left(s32 unused) {
    ANSWER(demo_left_held, pad_held & PAD_LEFT);
}

s16 pad_right(s32 unused) {
    ANSWER(demo_right_held, pad_held & PAD_RIGHT);
}

s16 pad_down(s32 unused) {
    ANSWER(demo_down_held, pad_held & PAD_DOWN);
}

/* During a demo these read as released, unlike the four above. Only pad_list_held and pad_first_held use them. */
s16 pad_up_live(s32 unused) {
    ANSWER(0, pad_held & PAD_UP);
}

s16 pad_left_live(s32 unused) {
    ANSWER(0, pad_held & PAD_LEFT);
}

s16 pad_right_live(s32 unused) {
    ANSWER(0, pad_held & PAD_RIGHT);
}

s16 pad_down_live(s32 unused) {
    ANSWER(0, pad_held & PAD_DOWN);
}

s16 pad_a(s32 unused) {
    ANSWER(demo_a_held, pad_held & PAD_A);
}

s16 pad_b(s32 unused) {
    ANSWER(demo_b_held, pad_held & PAD_B);
}

s16 pad_c(s32 unused) {
    ANSWER(demo_c_held, pad_held & PAD_C);
}

s16 pad_x(s32 unused) {
    ANSWER(demo_x_held, pad_held & PAD_X);
}

s16 pad_l(s32 unused) {
    ANSWER(0, pad_held & PAD_L);
}

s16 pad_r(s32 unused) {
    ANSWER(0, pad_held & PAD_R);
}

/* Never called. */
s16 pad_l_again(void) {
    ANSWER(0, pad_held & PAD_L);
}

/* Never called. */
s16 pad_r_again(void) {
    ANSWER(0, pad_held & PAD_R);
}

s16 pad_y(s32 unused) {
    ANSWER(demo_c_held, pad_held & PAD_Y);
}

s16 pad_z(s32 unused) {
    ANSWER(demo_x_held, pad_held & PAD_Z);
}

/* Never called. */
s16 pad_start(void) {
    return (fade_frames_left == 0 && demo_state.playing == 0) ? pad_held & PAD_START : 0;
}

/* Never called. */
s16 pad_l_third(void) {
    if (fade_frames_left == 0 && demo_state.playing == 0)
        return pad_held & PAD_L;
    return 0;
}

/* Never called. */
s16 pad_start_again(void) {
    return (fade_frames_left == 0 && demo_state.playing == 0) ? pad_held & PAD_START : 0;
}

/* list[0] receives the number of held buttons, which is also returned. The KEY_ numbers follow. */
s16 pad_list_held(s16 *list) {
    s16 n;

    n = 1;
    if (pad_up_live(0)) {
        n = 2;
        list[1] = KEY_UP;
    }
    if (pad_down_live(0))
        list[n++] = KEY_DOWN;
    if (pad_left_live(0))
        list[n++] = KEY_LEFT;
    if (pad_right_live(0))
        list[n++] = KEY_RIGHT;
    if (pad_a(0))
        list[n++] = KEY_A;
    if (pad_b(0))
        list[n++] = KEY_B;
    if (pad_c(0))
        list[n++] = KEY_C;
    if (pad_x(0))
        list[n++] = KEY_X;
    if (pad_l(0))
        list[n++] = KEY_L;
    if (pad_r(0))
        list[n++] = KEY_R;
    if (pad_y(0))
        list[n++] = KEY_Y;
    if (pad_z(0))
        list[n++] = KEY_Z;
    n--;
    list[0] = n;
    return n;
}

/* Never called. */
s32 pad_first_held(void) {
    if (pad_up_live(0))
        return KEY_UP;
    if (pad_down_live(0))
        return KEY_DOWN;
    if (pad_left_live(0))
        return KEY_LEFT;
    if (pad_right_live(0))
        return KEY_RIGHT;
    if (pad_a(0))
        return KEY_A;
    if (pad_b(0))
        return KEY_B;
    if (pad_c(0))
        return KEY_C;
    if (pad_x(0))
        return KEY_X;
    if (pad_l(0))
        return KEY_L;
    if (pad_r(0))
        return KEY_R;
    if (pad_y(0))
        return KEY_Y;
    if (pad_z(0))
        return KEY_Z;
    return -1;
}

/* Bug: C and X are swapped. The demos on the disc run with both the third and the action button on C, so this sets the
   flag of X and neither button has any effect. */
#define DEMO_HOLD(choice)    \
    switch ((u16)(choice)) { \
    case BUTTON_A:           \
        demo_a_held = 1;     \
        break;               \
    case BUTTON_B:           \
        demo_b_held = 1;     \
        break;               \
    case BUTTON_C:           \
        demo_x_held = 1;     \
        break;               \
    case BUTTON_X:           \
        demo_c_held = 1;     \
        break;               \
    }

void demo_apply_byte(u8 recorded) {
    demo_a_held = demo_b_held = demo_x_held = demo_c_held = 0;
    if (recorded & DEMO_FIST) {
        DEMO_HOLD(button_config.fist_choice)
    }
    if (recorded & DEMO_JUMP) {
        DEMO_HOLD(button_config.jump_choice)
    }
    if (recorded & DEMO_ACTION) {
        DEMO_HOLD(button_config.action_choice)
    }
    if (recorded & DEMO_THIRD) {
        DEMO_HOLD(button_config.third_choice)
    }
    if (recorded & DEMO_LEFT)
        demo_left_held = 1;
    else
        demo_left_held = 0;
    if (recorded & DEMO_RIGHT)
        demo_right_held = 1;
    else
        demo_right_held = 0;
    if (recorded & DEMO_UP)
        demo_up_held = 1;
    else
        demo_up_held = 0;
    if (recorded & DEMO_DOWN)
        demo_down_held = 1;
    else
        demo_down_held = 0;
}

u8 demo_pack_pad(void) {
    s32 fist = DEMO_FIST;
    u8 recorded;

    /* An if like the ones below compiles differently. */
    recorded = fist ^ (pad_a(0) == 0);
    if (pad_b(0))
        recorded |= DEMO_JUMP;
    if (pad_c(0))
        recorded |= DEMO_ACTION;
    if (pad_x(0))
        recorded |= DEMO_THIRD;
    if (pad_left(0))
        recorded |= DEMO_LEFT;
    if (pad_right(0))
        recorded |= DEMO_RIGHT;
    if (pad_up(0))
        recorded |= DEMO_UP;
    if (pad_down(0))
        recorded |= DEMO_DOWN;
    return recorded;
}

/* A demo is run-length encoded (see DemoState). When playback runs out of data, demo_playing becomes 2 and the world is
   left.

   The recorder is unused. Nothing sets the flag, and there is no buffer to record into. It starts a new run when the
   buttons change or after 255 frames. */
void demo_step(DemoState *d) {
    u32 position;
    u8 held;

    position = d->position;
    if (d->recording != 0) {
        held = demo_pack_pad();
        if (position == 0) {
            d->held_frames = 0;
            *d->buttons = held;
            d->position++;
            d->last = 0;
        } else {
            d->held_frames++;
            if (d->buttons[position - 1] != held || d->held_frames == 255 || d->last == 1) {
                d->buttons[position++] = d->held_frames;
                d->buttons[position++] = held;
                d->held_frames = 0;
                d->position = position;
                if (position > 9999 || d->last == 1) {
                    d->position = position - 1;
                    d->recording = 0;
                }
            }
        }
    } else if (d->playing != 0) {
        if (position == 0) {
            d->held_frames = 0;
            demo_apply_byte(d->buttons[position++]);
            d->run_length = d->buttons[position];
            d->position = position;
            d->last = 0;
            return;
        }
        if (++d->held_frames == d->run_length) {
            if (d->last == 1 || position + 1 >= d->size) {
                d->playing = 0;
                if (demo_playing == 1) {
                    demo_playing = 2;
                    world_exit_requested = 1;
                }
            } else {
                position += 2;
                d->held_frames = 0;
                d->run_length = d->buttons[position];
                d->position = position;
            }
        }
        demo_apply_byte(d->buttons[position - 1]);
    }
}

/* No value is returned, but most callers were compiled as if there were one. */
s32 pad_read(void) {
    volatile s16 *held = &pad_held;

    *held = 0;
    pad_buttons_sampled = ~pad_port_records.buttons;
    if (pad_port_records.peripheral_id == 0)
        *held = pad_buttons_sampled;
}

void pad_read_and_wait(void) {
    CALLED_AS(void (*)(), pad_read)();
    while (vblank_active == 1) {
    }
    frame_change_wait();
}
