/* Transitions 15 to 18 and transition_show, which runs any of them by number.

   The ripple and the bounce treat the image as a grid of points. Neighboring pieces share their corners, so only the
   points are animated. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"
#include "transitions.h"

/* 15 rows of 21 points, x and y. transition_fall_apart uses transition_points for the upper left corners of its
   pieces. */
extern u16 transition_points[315][2];
extern u16 ripple_moved_points[315][2];
extern u16 ripple_ring_scales[75]; /* see transition_ripple_update */

extern u16 piece_fall_order[280]; /* order in which the pieces of transition_fall_apart start to fall */
extern s16 D_060BBF10[20];        /* written by transition_fall_apart (never read) */

extern s16 bounce_shape_points[693]; /* x, y and depth of the grid once it is curved */

void transition_ripple(void) {
    u16 time;
    u16 wave;
    u16 frame;

    piece_rows = 14;
    piece_columns = 20;
    transition_cut_picture();
    transition_fade_step = -4;
    ripple_sound_turn = 0;
    transition_sound_number = KEY_RIPPLE_FIRST;
    transition_ripple_init(transition_points[0], ripple_moved_points[0], ripple_ring_scales);
    time = 0;
    wave = 75;
    for (frame = 0; frame < 400; frame++) {
        transition_ripple_update(transition_points, ripple_moved_points, ripple_ring_scales, &time, &wave);
        vdp1_wait_draw_end();
        transition_ripple_write_pieces(ripple_moved_points[0]);
        if (frame > 336)
            transition_darken();
        transition_show_frame();
    }
    BLACKEN_SPRITES();
}

/* Three of the 280 pieces come loose in every frame. A falling piece gains one pixel per frame in speed. */
void transition_fall_apart(void) {
    s32 i;
    s32 j;
    s32 started;
    s32 frame;
    u16 piece;
    u16 pieces;

    piece_rows = 14;
    piece_columns = 20;
    pieces = piece_rows * piece_columns;
    transition_cut_picture();
    transition_fade_step = -6;
    transition_sound_number = KEY_FALL_FIRST;
    for (i = 0; i < piece_columns; i++)
        D_060BBF10[i] = piece_rows;
    /* There is only one speed per piece here and no gaps between them. The loop clears one too many. */
    for (i = 0; i <= pieces; i++)
        piece_speeds[i] = 0;
    piece = 0; /* goes up by 2 per piece in this loop */
    for (i = 0; i < piece_rows; i++) {
        for (j = 0; j < piece_columns; j++) {
            transition_points[0][piece] = j * 16;
            transition_points[0][piece + 1] = i * (SCREEN_HEIGHT / piece_rows);
            piece += 2;
        }
    }
    for (frame = 0, started = 0; frame < 130; frame++) {
        for (i = 0; i < pieces; i++)
            if (piece_speeds[i] != 0)
                piece_speeds[i]++;
        /* 280 is not divisible by 3, so the last round reads two entries beyond piece_fall_order. */
        if (started <= pieces - 1) {
            if (!TRANSITION_IS_SILENT && started % 10 == 0) {
                PLAY_TRANSITION_KEY(transition_sound_number, transition_sound_volume);
                if (++transition_sound_number > KEY_FALL_LAST)
                    transition_sound_number = KEY_FALL_FIRST;
            }
            piece_speeds[piece_fall_order[started++]] = 1;
            piece_speeds[piece_fall_order[started++]] = 1;
            piece_speeds[piece_fall_order[started++]] = 1;
        }
        piece = 0;
        for (i = 0; i < piece_rows; i++) {
            for (j = 0; j < piece_columns; j++) {
                if (transition_points[0][piece * 2 + 1] <= SCREEN_HEIGHT)
                    transition_points[0][piece * 2 + 1] += piece_speeds[piece];
                PIECE_WORD(piece, CMD_X1) = transition_points[0][piece * 2];
                PIECE_WORD(piece, CMD_Y1) = transition_points[0][piece * 2 + 1];
                PIECE_WORD(piece, CMD_X2) = transition_points[0][piece * 2] + 15;
                PIECE_WORD(piece, CMD_Y2) = transition_points[0][piece * 2 + 1];
                PIECE_WORD(piece, CMD_X3) = transition_points[0][piece * 2] + 15;
                PIECE_WORD(piece, CMD_Y3) =
                    transition_points[0][piece * 2 + 1] + SCREEN_HEIGHT / piece_rows - 1;
                PIECE_WORD(piece, CMD_X4) = transition_points[0][piece * 2];
                PIECE_WORD(piece, CMD_Y4) = transition_points[0][piece * 2 + 1] + SCREEN_HEIGHT / piece_rows - 1;
                piece++;
            }
        }
        if (frame > 90)
            transition_darken();
        transition_show_frame();
    }
    BLACKEN_SPRITES();
}

/* Relative to the center of the screen */
#define KEEP_POINT(AT, PIECE, X, Y) \
    transition_saved_points[AT] = PIECE_WORD(PIECE, X) - SCREEN_WIDTH / 2; \
    transition_saved_points[AT + 1] = PIECE_WORD(PIECE, Y) - SCREEN_HEIGHT / 2; \
    transition_saved_points[AT + 2] = 0;

#define PLAY_BOUNCE() \
    if (!TRANSITION_IS_SILENT) \
        PLAY_TRANSITION_KEY(KEY_BOUNCE, transition_sound_volume);

/* In the first 50 frames the image bends into the shape of bounce_shape_points. Then it is thrown to the right and
   turns around its vertical axis as it falls. It bounces off the right side, then off the floor, where it picks up a
   spin, and then off the left side. From there on the floor is ignored and it drops out of the screen. */
void transition_bounce(void) {
    u8 bounced_left;
    u16 center_y;
    s16 at_side;
    s16 at_floor;
    s16 spinning;
    s16 center_x;
    s16 speed_x; /* in 1/4 pixel */
    s16 speed_y;
    s32 blend;
    s32 tilt_cosine;
    s32 tilt_sine;
    s32 spin_cosine;
    s32 spin_sine;
    s32 tilt;
    s32 spin;
    u16 i;
    s32 j;
    s32 k;
    s32 e;
    s32 h;
    s32 screen_index;
    u16 blend_steps;
    s32 x;
    s32 y;
    s32 tx;
    s32 ty;
    s32 z;
    s32 tz;
    s32 turned_v;
    s32 turned_u;
    s32 depth;
    s32 pz;
    s32 across;
    s32 u;
    s32 v;
    s32 first;
    s32 spare;
    s32 line;
    s32 second;
    s32 again;
    s32 base;

    if (!TRANSITION_IS_SILENT)
        PLAY_TRANSITION_KEY(KEY_OPEN, transition_sound_volume);
    piece_rows = 10;
    piece_columns = 20;
    transition_cut_picture();
    /* A point is the upper left corner of a piece, except for the last of each row, which is the upper right corner of
       the last piece. Without the unused sums this compiles differently. */
    for (i = 0, k = 0; i < 10; i++) {
        e = i * 63;
        for (j = 0; j < 20; j++, k++, e += 3) {
            KEEP_POINT(e, k, CMD_X1, CMD_Y1)
        }
        line = i;
        first = line * 21;
        spare = second = line * 21;
        e = i * k;
        base = first;
        first = 0;
        again = line * 21;
        KEEP_POINT(again * 2 + base + 60, i * 20 + 19, CMD_X2, CMD_Y2)
    }
    /* The bottom row consists of lower corners. */
    for (j = 0, k = 180, e = 630; j < 20; j++, k++, e += 3) {
        KEEP_POINT(e, k, CMD_X4, CMD_Y4)
    }
    KEEP_POINT(690, 199, CMD_X3, CMD_Y3)

    /* Interpolates between the projections of both shapes. The viewer is at a distance of 512, and blend is the
       weight of the flat one. */
    blend_steps = 50;
    for (e = 0, blend = 50; e < blend_steps; e++) {
        for (k = 0, h = 0; k < 693; k += 3, h += 2) {
            x = transition_saved_points[k];
            y = transition_saved_points[k + 1];
            z = transition_saved_points[k + 2];
            tx = bounce_shape_points[k];
            ty = bounce_shape_points[k + 1];
            tz = bounce_shape_points[k + 2];
            x = x * 512 / (z + 512);
            y = y * 512 / (z + 512);
            tx = tx * 512 / (512 - tz);
            ty = ty * 512 / (512 - tz);
            u = (x - tx) * blend / blend_steps + tx;
            v = ty + (y - ty) * blend / blend_steps;
            bounce_screen_points[h] = u + SCREEN_WIDTH / 2;
            bounce_screen_points[h + 1] = v + SCREEN_HEIGHT / 2;
        }
        vdp1_wait_draw_end();
        transition_bounce_write_pieces();
        transition_show_frame();
        blend--;
    }

    /* Each point is rotated by spin in the plane of the image and by tilt around the vertical axis, and projected
       after that. */
    center_x = SCREEN_WIDTH / 2;
    center_y = SCREEN_HEIGHT / 2;
    speed_x = 8;
    speed_y = 0;
    at_floor = 0;
    at_side = 0;
    spin = 0;
    spinning = 0;
    bounced_left = 0;
    tilt = 0;
    do {
        if (spinning != 0)
            spin += 2;
        tilt_cosine = SINE(tilt + 64);
        tilt_sine = SINE(tilt);
        spin_cosine = SINE(spin + 64);
        spin_sine = SINE(spin);
        speed_y++;
        if (center_x > 255 && at_side == 0) {
            PLAY_BOUNCE()
            speed_x = -speed_x + 1;
            at_side = 1;
        }
        if (center_x <= 64 && at_side == 0) {
            PLAY_BOUNCE()
            speed_x = -speed_x - 1;
            bounced_left = 1;
            at_side = 1;
        } else if (center_x > 65 || center_x < 255) /* always true */
            at_side = 0;
        if (center_y > 160 && at_floor == 0 && bounced_left == 0) {
            PLAY_BOUNCE()
            speed_y = -speed_y + 2;
            at_floor = 1;
            spinning = 1;
        } else if (center_y <= 160)
            at_floor = 0;
        center_x += speed_x / 4;
        center_y += speed_y / 4;
        for (screen_index = 0, k = 0; k < 693; screen_index += 2, k += 3) {
            u = bounce_shape_points[k];
            v = bounce_shape_points[k + 1];
            pz = bounce_shape_points[k + 2];
            turned_v = u * spin_sine + v * spin_cosine;
            turned_u = u * spin_cosine - v * spin_sine;
            turned_v >>= 8;
            turned_u >>= 8;
            depth = -pz * tilt_cosine - turned_u * tilt_sine;
            across = -pz * tilt_sine + turned_u * tilt_cosine;
            depth >>= 8;
            across >>= 8;
            bounce_screen_points[screen_index] = across * 512 / (depth + 512);
            bounce_screen_points[screen_index + 1] = turned_v * 512 / (depth + 512);
            bounce_screen_points[screen_index] += center_x;
            bounce_screen_points[screen_index + 1] += center_y;
        }
        vdp1_wait_draw_end();
        transition_bounce_write_pieces();
        transition_show_frame();
        tilt++;
    } while (center_y <= 288);
    BLACKEN_SPRITES();
}

void transition_hold(void) {
    u16 frame;

    piece_rows = 1;
    piece_columns = 1;
    transition_cut_picture();
    frame_change_set_interval(1);
    for (frame = 0; frame <= 200; frame++)
        transition_show_frame();
    vdp2_set_color_offset(0, LAYER_NBG0 | LAYER_NBG1, 0, 0, 0);
}

/* Levels take the number from level_transition_numbers, vignettes from world_picture_transitions. The screen is black
   afterwards, except after transition_hold. */
void transition_show(u16 transition) {
    piece_commands = (u16 *)VDP1_MEMORY;
    transition_image_pointer = transition_image_buffer;
    transition_sprite_type = 1;
    color_offset_red = level_color_offset_red;
    color_offset_green = level_color_offset_green;
    color_offset_blue = level_color_offset_blue;
    if (transition_picture_type == TRANSITION_FROM_VIGNETTE) {
        UNDECLARED(vdp2_hide_nbg1)();
        UNDECLARED(vdp2_hide_nbg0)();
    }
    UNDECLARED(vdp2_set_back_color)(0x7FFF);
    vdp2_set_color_offset(0, LAYER_SPRITES, level_color_offset_red, level_color_offset_green, level_color_offset_blue);
    switch (transition) {
    case SHOW_ROLL_UP:
        transition_roll_up();
        break;
    case SHOW_ROLL_LEFT:
        transition_roll_left();
        break;
    case SHOW_OPEN_MIDDLE:
        transition_open_middle();
        break;
    case SHOW_FOLD_AND_SPIN:
        transition_fold_and_spin();
        break;
    case SHOW_TUMBLE:
        transition_tumble();
        break;
    case SHOW_STACK_AND_SPIN:
        transition_stack_and_spin();
        break;
    case SHOW_RIPPLE:
        transition_ripple();
        break;
    case SHOW_FALL_APART:
        transition_fall_apart();
        break;
    case SHOW_BOUNCE:
        transition_bounce();
        break;
    case SHOW_HOLD:
        transition_hold();
        break;
    default:
        transition_shatter();
        break;
    }
    if (transition != SHOW_HOLD) {
        vdp2_set_color_offset(0, LAYER_SPRITES, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
        vdp2_set_color_offset(1, LAYER_NBG0 | LAYER_NBG1, OFFSET_TO_BLACK, OFFSET_TO_BLACK, OFFSET_TO_BLACK);
        fade_running = 1;
    } else if (current_world == WORLD_PICTURE_CITY && level_background_pages[current_world][current_level - 1] == 0) {
        vdp2_set_color_calc_ratio(LAYER_SPRITES, 15);
    }
    transition_restore_vdp1_memory();
    if (transition_picture_type == TRANSITION_VIGNETTE_SHOWN) {
        UNDECLARED(vdp2_show_nbg1)();
        UNDECLARED(vdp2_show_nbg0)();
    }
    if (current_world == WORLD_BAND_LAND && (level_background_pages[current_world][current_level - 1] == 1
            || level_background_pages[current_world][current_level - 1] == 2))
        vdp2_set_priority(LAYER_SPRITES, 2);
    else
        vdp2_set_priority(LAYER_SPRITES, 3);
    UNDECLARED(vdp2_set_back_color)(0x8000);
}
