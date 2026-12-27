/* The field of dots that drifts through level 9 of the Dream Forest and of the Blue Mountains and through levels 13
   and 14 of Band Land.

   The field changes by programs, which are lists of modes with their durations. Most modes adjust one speed or the
   number of visible dots by one per frame. The player starts a program by touching an object of type
   TYPE_DOTS_TRIGGER, and the slave CPU executes it. */
#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "player.h"

/* dots_mode. The slow modes only act on every other frame. */
enum {
    DOTS_REST,
    DOTS_STOP,
    DOTS_SHOW_ONE,
    DOTS_HIDE_ONE,
    DOTS_X_DOWN,
    DOTS_X_UP,
    DOTS_X_DOWN_SLOWLY,
    DOTS_X_UP_SLOWLY,
    DOTS_Y_DOWN_SLOWLY,
    DOTS_Y_UP_SLOWLY,
    DOTS_SHOW_HALF
};

/* about nine minutes */
#define FOR_EVER 32767

extern s16 dots_depth_totals[8];
extern s16 dots_x_min[8];         /* visible range at each depth */
extern s16 dots_x_max[8];
extern s16 dots_y_min[8];
extern s16 dots_y_max[8];
extern s16 dots_mode;
extern s16 dots_mode_frames;
extern s16 dots_mode_lengths[64]; /* by mode, in frames */
extern s16 dots_program[100];     /* length, then pairs of mode and duration */
extern s16 dots_program_index;    /* the next pair */

/* A random dot number picks the depth, so depths with many dots gain more. The number 0 matches no depth, and the
   search then continues below the tables. */
void dots_show_one(void) {
    s16 drawn_number = random_up_to(511);
    s16 i = 7;
    u8 found = 0;

    do {
        if (drawn_number > dots_depth_first[i]) {
            dots_shown_counts[i]++;
            found = 1;
        }
        i--;
    } while (!found);
    /* i is one too low after the loop. A depth that was full already stays full. */
    if (dots_shown_counts[i + 1] > dots_depth_totals[i + 1])
        dots_shown_counts[i + 1]--;
}

void dots_show_half(void) {
    dots_shown_counts[0] = 10;
    dots_shown_counts[1] = 15;
    dots_shown_counts[2] = 25;
    dots_shown_counts[3] = 30;
    dots_shown_counts[4] = 35;
    dots_shown_counts[5] = 40;
    dots_shown_counts[6] = 43;
    dots_shown_counts[7] = 53;
}

/* If the random depth has no visible dot, the farthest one that has any loses one. This also happens after a hit in
   depth 0, because i is -1 then too, and two dots disappear. */
void dots_hide_one(void) {
    s16 i;
    s16 drawn_number;
    u8 done;

    drawn_number = random_up_to(511);
    i = 7;
    done = 0;
    do {
        if (drawn_number >= dots_depth_first[i]) {
            if (dots_shown_counts[i] > 0) {
                dots_shown_counts[i]--;
                done = 1;
            }
        }
        i--;
    } while (!done && i >= 0);
    if (i == -1) {
        i = 7;
        done = 0;
        do {
            if (dots_shown_counts[i] > 0) {
                dots_shown_counts[i]--;
                done = 1;
            }
            i--;
        } while (!done && i >= 0);
    }
}

void dots_init(void) {
    s16 i, j, k, x, y, z;
    s16 screen_x, screen_y;

    UNDECLARED(dots_init_list)();
    UNDECLARED(dots_write_shapes)();
    dots_depth_totals[0] = 20;
    dots_depth_totals[1] = 30;
    dots_depth_totals[2] = 50;
    dots_depth_totals[3] = 60;
    dots_depth_totals[4] = 70;
    dots_depth_totals[5] = 80;
    dots_depth_totals[6] = 96;
    dots_depth_totals[7] = 106;
    k = 0;
    for (i = 0; i < 8; i++) {
        dots_shown_counts[i] = 0;
        dots_depth_first[i] = k;
        z = i * DOTS_DEPTH_STEP + DOTS_NEAREST_SCALE;
        dots_y_min[i] = unscale_y(z, 0);
        dots_y_max[i] = unscale_y(z, 224);
        dots_x_min[i] = unscale_x(z, 0);
        dots_x_max[i] = unscale_x(z, 320);
        for (j = 0; j < dots_depth_totals[i]; j++) {
            do {
                x = random_up_to(700);
                y = random_up_to(400) - 150;
                screen_x = scale_x(z, x);
                screen_y = scale_y(z, y);
            } while (screen_x < 1 || screen_x > 319 || screen_y < 1 || screen_y > 223);
            drifting_dots[k].x = x;
            drifting_dots[k].y = y;
            drifting_dots[k].z = z;
            k++;
        }
    }
    dots_speed_x = 0;
    dots_speed_y = 0;
}

/* Spreads the remainder of a speed over four frames. */
#define ADD_QUARTERS(STEP, REST, SPEED) \
    if (ABS(REST) == 1 && frame_divider[4] == 0) \
        STEP += SIGN(SPEED); \
    if (ABS(REST) == 2 && frame_divider[2] == 0) \
        STEP += SIGN(SPEED); \
    if (ABS(REST) == 3 && frame_divider[4] <= 2) \
        STEP += SIGN(SPEED);

/* Speeds are in 1/4 pixel per frame, and the dots always fall one pixel faster than speed_y says. The camera's
   movement is subtracted. A dot that leaves the visible range wraps around to the other side.

   Except in the Dream Forest the field drags the player along by an eighth of its horizontal speed.
   player_update_push ignores that in the Blue Mountains. */
void dots_move(s32 speed_x, s32 speed_y) {
    s16 step_x;
    s16 step_y;
    s16 rest_x;
    s16 rest_y;
    s16 i;
    s16 z;
    s16 j;
    s16 first;
    s16 end;
    s16 dx;
    s16 dy;
    s16 x_min;
    s16 x_max;
    s16 y_min;
    s16 y_max;
    DriftingDot *dot;
    s16 saved_x;

    saved_x = speed_x;
    speed_y += 4;
    step_x = speed_x / 4;
    step_y = speed_y / 4;
    rest_x = speed_x % 4;
    rest_y = speed_y % 4;
    ADD_QUARTERS(step_x, rest_x, speed_x)
    ADD_QUARTERS(step_y, rest_y, speed_y)
    scale_set_origin(DOTS_VANISHING_X, DOTS_VANISHING_Y);
    for (i = 0, z = DOTS_NEAREST_SCALE; z < 6 * DOTS_DEPTH_STEP; i++, z += DOTS_DEPTH_STEP) {
        first = dots_depth_first[i];
        dot = &drifting_dots[first];
        dy = scroll_last_camera_y - scroll_camera_y + step_y;
        dx = step_x + (scroll_last_camera_x - scroll_camera_x);
        y_min = dots_y_min[i];
        y_max = dots_y_max[i];
        x_min = dots_x_min[i];
        x_max = dots_x_max[i];
        end = dots_shown_counts[i] + first;
        for (j = first; j < end; dot++, j++) {
            dot->x += dx;
            dot->y += dy;
            if (dot->x > x_max)
                dot->x = x_min;
            else if (dot->x < x_min)
                dot->x = x_max;
            if (dot->y > y_max)
                dot->y = y_min;
            else if (dot->y < y_min)
                dot->y = y_max;
        }
    }
    /* Without this copy it compiles differently. */
    speed_x = saved_x;
    if (current_world != WORLD_DREAM_FOREST)
        wanted_push_x = speed_x / 8;
}

void dots_set_mode(s16 mode, s16 frames) {
    dots_mode = mode;
    dots_mode_frames = 0;
    dots_mode_lengths[mode] = frames;
}

#define WRITE_MODE(MODE, FRAMES) \
    *next_word++ = 4; \
    *next_word++ = MODE; \
    *next_word++ = FRAMES; \
    *next_word++ = DOTS_REST; \
    *next_word = FOR_EVER;

/* Two frames per step. Nothing is written if the speed is right already. That is why most programs have two lengths. */
#define WRITE_SPEED(SPEED, TARGET, DOWN, UP) \
    if (SPEED > (TARGET)) { \
        *next_word++ = DOWN; \
        *next_word++ = SPEED * 2 - (TARGET) * 2; \
    } else if (SPEED < (TARGET)) { \
        *next_word++ = UP; \
        *next_word++ = (TARGET) * 2 - SPEED * 2; \
    }

#define WRITE_REST() \
    *next_word++ = DOTS_REST; \
    *next_word = FOR_EVER;

/* The first word is the number of words after it. Triggers start programs 0 to 10. Program 11 runs from the beginning
   of level 9 of the Dream Forest.

   Some branches test with == and others with !=, and a negative speed is doubled in two ways. Unified forms compile
   differently. */
void dots_start_program(s16 program) {
    s16 *next_word;

    next_word = dots_program;
    if (program == 0) {
        WRITE_MODE(DOTS_SHOW_ONE, 128)
    } else if (program == 1) {
        WRITE_MODE(DOTS_HIDE_ONE, 128)
    } else if (program == 2) {
        WRITE_MODE(DOTS_HIDE_ONE, 512)
    } else if (program == 3) {
        if (dots_speed_y == 8)
            *next_word++ = 2;
        else
            *next_word++ = 4;
        WRITE_SPEED(dots_speed_y, 8, DOTS_Y_DOWN_SLOWLY, DOTS_Y_UP_SLOWLY)
        WRITE_REST()
    } else if (program == 4) {
        if (dots_speed_y == 0)
            *next_word++ = 2;
        else
            *next_word++ = 4;
        if (dots_speed_y > 0) {
            *next_word++ = DOTS_Y_DOWN_SLOWLY;
            *next_word++ = dots_speed_y * 2;
        } else if (dots_speed_y < 0) {
            *next_word++ = DOTS_Y_UP_SLOWLY;
            *next_word++ = -dots_speed_y * 2;
        }
        WRITE_REST()
    } else if (program == 5) {
        if (dots_speed_x != -8)
            *next_word++ = 4;
        else
            *next_word++ = 2;
        WRITE_SPEED(dots_speed_x, -8, DOTS_X_DOWN_SLOWLY, DOTS_X_UP_SLOWLY)
        WRITE_REST()
    } else if (program == 6) {
        if (dots_speed_x == 8)
            *next_word++ = 2;
        else
            *next_word++ = 4;
        WRITE_SPEED(dots_speed_x, 8, DOTS_X_DOWN_SLOWLY, DOTS_X_UP_SLOWLY)
        WRITE_REST()
    } else if (program == 7) {
        if (dots_speed_x == -16)
            *next_word++ = 2;
        else
            *next_word++ = 4;
        WRITE_SPEED(dots_speed_x, -16, DOTS_X_DOWN_SLOWLY, DOTS_X_UP_SLOWLY)
        WRITE_REST()
    } else if (program == 8) {
        if (dots_speed_x != 16)
            *next_word++ = 4;
        else
            *next_word++ = 2;
        WRITE_SPEED(dots_speed_x, 16, DOTS_X_DOWN_SLOWLY, DOTS_X_UP_SLOWLY)
        WRITE_REST()
    } else if (program == 9) {
        if (dots_speed_x == 0)
            *next_word++ = 2;
        else
            *next_word++ = 4;
        if (dots_speed_x > 0) {
            *next_word++ = DOTS_X_DOWN_SLOWLY;
            *next_word++ = dots_speed_x * 2;
        } else if (dots_speed_x < 0) {
            *next_word++ = DOTS_X_UP_SLOWLY;
            *next_word++ = (-dots_speed_x) << 1;
        }
        WRITE_REST()
    } else if (program == 10) {
        /* The dots rise for a while. This program has no final rest, so dots_update_mode continues with whatever
           follows it. */
        if (dots_speed_y == -16)
            *next_word++ = 4;
        else
            *next_word++ = 6;
        WRITE_SPEED(dots_speed_y, -16, DOTS_Y_DOWN_SLOWLY, DOTS_Y_UP_SLOWLY)
        *next_word++ = DOTS_REST;
        *next_word++ = 128;
        *next_word++ = DOTS_Y_UP_SLOWLY;
        *next_word = 32;
    } else if (program == 11) {
        WRITE_MODE(DOTS_SHOW_HALF, 1)
    }
    dots_program_index = 1;
    dots_set_mode(dots_program[dots_program_index], dots_program[dots_program_index + 1]);
    dots_program_index += 2;
}

/* dots_program_index is always odd and the length even, so the wrap at the end never happens. The words behind the
   last pair are taken as modes, but nearly every program ends with a rest of nine minutes. */
void dots_update_mode(void) {
    s16 mode;
    s16 frames;

    switch (dots_mode) {
    case DOTS_REST:
        break;
    case DOTS_STOP:
        dots_speed_x = 0;
        dots_speed_y = 0;
        break;
    case DOTS_SHOW_ONE:
        dots_show_one();
        break;
    case DOTS_HIDE_ONE:
        dots_hide_one();
        break;
    case DOTS_X_DOWN:
        dots_speed_x--;
        break;
    case DOTS_X_UP:
        dots_speed_x++;
        break;
    case DOTS_X_DOWN_SLOWLY:
        if (!frame_divider[2])
            dots_speed_x--;
        break;
    case DOTS_X_UP_SLOWLY:
        if (!frame_divider[2])
            dots_speed_x++;
        break;
    case DOTS_Y_DOWN_SLOWLY:
        if (!frame_divider[2])
            dots_speed_y--;
        break;
    case DOTS_Y_UP_SLOWLY:
        if (!frame_divider[2])
            dots_speed_y++;
        break;
    case DOTS_SHOW_HALF:
        dots_speed_x = -8;
        dots_speed_y = 8;
        dots_show_half();
        break;
    }
    dots_mode_frames++;
    if (dots_mode_frames == dots_mode_lengths[dots_mode]) {
        mode = dots_program[dots_program_index];
        dots_program_index++;
        frames = dots_program[dots_program_index];
        dots_program_index++;
        dots_set_mode(mode, frames);
        if (dots_program_index == dots_program[0])
            dots_program_index = 0;
    }
}
