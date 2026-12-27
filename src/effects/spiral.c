/* The spiral behind the result of a timed level is a band of gouraud-shaded quads. It is computed once and then rotated
   in every frame while the colors move along it. */
#include "common.h"
#include "arithmetic.h"
#include "draw_command.h"
#include "effects.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_vdp.h"

#define PATCHES 128
#define PATCHES_IN_A_TURN 16

/* 256 to a turn (as in sine_table) */
#define QUARTER_TURN 64

/* The gouraud tables are at an offset in VDP1 memory, the patches in work RAM high. */
#define PATCH_TABLE 0x060D3200
#define GOURAUD_TABLE 0x69FB8

/* Gouraud shading adds the corner color minus 16 to each component. With a base color of 16 the corner colors come
   out unchanged. */
#define COLOR_UNCHANGED 0xC210

/* relative to the center before the rotation */
typedef struct {
    s32 x;
    s32 y;
} Point;

/* The corners are outer end, outer start, inner start and inner end. */
typedef struct {
    Point corners[4];
    s16 colors[4];
} SpiralPatch;

extern SpiralPatch *spiral_patches;
extern s16 spiral_colors[256];
extern u16 spiral_color_offset;   /* index of the first color on the band */
extern u32 spiral_colors_address; /* of the next patch (offset in VDP1 memory) */
extern u16 spiral_gouraud[4];
extern s32 spiral_center_x;       /* on the screen */
extern s32 spiral_center_y;
extern u16 spiral_angle;

/* A patch covers 1/16 turn and starts where the previous one ended. The outer edge moves out by 2 pixels per patch
   (radius is in 1/256 pixel) and is the inner edge of the patch one turn later. */
void spiral_build(void) {
    u16 radius = 256;
    u16 cos_angle = QUARTER_TURN;
    u16 sin_angle = 0;
    u16 i;

    spiral_patches->corners[0].x = 1;
    spiral_patches->corners[0].y = 0;
    spiral_patches->corners[1].x = 0;
    spiral_patches->corners[1].y = 0;
    spiral_patches->corners[2].x = 0;
    spiral_patches->corners[2].y = 0;
    spiral_patches->corners[3].x = 0;
    spiral_patches->corners[3].y = 0;
    spiral_patches->colors[0] = spiral_colors[0];
    spiral_patches->colors[2] = spiral_colors[0];
    for (i = 1; i < PATCHES; i++) {
        if (i < PATCHES_IN_A_TURN) {
            spiral_patches[i].corners[0].x = sine_table[cos_angle] * radius / 65536;
            spiral_patches[i].corners[0].y = sine_table[sin_angle] * radius / 65536;
            spiral_patches[i].corners[1].x = spiral_patches[i - 1].corners[0].x;
            spiral_patches[i].corners[1].y = spiral_patches[i - 1].corners[0].y;
            spiral_patches[i].corners[2].x = 0;
            spiral_patches[i].corners[2].y = 0;
            spiral_patches[i].corners[3].x = 0;
            spiral_patches[i].corners[3].y = 0;
        } else {
            spiral_patches[i].corners[0].x = sine_table[cos_angle] * radius / 65536;
            spiral_patches[i].corners[0].y = sine_table[sin_angle] * radius / 65536;
            spiral_patches[i].corners[1].x = spiral_patches[i - 1].corners[0].x;
            spiral_patches[i].corners[1].y = spiral_patches[i - 1].corners[0].y;
            spiral_patches[i].corners[2].x = spiral_patches[i - PATCHES_IN_A_TURN].corners[1].x;
            spiral_patches[i].corners[2].y = spiral_patches[i - PATCHES_IN_A_TURN].corners[1].y;
            spiral_patches[i].corners[3].x = spiral_patches[i - PATCHES_IN_A_TURN].corners[0].x;
            spiral_patches[i].corners[3].y = spiral_patches[i - PATCHES_IN_A_TURN].corners[0].y;
        }
        spiral_patches[i].colors[0] = spiral_colors[i];
        spiral_patches[i].colors[1] = spiral_patches[i - 1].colors[0];
        spiral_patches[i].colors[2] = spiral_patches[i - 1].colors[3];
        spiral_patches[i].colors[3] = spiral_colors[i];
        sin_angle += 256 / PATCHES_IN_A_TURN;
        cos_angle += 256 / PATCHES_IN_A_TURN;
        sin_angle %= 256;
        radius += 512;
        cos_angle %= 256;
    }
}

#define TURNED_X(CORNER) \
    ((patch->corners[CORNER].x * cos - patch->corners[CORNER].y * sin) / 256 + spiral_center_x)
#define TURNED_Y(CORNER) \
    ((patch->corners[CORNER].x * sin + patch->corners[CORNER].y * cos) / 256 + spiral_center_y)

/* The first frame of the result screen builds the spiral and suppresses the level's fade-out. The center moves on a
   circle with a radius of 16 pixels. */
void spiral_draw(void) {
    u16 i;
    s32 cos;
    s32 sin;
    s32 x0;
    s32 x1;
    s32 x2;
    s32 x3;
    s32 y0;
    s32 y1;
    s32 y2;
    s32 y3;
    s16 *command;
    SpiralPatch *patch;
    SpiralPatch *base;
    s32 n;
    u8 *to;
    u8 *from;

    spiral_colors_address = GOURAUD_TABLE;
    if (screen_frame_count == 0) {
        spiral_patches = (SpiralPatch *)PATCH_TABLE;
        spiral_build();
        skip_level_fade_out = 1;
        spiral_angle = 0;
        spiral_color_offset = 0;
    }
    spiral_angle += 8;
    cos = sine_table[(spiral_angle + QUARTER_TURN) % 256];
    sin = sine_table[spiral_angle % 256];
    spiral_center_x = cos / 16 + 160;
    spiral_center_y = sin / 16 + 112;
    for (i = 1; i < PATCHES; i++) {
        /* Plain indexing with i compiles differently. */
        base = spiral_patches;
        n = i;
        patch = (SpiralPatch *)(n * sizeof(SpiralPatch) + (s32)base);
        x0 = TURNED_X(0);
        y0 = TURNED_Y(0);
        x1 = TURNED_X(1);
        y1 = TURNED_Y(1);
        x2 = TURNED_X(2);
        y2 = TURNED_Y(2);
        x3 = TURNED_X(3);
        y3 = TURNED_Y(3);
        command = (s16 *)vdp1_command_cursor;
        command[CMD_COLOR] = COLOR_UNCHANGED;
        command[CMD_X1] = x0;
        command[CMD_Y1] = y0;
        command[CMD_X2] = x1;
        command[CMD_Y2] = y1;
        command[CMD_X3] = x2;
        command[CMD_Y3] = y2;
        command[CMD_X4] = x3;
        command[CMD_Y4] = y3;
        command[CMD_CONTROL] = DRAW_POLYGON;
        command[CMD_MODE] = MODE_RGB_GOURAUD | MODE_DRAW_TRANSPARENT;
        command[CMD_GOURAUD] = spiral_colors_address >> 3;
        command += CMD_WORDS;
        vdp1_command_cursor = (s32)command;
        spiral_gouraud[0] = patch->colors[0];
        spiral_gouraud[1] = patch->colors[1];
        spiral_gouraud[2] = patch->colors[2];
        spiral_gouraud[3] = patch->colors[3];
        to = (u8 *)(spiral_colors_address + VDP1_MEMORY);
        from = (u8 *)spiral_gouraud;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        spiral_colors_address += sizeof(spiral_gouraud);
    }
    spiral_color_offset += 2;
    spiral_color_offset %= 256;
    /* Out of bounds, since i is PATCHES here. Probably meant for patch 0, whose colors stay at their initial
       values. */
    spiral_patches[i].colors[0] = spiral_colors[spiral_color_offset];
    spiral_patches[i].colors[3] = spiral_colors[spiral_color_offset];
    for (i = 1; i < PATCHES; i++) {
        spiral_patches[i].colors[0] = spiral_colors[(spiral_color_offset + i) % 256];
        spiral_patches[i].colors[1] = spiral_patches[i - 1].colors[0];
        spiral_patches[i].colors[2] = spiral_patches[i - 1].colors[3];
        spiral_patches[i].colors[3] = spiral_colors[(spiral_color_offset + i) % 256];
    }
}
