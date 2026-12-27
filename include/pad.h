#ifndef PAD_H
#define PAD_H

#include "game.h"
#include "types.h"

/* pad_held */
#define PAD_RIGHT 0x8000U
#define PAD_LEFT 0x4000
#define PAD_DOWN 0x2000
#define PAD_UP 0x1000
#define PAD_START 0x0800
#define PAD_A 0x0400
#define PAD_C 0x0200
#define PAD_B 0x0100
#define PAD_R 0x0080
#define PAD_X 0x0040
#define PAD_Y 0x0020
#define PAD_Z 0x0010
#define PAD_L 0x0008

/* pad_request_type */
enum {
    REQUEST_PAD = 0,
    REQUEST_CLOCK = 1
};

/* As the peripheral library stores it */
typedef struct {
    u16 buttons; /* a held button is 0 */
    u16 button_changes;
    u8 peripheral_id; /* 0 is the standard pad */
    u8 reserved;
} PadSample;

/* The choices in ButtonConfig */
enum {
    BUTTON_A = 0,
    BUTTON_B = 1,
    BUTTON_C = 2,
    BUTTON_X = 3,
    BUTTON_Y = 6,
    BUTTON_Z = 7
};

/* pad_a, pad_b and the other button tests. The argument is never read. */
typedef s16 PadTest(s32);

typedef struct {
    PadTest *queries[4]; /* jump, fist, third and action button */
    s16 jump_choice;     /* a BUTTON_ number, for the options menu */
    s16 fist_choice;
    s16 third_choice;
    s16 action_choice;
    s16 music_volume;
    s16 effects_volume;
    s16 stereo;
    s16 jump_argument;   /* passed to queries[0] */
    s16 fist_argument;
    s16 third_argument;
    s16 action_argument;
} ButtonConfig;

extern s16 pad_held;
extern volatile PadSample pad_port_records;
extern u8 pad_request_type; /* REQUEST_CLOCK while a game is saved or loaded */

extern ButtonConfig button_config;

/* console/pad.c */
s32 pad_a_or_c(void);
s16 pad_b_live(void);
s16 pad_start_flag(void);
s16 pad_up(s32 unused);
s16 pad_left(s32 unused);
s16 pad_right(s32 unused);
s16 pad_down(s32 unused);
s16 pad_a(s32 unused);
s16 pad_b(s32 unused);
s16 pad_c(s32 unused);
s16 pad_x(s32 unused);
s16 pad_l(s32 unused);
s16 pad_r(s32 unused);
s16 pad_y(s32 unused);
s16 pad_z(s32 unused);
s16 pad_list_held(s16 *list);
void demo_step(DemoState *d);
s32 pad_read(void);
void pad_read_and_wait(void);

#endif
