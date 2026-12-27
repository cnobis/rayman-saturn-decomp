/* Cuts the image into pieces and writes their commands.

   VDP1 memory has to hold the pixels of each piece in one block, but the space is in use. transition_cut_picture
   therefore swaps the pixels of the image with whatever is there, and transition_restore_vdp1_memory copies the old
   contents back from the image. */
#include "common.h"
#include "arithmetic.h"
#include "graphics.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "transitions.h"

#define PIECES_AT 0x57800 /* offset of the pixels in VDP1 memory */
#define PIECE_COLORS ((u16 *)(VDP1_MEMORY + PIECES_AT))
#define MOST_PIECES 288

/* JUMP_RETURN has no effect here, because the list is not called as a subroutine. */
#define DRAWN_PIECE (JUMP_RETURN | DRAW_DISTORTED_SPRITE)

/* DrawCommand with unsigned fields */
typedef struct {
    u16 control;
    u16 link;
    u16 mode;
    u16 color;
    u16 character;
    u16 size;
    u16 x;
    u16 y;
    u16 x2;
    u16 y2;
    u16 x3;
    u16 y3;
    u16 x4;
    u16 y4;
    u16 gouraud;
    u16 unused;
} PieceCommand;

/* The list is assembled in work RAM: clipping, origin, the pieces, end. transition_piece_list is the part from the
   first piece on. */
extern PieceCommand transition_command_list[COMMANDS_BEFORE_PIECES + MOST_PIECES];
extern PieceCommand transition_piece_list[MOST_PIECES];
extern PieceCommand transition_fixed_commands[3];

#define GRID_ROWS 15                      /* one more than the pieces in each direction */
#define GRID_COLUMNS 21
#define RING_COUNT 75
#define RING_AT_REST 512
extern u16 ripple_wave_table[RING_COUNT]; /* read from the last entry to the first */

/* four point numbers for each of the 200 pieces */
extern u16 bounce_piece_points[800];

/* The first frame replaces a vignette by its pieces and returns the frame buffers to automatic swapping.

   The two back colors look like a timing display (black while the program waits and white while it works). They never
   show, because vdp2_set_back_color only writes them after a call that nothing makes. */
void transition_show_frame(void) {
    vdp2_set_back_color(0);
    if (transition_picture_type == TRANSITION_FROM_VIGNETTE) {
        transition_picture_type = TRANSITION_VIGNETTE_SHOWN;
        *vdp1_frame_change_register = FRAME_CHANGE_EACH_VBLANK;
    }
    frame_change_wait();
    frame_change_set_interval(1);
    vdp2_set_back_color(0x7FFF);
    vdp2_set_priority(LAYER_SPRITES, 7);
    vdp2_set_color_calc_ratio(LAYER_SPRITES, 32); /* off */
    vdp2_set_color_offset(1, LAYER_NBG0 | LAYER_NBG1, -255, -255, -255);
}

void transition_cut_picture(void) {
    u16 h;
    u16 w;
    u16 x;
    u16 y;
    u16 i;
    u16 j;
    u16 pixel;
    u16 *dst;
    u16 *src;
    s32 line;
    PieceCommand *command;

    h = SCREEN_HEIGHT / piece_rows;
    w = SCREEN_WIDTH / piece_columns;
    dst = PIECE_COLORS;
    for (y = 0; y < piece_rows; y++) {
        for (x = 0; x < piece_columns; x++) {
            line = y * h * IMAGE_WIDTH + IMAGE_SCREEN_START;
            src = transition_image_pointer + (line + x * w);
            /* line i and pixel j of the piece */
            for (i = 0; i < h; i++) {
                for (j = 0; j < w; j++) {
                    pixel = *dst;
                    *dst = *src;
                    dst++;
                    *src = pixel;
                    src++;
                }
                src += IMAGE_WIDTH - w;
            }
        }
    }
    /* Here j is the row of the piece and i its column. */
    for (j = 0; j < piece_rows; j++) {
        for (i = 0; i < piece_columns; i++) {
            command = &transition_piece_list[i + j * piece_columns];
            command->color = 2;
            command->x = i * w;
            command->y = j * h;
            command->x2 = (u16)(w - 1) + i * w;
            command->y2 = j * h;
            command->x3 = (u16)(w - 1) + i * w;
            command->y3 = (u16)(h - 1) + j * h;
            command->x4 = i * w;
            command->y4 = (u16)(h - 1) + j * h;
            command->character = (w * h * (i + j * piece_columns) * 2 + PIECES_AT) >> 3;
            command->size = (w / 8 << 8) + h;
            command->control = DRAW_DISTORTED_SPRITE;
            command->mode = MODE_RGB;
        }
    }
    memcpy(&transition_command_list[0], &transition_fixed_commands[0], CMD_BYTES);
    memcpy(&transition_command_list[1], &transition_fixed_commands[1], CMD_BYTES);
    memcpy(&transition_command_list[piece_rows * piece_columns + COMMANDS_BEFORE_PIECES],
           &transition_fixed_commands[2], CMD_BYTES);
    memcpy((void *)VDP1_MEMORY, transition_command_list, sizeof(transition_command_list));
}

void transition_restore_vdp1_memory(void) {
    u16 h;
    u16 w;
    u16 x;
    u16 y;
    u16 pixel_row;
    u16 pixel_column;
    u16 *dst;
    u16 *src;

    h = SCREEN_HEIGHT / piece_rows;
    w = SCREEN_WIDTH / piece_columns;
    dst = PIECE_COLORS;
    for (y = 0; y < piece_rows; y++) {
        for (x = 0; x < piece_columns; x++) {
            src = transition_image_pointer + (y * h * IMAGE_WIDTH + x * w + IMAGE_SCREEN_START);
            for (pixel_row = y * h; pixel_row < y * h + h; pixel_row++) {
                for (pixel_column = x * w; pixel_column < x * w + w; pixel_column++) {
                    *dst = *src;
                    src++;
                    dst++;
                }
                src += IMAGE_WIDTH - w;
            }
        }
    }
}

/* Scaled by 256. A turn has 256 steps */
#define LOOK_UP(RESULT, ANGLE) \
    angle = ANGLE; \
    if (angle > 255) \
        angle -= 256; \
    RESULT = sine_table[angle];
#define TURN_BY(ANGLE) \
    LOOK_UP(cosine, (ANGLE) + 64) \
    LOOK_UP(sine, ANGLE)

#define ADVANCE_ANGLE(I) \
    piece_angles[I] += piece_spins[I]; \
    if (piece_angles[I] > 255) \
        piece_angles[I] -= 256;

/* One frame of transition_shatter. piece_corners only holds the flight of the pieces. Their rotation and the
   perspective go straight into the commands. A piece comes no closer than a depth of about 50. */
void transition_shatter_update(u16 n) {
    s32 cx;
    s32 cy;
    s32 cz;
    s32 i;
    s32 j;
    s32 corners_start;
    s32 command;
    s32 o;
    u16 k;
    s32 x;
    s32 y;
    s32 z;
    s32 turned;
    s32 cosine;
    s32 sine;
    u16 angle;

    for (i = 0, command = COMMANDS_BEFORE_PIECES; i < n; i++, command++) {
        corners_start = i * 12;
        o = i * 3;
        /* midpoint of a diagonal */
        cx = (piece_corners[corners_start + 6] - piece_corners[corners_start]) / 2 + piece_corners[corners_start];
        cy = (piece_corners[corners_start + 7] - piece_corners[corners_start + 1]) / 2
            + piece_corners[corners_start + 1];
        cz = (piece_corners[corners_start + 8] - piece_corners[corners_start + 2]) / 2
            + piece_corners[corners_start + 2];
        for (k = 0, j = 0; k <= 6; k += 2, j += 3) {
            piece_corners[corners_start + j] += piece_speeds[o];
            piece_corners[corners_start + j + 1] += piece_speeds[o + 1];
            if (piece_corners[corners_start + j + 2] < 50)
                piece_speeds[o + 2] = 0;
            piece_corners[corners_start + j + 2] += piece_speeds[o + 2];
            x = piece_corners[corners_start + j];
            y = piece_corners[corners_start + j + 1];
            z = piece_corners[corners_start + j + 2];
            x -= cx;
            y -= cy;
            z -= cz;

            TURN_BY(piece_angles[o])
            turned = x * cosine - y * sine;
            y = x * sine + y * cosine;
            x = turned >> 8;
            y >>= 8;

            TURN_BY(piece_angles[o + 1])
            turned = z * sine + x * cosine;
            z = z * cosine - x * sine;
            x = turned >> 8;
            z >>= 8;

            /* A single sum compiles differently. */
            TURN_BY(piece_angles[o + 2])
            turned = z * sine;
            turned += y * cosine;
            z = z * cosine - y * sine;
            y = turned >> 8;
            z >>= 8;

            z += cz;
            if (z != 0) {
                x = (x << 8) / z;
                y = (y << 8) / z;
            }
            x += cx;
            y += cy;
            /* Both conditions are always true. */
            if ((s16)x > -40 || (s16)x < SCREEN_WIDTH + 40)
                piece_commands[k + command * CMD_WORDS + CMD_X1] = x;
            if ((s16)y > -40 || (s16)y < SCREEN_HEIGHT + 40)
                piece_commands[k + command * CMD_WORDS + CMD_Y1] = y;
        }
        ADVANCE_ANGLE(o)
        ADVANCE_ANGLE(o + 1)
        ADVANCE_ANGLE(o + 2)
    }
}

void transition_ripple_init(u16 *rest, u16 *moved, u16 *rings) {
    u16 k, j, i;
    u16 h = 16, w = h;
    s32 x, y;

    for (j = 0, k = 0; j < GRID_ROWS; j++) {
        for (i = 0; i < GRID_COLUMNS; i++) {
            x = i * w;
            rest[k] = x;
            y = j * h;
            rest[k + 1] = y;
            moved[k] = x;
            moved[k + 1] = y;
            k += 2;
        }
    }
    for (j = 0; j < RING_COUNT; j++)
        rings[j] = RING_AT_REST;
}

/* The screen is divided into 75 rings around its center. Each has a scale that pushes its points outward or pulls them
   in. RING_AT_REST leaves them in place. The scales move on by one ring in every frame, so the waves travel to the
   edge.

   At the center new waves come from ripple_wave_table. Once that is used up, the scale of the outermost ring is fed
   back in. After 300 frames the center stays at rest. */
void transition_ripple_update(u16 rest[][2], u16 moved[][2], u16 *rings, u16 *time, u16 *wave) {
    u16 j, i;
    s32 y, x, ring;
    u16 scale;
    u16 n;
    u16 inner;

    if (transition_picture_type != TRANSITION_FROM_VIGNETTE && *time <= 599 && rings[0] == RING_AT_REST) {
        if (++ripple_sound_turn % 2 == 1 && transition_sound_volume != 0)
            PLAY_TRANSITION_KEY(transition_sound_number, transition_sound_volume - 60);
        if (++transition_sound_number > KEY_RIPPLE_LAST)
            transition_sound_number = KEY_RIPPLE_FIRST;
    }
    *time += 2;
    /* The points on the edge of the screen are fixed. */
    for (j = 1; j < GRID_ROWS - 1; j++)
        for (i = 1; i < GRID_COLUMNS - 1; i++) {
            x = rest[j * GRID_COLUMNS + i][0];
            y = rest[j * GRID_COLUMNS + i][1];
            y -= SCREEN_HEIGHT / 2;
            x -= SCREEN_WIDTH / 2;
            ring = (x * x + y * y) / 512;
            scale = rings[ring];
            x = x * RING_AT_REST / scale;
            y = y * RING_AT_REST / scale;
            x += SCREEN_WIDTH / 2;
            y += SCREEN_HEIGHT / 2;
            moved[j * GRID_COLUMNS + i][0] = x;
            moved[j * GRID_COLUMNS + i][1] = y;
        }
    if (*wave != 0) {
        (*wave)--;
        inner = ripple_wave_table[*wave];
    } else
        inner = rings[RING_COUNT - 1];
    if (*time > 600 && rings[0] == RING_AT_REST)
        inner = RING_AT_REST;
    for (n = RING_COUNT - 1; n != 0; n--)
        rings[n] = rings[n - 1];
    rings[0] = inner;
}

/* The right and lower corners stop one pixel short of the neighboring piece. */
void transition_ripple_write_pieces(u16 *grid) {
    u16 i, j, k;
    u16 *command, *point, *corners;
    s32 list;

    for (i = 0, k = 0; i < GRID_ROWS - 1; i++) {
        for (j = 0; j < GRID_COLUMNS - 1; j++, k++) {
            /* Both addresses have to be computed in bytes. */
            list = (s32)piece_commands;
            command = (u16 *)(k * CMD_BYTES + list);
            corners = &command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_X1];
            point = (u16 *)((k + i) * 4 + (s32)grid);
            *corners = point[0];
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_Y1] = point[1];
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_X2] = point[2] - 1;
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_Y2] = point[3];
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_X3] = point[2 * GRID_COLUMNS + 2] - 1;
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_Y3] = point[2 * GRID_COLUMNS + 3] - 1;
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_X4] = point[2 * GRID_COLUMNS];
            command[COMMANDS_BEFORE_PIECES * CMD_WORDS + CMD_Y4] = point[2 * GRID_COLUMNS + 1] - 1;
        }
    }
}

/* Pieces seen from behind are skipped. The cross product of the diagonals shows which way a piece faces. */
void transition_bounce_write_pieces(void) {
    s32 x0, y0, x1, y1, x2, y2, x3, y3;
    s32 dx, dy;
    u16 i, j;
    u16 k;

    for (i = 0, j = 0; i < 200; i++, j += 4) {
        k = bounce_piece_points[j];
        x0 = bounce_screen_points[k * 2];
        y0 = bounce_screen_points[k * 2 + 1];
        k = bounce_piece_points[j + 1];
        x1 = bounce_screen_points[k * 2];
        y1 = bounce_screen_points[k * 2 + 1];
        k = bounce_piece_points[j + 2];
        x2 = bounce_screen_points[k * 2];
        y2 = bounce_screen_points[k * 2 + 1];
        k = bounce_piece_points[j + 3];
        x3 = bounce_screen_points[k * 2];
        y3 = bounce_screen_points[k * 2 + 1];
        dy = y0 - y2;
        dx = x1 - x3;
        if ((x0 - x2) * (y1 - y3) - dy * dx > 0) {
            PIECE_WORD(i, CMD_CONTROL) = DRAWN_PIECE;
            PIECE_WORD(i, CMD_X1) = x0;
            PIECE_WORD(i, CMD_Y1) = y0;
            PIECE_WORD(i, CMD_X2) = x1;
            PIECE_WORD(i, CMD_Y2) = y1;
            PIECE_WORD(i, CMD_X3) = x2;
            PIECE_WORD(i, CMD_Y3) = y2;
            PIECE_WORD(i, CMD_X4) = x3;
            PIECE_WORD(i, CMD_Y4) = y3;
        } else {
            PIECE_WORD(i, CMD_CONTROL) = JUMP_SKIP;
        }
    }
}
