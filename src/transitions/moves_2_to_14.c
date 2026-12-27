/* Transitions 2 to 14. They change the corners of the pieces directly in the command list, which is in VDP1 memory,
   and call transition_show_frame after each step. */
#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "sound.h"
#include "transitions.h"

/* Text arguments that every sound_driver_command here gets */
extern u8 transition_command_first_text[4];
extern u8 transition_command_second_text[5];

/* Alternate between 0 and 1, and with that between two sounds */
extern u8 roll_left_sound_turn;
extern u8 roll_up_sound_turn;

extern s16 stack_slide_speeds[8]; /* of the columns, then of the rows */

/* For the longer sounds, which are sequences of the sound driver */
#define PLAY_SEQUENCE(NUMBER) \
    sound_driver_command(transition_command_first_text, 0, 0, 0, transition_command_second_text, \
                         DRIVER_SEQUENCE_VOLUME, 0, transition_sound_volume, 0, 0); \
    sound_driver_command(transition_command_first_text, 0, 0, 0, transition_command_second_text, \
                         DRIVER_SEQUENCE_START, 0, 0, NUMBER, 0);

/* transition_fold_and_spin has nine points in piece_corners (3 by 3 with x and y). */
#define POINT_COUNT 9
#define POINT_X(ROW, COLUMN) ((ROW) * 6 + (COLUMN) * 2)
#define POINT_Y(ROW, COLUMN) ((ROW) * 6 + (COLUMN) * 2 + 1)

void transition_fold_flip_lower(void);
void transition_fold_init_points(void);
void transition_fold_show_frame(void);
void transition_fold_corners(void);
void transition_fold_save_points(void);
void transition_fold_spin(void);

INCLUDE_ASM(main, transition_command_first_text);

/* Rolls the image up from the bottom in 56 strips of 4 pixels (two frames per strip). The lower edge of the current
   strip rises by 2 pixels per frame. The strips below it form the roll. Their edges rise by 4 pixels, but the two at
   the ends of the roll by 2, and that turns the strips over and over. END_OF_LIST limits the roll to ten strips. */
void transition_roll_up(void) {
    u16 current; /* index of its command (the first piece has 2) */
    s32 i;
    s32 j;
    s32 strip_height;
    u16 k;
    u16 step;
    u16 four;
    u16 ten;
    u16 shift;

    piece_rows = 56;
    piece_columns = 1;
    strip_height = SCREEN_HEIGHT / piece_rows;
    transition_cut_picture();
    current = piece_rows + 1;
    shift = 2;
    step = 2;
    if (!TRANSITION_IS_SILENT) {
        if (roll_up_sound_turn) {
            PLAY_SEQUENCE(3)
            roll_up_sound_turn = 1 - roll_up_sound_turn;
        } else {
            PLAY_SEQUENCE(strip_height) /* 4 (reused as the sequence number) */
            roll_up_sound_turn = 1 - roll_up_sound_turn;
        }
    }
    /* Constants in place of four and ten compile differently. ten is the thickness of the roll. */
    four = 4;
    ten = 10;
    for (i = 0; i < piece_rows; i++) {
        for (j = 0; j < (u16)(four / (u32)step); j++) {
            COMMAND_WORD(current, CMD_Y3) -= shift;
            COMMAND_WORD(current, CMD_Y4) -= shift;
            for (k = piece_rows + 1; k > current; k--) {
                if (k > current + 1)
                    shift = step * 2;
                else
                    shift = 2;
                COMMAND_WORD(k, CMD_Y1) -= shift;
                COMMAND_WORD(k, CMD_Y2) -= shift;
                if (k == current + ten || k == piece_rows + 1)
                    shift = 2;
                else
                    shift = step * 2;
                COMMAND_WORD(k, CMD_Y3) -= shift;
                COMMAND_WORD(k, CMD_Y4) -= shift;
                shift = 2;
                if (k > current + ten)
                    COMMAND_WORD(k, CMD_CONTROL) = END_OF_LIST;
                COMMAND_WORD(piece_rows + 1, CMD_CONTROL) = END_OF_LIST;
            }
            transition_show_frame();
        }
        current--;
    }
    vdp2_add_color_offset(0, -255, -255, -255);
}

/* transition_roll_up turned by 90 degrees. It goes from the right in 40 strips of 8 pixels and the roll has four
   strips. */
void transition_roll_left(void) {
    u16 current;
    s32 i;
    s32 j;
    u16 k;
    u16 step;
    u16 eight;
    u16 four;
    u16 shift;

    piece_rows = 1;
    piece_columns = 40;
    transition_cut_picture();
    vdp2_set_sprite_type(transition_sprite_type, 1, 1);
    current = piece_columns + 1;
    shift = 2;
    /* As above, these have to be variables. */
    eight = 8;
    four = 4;
    step = 2;
    for (i = 0; i < piece_columns; i++) {
        if (!TRANSITION_IS_SILENT && i == 5) {
            if (roll_left_sound_turn) {
                PLAY_SEQUENCE(5)
                roll_left_sound_turn = 1 - roll_left_sound_turn;
            } else {
                PLAY_SEQUENCE(6)
                roll_left_sound_turn = 1 - roll_left_sound_turn;
            }
        }
        for (j = 0; j < (u16)(eight / (u32)step); j++) {
            COMMAND_WORD(current, CMD_X2) -= shift;
            COMMAND_WORD(current, CMD_X3) -= shift;
            for (k = piece_columns + 1; k > current; k--) {
                if (k > current + 1)
                    shift = step * 2;
                else
                    shift = 2;
                COMMAND_WORD(k, CMD_X1) -= shift;
                COMMAND_WORD(k, CMD_X4) -= shift;
                if (k == current + four || k == piece_columns + 1)
                    shift = 2;
                else
                    shift = step * 2;
                COMMAND_WORD(k, CMD_X2) -= shift;
                COMMAND_WORD(k, CMD_X3) -= shift;
                shift = 2;
                if (k > current + four)
                    COMMAND_WORD(k, CMD_CONTROL) = END_OF_LIST;
                COMMAND_WORD(piece_columns + 1, CMD_CONTROL) = END_OF_LIST;
            }
            transition_show_frame();
        }
        current--;
    }
    vdp2_add_color_offset(0, -255, -255, -255);
}

#define EXCHANGE(A, B) \
    coordinate = A; \
    A = B; \
    B = coordinate;

/* The image splits in the middle. Its four quarters keep their outer corners, and the inner ones move apart. The
   upper two are flipped with their corners exchanged to match, so they look the same as before. */
void transition_open_middle(void) {
    u16 i;
    u16 coordinate;

    piece_rows = 2;
    piece_columns = 2;
    transition_cut_picture();
    transition_fade_step = -6;
    for (i = 2; i <= 3; i++) {
        COMMAND_WORD(i, CMD_CONTROL) = DRAW_DISTORTED_SPRITE | DRAW_FLIP_Y;
        EXCHANGE(COMMAND_WORD(i, CMD_X1), COMMAND_WORD(i, CMD_X4))
        EXCHANGE(COMMAND_WORD(i, CMD_Y1), COMMAND_WORD(i, CMD_Y4))
        EXCHANGE(COMMAND_WORD(i, CMD_X2), COMMAND_WORD(i, CMD_X3))
        EXCHANGE(COMMAND_WORD(i, CMD_Y2), COMMAND_WORD(i, CMD_Y3))
    }
    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_OPEN, transition_sound_volume);
    for (i = 0; i <= 120; i++) {
        /* upper left, upper right, lower left, lower right */
        PIECE_WORD(0, CMD_X2) -= 2;
        PIECE_WORD(0, CMD_Y2) -= 1;
        PIECE_WORD(1, CMD_X1) += 2;
        PIECE_WORD(1, CMD_Y1) -= 1;
        PIECE_WORD(2, CMD_X2) -= 2;
        PIECE_WORD(2, CMD_Y2) += 1;
        PIECE_WORD(3, CMD_X1) += 2;
        PIECE_WORD(3, CMD_Y1) += 1;
        if (i > 80)
            transition_darken();
        transition_show_frame();
    }
}

/* transition_fold_show_frame writes the corners of the lower two in the matching order. */
void transition_fold_flip_lower(void) {
    u8 i;

    for (i = 4; i <= 5; i++)
        COMMAND_WORD(i, CMD_CONTROL) = DRAW_DISTORTED_SPRITE | DRAW_FLIP_Y;
}

void transition_fold_init_points(void) {
    u8 row, column;

    for (row = 0; row <= 2; row++) {
        for (column = 0; column <= 2; column++) {
            piece_corners[POINT_X(row, column)] = column * (SCREEN_WIDTH / 2) - 1;
            piece_corners[POINT_Y(row, column)] = row * (SCREEN_HEIGHT / 2) - 1;
        }
    }
}

void transition_fold_show_frame(void) {
    u8 i;

    for (i = 0; i < 2; i++) {
        PIECE_WORD(i, CMD_X1) = piece_corners[i * 2 + POINT_X(0, 0)];
        PIECE_WORD(i, CMD_Y1) = piece_corners[i * 2 + POINT_Y(0, 0)];
        PIECE_WORD(i, CMD_X2) = piece_corners[i * 2 + POINT_X(0, 1)];
        PIECE_WORD(i, CMD_Y2) = piece_corners[i * 2 + POINT_Y(0, 1)];
        PIECE_WORD(i, CMD_X3) = piece_corners[i * 2 + POINT_X(1, 1)];
        PIECE_WORD(i, CMD_Y3) = piece_corners[i * 2 + POINT_Y(1, 1)];
        PIECE_WORD(i, CMD_X4) = piece_corners[i * 2 + POINT_X(1, 0)];
        PIECE_WORD(i, CMD_Y4) = piece_corners[i * 2 + POINT_Y(1, 0)];
    }
    for (i = 0; i < 2; i++) {
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_X1) = piece_corners[i * 2 + POINT_X(2, 0)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_Y1) = piece_corners[i * 2 + POINT_Y(2, 0)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_X2) = piece_corners[i * 2 + POINT_X(2, 1)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_Y2) = piece_corners[i * 2 + POINT_Y(2, 1)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_X3) = piece_corners[i * 2 + POINT_X(1, 1)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_Y3) = piece_corners[i * 2 + POINT_Y(1, 1)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_X4) = piece_corners[i * 2 + POINT_X(1, 0)];
        PIECE_WORD(i, 2 * CMD_WORDS + CMD_Y4) = piece_corners[i * 2 + POINT_Y(1, 0)];
    }
    transition_show_frame();
}

/* The four corners of the image move to points above and below the center within 80 frames. The other five points
   stay, and what remains is a diamond. */
void transition_fold_corners(void) {
    u8 frame;

    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_FOLD, transition_sound_volume);
    for (frame = 0; frame < 80;) {
        piece_corners[POINT_X(0, 0)] += 2;
        piece_corners[POINT_Y(0, 0)] += 1;
        piece_corners[POINT_X(0, 2)] -= 2;
        piece_corners[POINT_Y(0, 2)] += 1;
        piece_corners[POINT_X(2, 0)] += 2;
        piece_corners[POINT_Y(2, 0)] -= 1;
        piece_corners[POINT_X(2, 2)] -= 2;
        piece_corners[POINT_Y(2, 2)] -= 1;
        frame++;
        transition_fold_show_frame();
    }
}

void transition_fold_save_points(void) {
    u8 i;

    for (i = 0; i < POINT_COUNT * 2; i++)
        transition_saved_points[i] = piece_corners[i];
}

/* Rotates (X, Y) about the center of the screen. A DIVISOR of 256 keeps the size, larger ones shrink it. Computing x2
   in one step or looking the cosine up only once compiles differently. */
#define TURN_AND_SHRINK(X, Y, DIVISOR) \
    quarter_ahead = angle + 64; \
    x = X - SCREEN_WIDTH / 2; \
    cosine = SINE(quarter_ahead); \
    y = Y - SCREEN_HEIGHT / 2; \
    x2 = x * cosine; \
    x2 -= y * SINE(angle); \
    y2 = x * SINE(angle) + y * SINE(quarter_ahead); \
    x2 /= DIVISOR; \
    y2 /= DIVISOR; \
    x2 += SCREEN_WIDTH / 2; \
    y2 += SCREEN_HEIGHT / 2;

/* Two turns, during which the diamond shrinks with the square of the angle. */
void transition_fold_spin(void) {
    u8 i;
    s32 angle;
    s32 divisor;
    s32 cosine;
    s32 x;
    s32 y;
    s32 quarter_ahead;
    s32 x2;
    s32 y2;

    if (!TRANSITION_IS_SILENT) {
        PLAY_SEQUENCE(7)
    }
    angle = 0;
    divisor = 256;
    do {
        for (i = 0; i < POINT_COUNT; i++) {
            TURN_AND_SHRINK(transition_saved_points[i * 2], transition_saved_points[i * 2 + 1], divisor)
            piece_corners[i * 2] = x2;
            piece_corners[i * 2 + 1] = y2;
        }
        if (angle > 130)
            transition_darken();
        angle += 4;
        transition_fold_show_frame();
        divisor = (angle * angle >> 5) + 256;
    } while (angle <= 512);
    BLACKEN_SPRITES();
}

void transition_fold_and_spin(void) {
    piece_rows = 2;
    piece_columns = 2;
    transition_cut_picture();
    transition_fade_step = -2;
    transition_fold_flip_lower();
    transition_fold_init_points();
    transition_fold_corners();
    transition_fold_save_points();
    transition_fold_spin();
}

/* The default case of transition_show. The image breaks into 117 pieces with random speeds and spins.
   In reading order, five of them drift to the right and the next five to the left. From frame 25 on they accelerate
   downward. */
void transition_shatter(void) {
    s32 piece;
    s32 i;
    s32 axis;
    u16 j;
    u16 pieces;
    u16 *list;

    piece_rows = 9;
    piece_columns = 13;
    pieces = piece_rows * piece_columns;
    transition_cut_picture();
    transition_fade_step = -6;
    for (piece = 0; piece < pieces; piece++)
        for (j = 0; j < 4; j++)
            for (axis = 0; axis < 3; axis++)
                if (axis == 2)
                    piece_corners[j * 3 + axis + piece * 12] = 256;
                else
                    /* Same as PIECE_WORD, but with the list in a variable, which compiles differently. */
                    piece_corners[j * 3 + axis + piece * 12] = (list = piece_commands)
                        [piece * CMD_WORDS + j * 2 + axis + (COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_X1)];
    for (i = 0; i < pieces; i++) {
        if (i % 10 <= 4)
            piece_speeds[i * 3] = libc_rand() % 3;
        else
            piece_speeds[i * 3] = libc_rand() % 3 - 2;
        piece_speeds[i * 3 + 1] = libc_rand() % 8 - 6;
        piece_speeds[i * 3 + 2] = libc_rand() % 5 - 2;
    }
    for (i = 0; i < pieces; i++) {
        piece_spins[i * 3] = libc_rand() % 5 + 2;
        piece_spins[i * 3 + 1] = libc_rand() % 5 + 2;
        piece_spins[i * 3 + 2] = libc_rand() % 5 + 2;
    }
    for (i = 0; i < pieces * 3; i++)
        piece_angles[i] = 0;
    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_SHATTER, transition_sound_volume);
    for (i = 0; i < 130; i++) {
        transition_shatter_update(pieces);
        if (i > 20 && i % 5 == 0)
            for (j = 1; j < pieces * 3; j += 3)
                piece_speeds[j]++;
        if (i > 90)
            transition_darken();
        transition_show_frame();
    }
    BLACKEN_SPRITES();
}

#define TURN_BY(ANGLE) \
    angle = ANGLE; \
    quarter_ahead = angle + 64; \
    cosine = SINE(quarter_ahead); \
    sine = SINE(angle);

/* The whole image tumbles away in one piece. The angles advance after every corner and not once per frame, so the
   corners are rotated by different amounts and the piece is warped. A depth of 256 is the original size, and it grows
   by the frame number. */
void transition_tumble(void) {
    s32 frame;
    s32 k;
    s32 corner_start;
    s32 cx;
    s32 cz;
    s32 cy;
    u16 j;
    u16 pieces;
    s32 x;
    s32 y;
    s32 z;
    s32 turned_x;
    s32 turned_y;
    s32 angle;
    s32 quarter_ahead;
    s32 cosine;
    s32 sine;
    s16 px;
    s16 py;

    piece_rows = 1;
    piece_columns = 1;
    pieces = piece_rows * piece_columns;
    transition_cut_picture();
    transition_fade_step = -6;
    for (j = 0; j < 4; j++)
        for (k = 0; k < 3; k++)
            if (k == 2)
                piece_corners[j * 3 + k] = 256;
            else
                piece_corners[j * 3 + k] = PIECE_WORD(0, CMD_X1 + j * 2 + k);
    piece_spins[0] = 1;
    piece_spins[1] = 1;
    piece_spins[2] = 1;
    for (k = 0; k < pieces * 3; k++)
        piece_angles[k] = 0;
    if (!TRANSITION_IS_SILENT) {
        PLAY_SEQUENCE(7)
    }
    for (frame = 0; frame < 180; frame++) {
        /* midpoint of a diagonal */
        cx = (piece_corners[6] - piece_corners[0]) / 2 + piece_corners[0];
        cy = (piece_corners[7] - piece_corners[1]) / 2 + piece_corners[1];
        cz = (piece_corners[8] - piece_corners[2]) / 2 + piece_corners[2];
        for (j = 0, corner_start = 0; j < 7; j += 2, corner_start += 3) {
            x = piece_corners[corner_start];
            y = piece_corners[corner_start + 1];
            z = piece_corners[corner_start + 2];
            x -= cx;
            y -= cy;
            z -= cz;

            TURN_BY(piece_angles[0])
            turned_x = x * cosine - y * sine;
            y = x * sine + y * cosine;
            x = turned_x >> 8;
            y >>= 8;

            TURN_BY(piece_angles[1])
            turned_x = z * sine + x * cosine;
            z = z * cosine - x * sine;
            x = turned_x >> 8;
            z >>= 8;

            TURN_BY(piece_angles[2])
            turned_y = z * sine + y * cosine;
            z = z * cosine - y * sine;
            y = turned_y >> 8;
            z >>= 8;

            z += cz;
            if (z != 0) {
                x = (x << 8) / z;
                y = (y << 8) / z;
            }
            x += cx;
            y += cy;
            /* Both conditions are always true. */
            px = x;
            if (px > -40 || px < SCREEN_WIDTH + 40)
                PIECE_WORD(0, CMD_X1 + j) = px;
            py = y;
            if (py > -40 || py < SCREEN_HEIGHT + 40)
                PIECE_WORD(0, CMD_Y1 + j) = py;
            piece_angles[0] += piece_spins[0];
            piece_angles[1] += piece_spins[1];
            piece_angles[2] += piece_spins[2];
        }
        for (k = 0; k < pieces * 4; k++)
            piece_corners[k * 3 + 2] += frame;
        /* piece_speeds is not used by this transition. */
        if (frame > 20 && frame % 10 == 0)
            for (j = 1; j < 140; j += 2)
                piece_speeds[j]++;
        if (frame > 140)
            transition_darken();
        transition_show_frame();
    }
    BLACKEN_SPRITES();
}

/* Slides five columns over the middle one, then three rows likewise. The stack leaves the screen like the diamond of
   transition_fold_spin. */
void transition_stack_and_spin(void) {
    s32 i;
    s32 j;
    u16 piece;
    u16 pieces;
    s32 angle;
    s32 cosine;
    s32 x;
    s32 y;
    s32 quarter_ahead;
    s32 x2;
    s32 y2;

    piece_rows = 3;
    piece_columns = 5;
    pieces = piece_rows * piece_columns;
    transition_cut_picture();
    transition_fade_step = -2;
    stack_slide_speeds[0] = 2;
    stack_slide_speeds[1] = 1;
    stack_slide_speeds[2] = 0;
    stack_slide_speeds[3] = -1;
    stack_slide_speeds[4] = -2;
    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_STACK, transition_sound_volume);
    for (i = 0; i < SCREEN_WIDTH / piece_columns; i++) {
        for (j = 0; j < pieces; j++) {
            PIECE_WORD(j, CMD_X1) += stack_slide_speeds[j % piece_columns];
            PIECE_WORD(j, CMD_X2) += stack_slide_speeds[j % piece_columns];
            PIECE_WORD(j, CMD_X3) += stack_slide_speeds[j % piece_columns];
            PIECE_WORD(j, CMD_X4) += stack_slide_speeds[j % piece_columns];
        }
        transition_show_frame();
    }

    stack_slide_speeds[0] = 1;
    stack_slide_speeds[1] = 0;
    stack_slide_speeds[2] = -1;
    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_STACK, transition_sound_volume);
    for (i = 0; i < SCREEN_HEIGHT / piece_rows; i++) {
        for (j = 0; j < pieces; j++) {
            PIECE_WORD(j, CMD_Y1) += stack_slide_speeds[j / piece_columns];
            PIECE_WORD(j, CMD_Y2) += stack_slide_speeds[j / piece_columns];
            PIECE_WORD(j, CMD_Y3) += stack_slide_speeds[j / piece_columns];
            PIECE_WORD(j, CMD_Y4) += stack_slide_speeds[j / piece_columns];
        }
        transition_show_frame();
    }

    /* Only x and y here, no depth */
    for (j = 0; j < pieces; j++)
        for (i = 0; i < 8; i++)
            piece_corners[j * 8 + i] = PIECE_WORD(j, CMD_X1 + i);
    if (!TRANSITION_IS_SILENT) {
        PLAY_SEQUENCE(7)
    }
    angle = 0;
    j = 256; /* the divisor from here on */
    do {
        for (piece = 0; piece < pieces; piece++)
            for (i = CMD_X1; i <= CMD_X4; i += 2) {
                TURN_AND_SHRINK(piece_corners[piece * 8 + i - CMD_X1], piece_corners[piece * 8 + i - CMD_X1 + 1], j)
                PIECE_WORD(piece, i) = x2;
                PIECE_WORD(piece, i + 1) = y2;
            }
        if (angle > 130)
            transition_darken();
        angle += 4;
        transition_show_frame();
        j = (angle * angle >> 5) + 256;
    } while (angle <= 512);
    BLACKEN_SPRITES();
}
