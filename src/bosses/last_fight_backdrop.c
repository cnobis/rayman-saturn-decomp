/* The backdrop of the last fight is a row of five stained glass windows with the faces of bosses. They are gouraud
   shaded sprites, and all of the light effects come from rewriting their five gouraud tables:

   backdrop_flicker_glow is a red glow from below in parts 1 and 2, backdrop_fade_glow puts it out at the end of part 2,
   backdrop_sweep moves a band of light back and forth in part 3, and backdrop_flash runs when a mixed boss is hit.

   When the fight is won the backdrop breaks into 18 shards. The level loop uploads the tables and draws whichever of
   the two is current. */
#include "common.h"
#include "arithmetic.h"
#include "console.h"
#include "draw_command.h"
#include "graphics.h"
#include "last_fight.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "sound.h"
#include "sounds.h"

/* The VDP1 subtracts 16 from each 5 bit gouraud component before adding it, so MIDDLE_GRAY still darkens by one
   step. */
#define GRAY(LEVEL) ((LEVEL) * 0x421)
#define MIDDLE_GRAY GRAY(15)
#define DARK_GRAY GRAY(8)
#define LIGHT_GRAY GRAY(30)

/* Offsets in VDP1 memory. Each gouraud table directly follows its picture. */
#define PICTURE_1 0x72E00
#define COLORS_1 0x75DC0
#define PICTURE_2 0x75DE0
#define COLORS_2 0x78460
#define PICTURE_3 0x78480
#define COLORS_3 0x7A6A0
#define PICTURE_4 0x7A6C0
#define COLORS_4 0x7C7C0
#define PICTURE_5 0x7C7E0
#define COLORS_5 0x7FDE0

/* four entries per shard (directly behind the picture) */
#define SHARD_COLORS (EXPLOSION_PICTURE_MEMORY + sizeof(explosion_picture))

/* The backdrop's own layer behind the sprites */
#define SET_COLOR_OFFSET(RED, GREEN, BLUE) vdp2_set_color_offset(0, LAYER_NBG1, RED, GREEN, BLUE)

/* Gouraud tables, clockwise from the upper left corner */
extern s16 backdrop_colors_1[4];
extern s16 backdrop_colors_2[4];
extern s16 backdrop_colors_3[4];
extern s16 backdrop_colors_4[4];
extern s16 backdrop_colors_5[4];

extern s16 backdrop_flash_frames_left;
extern s16 backdrop_sweep_position; /* 0 to 256 */
extern s16 backdrop_sweep_speed;
extern s16 backdrop_glow_strength;  /* 0 to 31 */
extern s16 backdrop_glow_direction; /* 1 or -1 */

typedef struct {
    s16 corners[4 * 3]; /* x, y, z of each corner, relative to the center */
    s16 x;              /* center */
    s16 y;
    s16 z;       /* scale: 1024 is original size, larger is nearer */
    s16 speed_x; /* x and y speed in 1/256 pixel per frame */
    s16 speed_y;
    s16 speed_z;
    u8 angle_x; /* 256 to a turn */
    u8 angle_y;
    u8 angle_z;
    u8 turns_and_bounces; /* rotation speed around x, y and z, two bits each, then the bounces left. 3 never bounces */
} Shard;

#define SHARD_COUNT 18
#define SHARD_BOUNCES 3
#define SHARD_TURNS 0xFC

extern s16 shard_pictures[SHARD_COUNT][3]; /* character address, size and gouraud address for the command */
extern Shard shards_at_start[SHARD_COUNT];
extern Shard flying_shards[SHARD_COUNT];
extern u16 shards_frame_count; /* since the backdrop broke */

/* Leftover debug values (never read) */
extern u16 shard_watched_index;
extern s16 shard_watched_angle_x;
extern s16 shard_watched_angle_y;
extern s16 shard_watched_angle_z;
extern s16 shard_watched_start_angle_x;
extern s16 shard_watched_start_angle_y;
extern s16 shard_watched_start_angle_z;

s32 backdrop_colors_copy_to_vdp1(void) {
    memcpy((void *)(VDP1_MEMORY + COLORS_1), backdrop_colors_1, 8);
    memcpy((void *)(VDP1_MEMORY + COLORS_2), backdrop_colors_2, 8);
    memcpy((void *)(VDP1_MEMORY + COLORS_3), backdrop_colors_3, 8);
    memcpy((void *)(VDP1_MEMORY + COLORS_4), backdrop_colors_4, 8);
    memcpy((void *)(VDP1_MEMORY + COLORS_5), backdrop_colors_5, 8);
}

#define ADD_PICTURE(PICTURE, COLORS, WIDTH, HEIGHT, X, Y)                                                     \
    COMMAND->control = DRAW_SPRITE;                                                                           \
    COMMAND->mode = MODE_RGB_GOURAUD;                                                                \
    COMMAND->gouraud = (s16)((COLORS) / 8);                                                             \
    COMMAND->character = (s16)((PICTURE) / 8);                                                                  \
    COMMAND->size = (WIDTH) / 8 << 8 | (HEIGHT);                                                              \
    COMMAND->x = X;                                                                                           \
    COMMAND->y = Y;                                                                                           \
    vdp1_command_cursor += CMD_BYTES

s32 backdrop_draw(void) {
    ADD_PICTURE(PICTURE_1, COLORS_1, 56, 109, 7, 2);
    ADD_PICTURE(PICTURE_2, COLORS_2, 56, 88, 71, 45);
    ADD_PICTURE(PICTURE_3, COLORS_3, 56, 78, 132, 60);
    ADD_PICTURE(PICTURE_4, COLORS_4, 48, 88, 195, 44);
    ADD_PICTURE(PICTURE_5, COLORS_5, 64, 108, 245, 0);
}

s32 backdrop_start_flash(void) {
    backdrop_flash_frames_left = 63;
}

/* Another order of the assignments compiles differently. */
#define SET_ALL_CORNERS(TABLE, COLOR)                                                                         \
    TABLE[0] = COLOR;                                                                                         \
    TABLE[2] = COLOR;                                                                                         \
    TABLE[1] = COLOR;                                                                                         \
    TABLE[3] = COLOR

/* The pictures blink every two frames and get dimmer, and the layer behind them blinks along. Returns 1 when the flash
   is over. */
s32 backdrop_flash(s32 pictures) {
    u16 remaining;
    s16 color;

    if (backdrop_flash_frames_left == 0) {
        SET_COLOR_OFFSET(0, 0, 0);
        return 1;
    }

    remaining = --backdrop_flash_frames_left;
    color = MIDDLE_GRAY;
    if ((remaining >> 1) & 1) {
        s32 step = remaining >> 2;

        color += ((step << 5) + step) + (step << 10);
        SET_COLOR_OFFSET(20, 20, 20);
    } else {
        SET_COLOR_OFFSET(0, 0, 0);
    }

    if (pictures & BACKDROP_SPRITE_1) {
        SET_ALL_CORNERS(backdrop_colors_1, color);
    }
    if (pictures & BACKDROP_SPRITE_2) {
        SET_ALL_CORNERS(backdrop_colors_2, color);
    }
    if (pictures & BACKDROP_SPRITE_3) {
        SET_ALL_CORNERS(backdrop_colors_3, color);
    }
    if (pictures & BACKDROP_SPRITE_4) {
        SET_ALL_CORNERS(backdrop_colors_4, color);
    }
    if (pictures & BACKDROP_SPRITE_5) {
        SET_ALL_CORNERS(backdrop_colors_5, color);
    }
    return 0;
}

s32 backdrop_start_sweep(void) {
    backdrop_sweep_position = 0;
    backdrop_sweep_speed = 1;
}

/* Shade for an edge that the band reaches at position AT. The light is yellow, and swells and fades over 63 positions
   along the sine table. */
#define SWEEP_COLOR(COLOR, AT)                                                     \
    if (backdrop_sweep_position >= (AT) && backdrop_sweep_position <= (AT) + 62) { \
        COLOR = (255 + sine_table[(backdrop_sweep_position - (AT)) * 2 + 2]) / 2;  \
        COLOR = MIDDLE_GRAY + ((COLOR >> 5) + ((COLOR >> 5) << 5));                \
    } else                                                                         \
        COLOR = MIDDLE_GRAY

/* The right edge follows 8 positions behind the left. */
#define SWEEP_PICTURE(TABLE, AT)                                                                              \
    SWEEP_COLOR(color, AT);                                                                                   \
    TABLE[0] = color;                                                                                         \
    TABLE[3] = color;                                                                                         \
    SWEEP_COLOR(color, (AT) + 8);                                                                             \
    TABLE[1] = color;                                                                                         \
    TABLE[2] = color

/* speed only takes effect when the band turns around at either end. */
s32 backdrop_sweep(u8 speed) {
    u16 color;

    backdrop_sweep_position += backdrop_sweep_speed;
    if (backdrop_sweep_position > 255) {
        backdrop_sweep_speed = -speed;
        backdrop_sweep_position = 256;
    }
    if (backdrop_sweep_position <= 0) {
        backdrop_sweep_speed = speed;
        backdrop_sweep_position = 0;
    }
    SWEEP_PICTURE(backdrop_colors_1, 65);
    SWEEP_PICTURE(backdrop_colors_2, 81);
    SWEEP_PICTURE(backdrop_colors_3, 97);
    SWEEP_PICTURE(backdrop_colors_4, 113);
    SWEEP_PICTURE(backdrop_colors_5, 129);
}

#define SET_CORNERS(TABLE, UPPER_LEFT, UPPER_RIGHT, LOWER_RIGHT, LOWER_LEFT)                                  \
    TABLE[0] = UPPER_LEFT;                                                                                    \
    TABLE[1] = UPPER_RIGHT;                                                                                   \
    TABLE[2] = LOWER_RIGHT;                                                                                   \
    TABLE[3] = LOWER_LEFT

s32 backdrop_reset(void) {
    backdrop_glow_strength = 0;
    backdrop_glow_direction = 1;
    SET_CORNERS(backdrop_colors_1, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY);
    SET_CORNERS(backdrop_colors_2, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY);
    SET_CORNERS(backdrop_colors_3, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY);
    SET_CORNERS(backdrop_colors_4, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY);
    SET_CORNERS(backdrop_colors_5, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY, MIDDLE_GRAY);
}

/* The lower half of the pictures is lit red. Above half strength it turns yellow, the red reaches the upper corners,
   and the layer behind is tinted too. */
s32 backdrop_fade_glow(void) {
    u16 upper;
    u16 lower;

    upper = DARK_GRAY;
    lower = DARK_GRAY;
    if (backdrop_glow_strength <= 15) {
        lower += backdrop_glow_strength;
    } else {
        lower += ((backdrop_glow_strength - 16) << 5) + 15;
        upper += backdrop_glow_strength - 16;
    }
    SET_CORNERS(backdrop_colors_1, upper, upper, lower, lower);
    SET_CORNERS(backdrop_colors_2, upper, upper, lower, lower);
    SET_CORNERS(backdrop_colors_3, upper, upper, lower, lower);
    SET_CORNERS(backdrop_colors_4, upper, upper, lower, lower);
    SET_CORNERS(backdrop_colors_5, upper, upper, lower, lower);
    if (--backdrop_glow_strength < 0)
        backdrop_glow_strength = 0;
    if (backdrop_glow_strength > 16)
        SET_COLOR_OFFSET((backdrop_glow_strength - 16) << 1, 0, 0);
    else
        SET_COLOR_OFFSET(0, 0, 0);
}

/* The low 5 bits are red. */
#define FLICKERING(COLOR) COLOR + random_up_to(8)

/* Same light as backdrop_fade_glow plus random red per corner. The strength wanders between 0 and 31 by 0 or 1 per
   frame. */
s32 backdrop_flicker_glow(void) {
    s16 upper;
    s16 lower;

    upper = DARK_GRAY;
    lower = DARK_GRAY;
    if (backdrop_glow_strength <= 15) {
        lower += backdrop_glow_strength;
    } else {
        lower += (s16)(((backdrop_glow_strength - 16) << 5) + 15);
        upper += (u16)backdrop_glow_strength - 16;
    }
    SET_CORNERS(backdrop_colors_1, FLICKERING(upper), FLICKERING(upper), FLICKERING(lower), FLICKERING(lower));
    SET_CORNERS(backdrop_colors_2, FLICKERING(upper), FLICKERING(upper), FLICKERING(lower), FLICKERING(lower));
    SET_CORNERS(backdrop_colors_3, FLICKERING(upper), FLICKERING(upper), FLICKERING(lower), FLICKERING(lower));
    SET_CORNERS(backdrop_colors_4, FLICKERING(upper), FLICKERING(upper), FLICKERING(lower), FLICKERING(lower));
    SET_CORNERS(backdrop_colors_5, FLICKERING(upper), FLICKERING(upper), FLICKERING(lower), FLICKERING(lower));
    backdrop_glow_strength += backdrop_glow_direction == 1 ? UNDECLARED(random_up_to)(1)
                                                       : -UNDECLARED(random_up_to)(1);
    if (backdrop_glow_strength < 0) {
        backdrop_glow_strength = 0;
        backdrop_glow_direction = -backdrop_glow_direction;
    }
    if (backdrop_glow_strength > 31) {
        backdrop_glow_strength = 31;
        backdrop_glow_direction = -backdrop_glow_direction;
    }
    if (backdrop_glow_strength > 16)
        SET_COLOR_OFFSET((backdrop_glow_strength - 16) << 1, 0, 0);
    else
        SET_COLOR_OFFSET(0, 0, 0);
}

void shards_set_gouraud(s32 color) {
    u16 i;
    u16 *entry = (u16 *)SHARD_COLORS;

    for (i = 0; i < SHARD_COUNT * 4; i++)
        *entry++ = color;
}

/* Rotates around x, then y, then z. */
void point_rotate(s16 x, s16 y, s16 z, s16 *turned_x, s16 *turned_y, s16 *turned_z, u8 angle_x, u8 angle_y,
                  u8 angle_z) {
    s16 cosine;
    s16 sine;
    s16 new_x;
    s16 old_z;
    s16 old_x;
    u16 old_x_bits;

    cosine = sine_table[(angle_x + 64) & 255];
    sine = sine_table[angle_x];
    *turned_x = x;
    *turned_y = (cosine * y - sine * z) / 256;
    *turned_z = (sine * y + cosine * z) / 256;
    cosine = sine_table[(angle_y + 64) & 255];
    sine = sine_table[angle_y];
    old_x = *turned_x;
    old_z = *turned_z;
    new_x = (cosine * old_x + sine * old_z) / 256;
    *turned_z = (-sine * old_x + cosine * old_z) / 256;
    *turned_x = new_x;
    cosine = sine_table[(angle_z + 64) & 255];
    sine = sine_table[angle_z];
    /* compiles differently without the unsigned variable */
    old_x_bits = *turned_x;
    x = old_x_bits;
    y = *turned_y;
    new_x = (cosine * x - sine * y) / 256;
    *turned_y = (sine * x + cosine * y) / 256;
    *turned_x = new_x;
}

/* Always rotates the original corner, so rounding errors don't add up. */
#define TURN_CORNER(CORNER)                                                                                   \
    point_rotate(shards_at_start[i].corners[(CORNER) * 3], shards_at_start[i].corners[(CORNER) * 3 + 1],      \
                 shards_at_start[i].corners[(CORNER) * 3 + 2], &flying_shards[i].corners[(CORNER) * 3],       \
                 &flying_shards[i].corners[(CORNER) * 3 + 1], &flying_shards[i].corners[(CORNER) * 3 + 2],    \
                 flying_shards[i].angle_x, flying_shards[i].angle_y, flying_shards[i].angle_z)

/* The floor is lower on the screen for a nearer shard. */
#define SHARD_FLOOR ((flying_shards[i].z - 1024) / 16)

/* After the flash the shards fly for 300 frames. Those that start with 2 bounces bounce twice and lie still, those
   with 3 fall past the floor. They are very bright at first and return to their own colors by frame 228. */
s32 shards_update(void) {
    u16 i;

    if (backdrop_flash_frames_left) {
        backdrop_flash(BACKDROP_ALL_SPRITES);
        return;
    }
    if (shards_start_pending) {
        memcpy(flying_shards, shards_at_start, sizeof(flying_shards));
        shards_start_pending = 0;
        shards_frame_count = 0;
        UNDECLARED(sound_play)(SOUND_SHARDS_FLY);
    }
    if (++shards_frame_count > 300)
        return;
    if (shards_frame_count <= 63 && (shards_frame_count & 1))
        SET_COLOR_OFFSET((32 - shards_frame_count) >> 1, (32 - shards_frame_count) >> 1, 64 - shards_frame_count);
    else
        SET_COLOR_OFFSET(0, 0, 0);
    if (shards_frame_count <= 100)
        shards_set_gouraud(LIGHT_GRAY);
    else if (shards_frame_count <= 227) {
        u16 brightness = (228 - shards_frame_count) >> 3;
        shards_set_gouraud((u16)(brightness + (brightness << 5) + (brightness << 10)) + MIDDLE_GRAY);
    } else
        shards_set_gouraud(MIDDLE_GRAY);
    shard_watched_angle_x = flying_shards[shard_watched_index].angle_x;
    shard_watched_angle_y = flying_shards[shard_watched_index].angle_y;
    shard_watched_angle_z = flying_shards[shard_watched_index].angle_z;
    shard_watched_start_angle_x = shards_at_start[shard_watched_index].angle_x;
    shard_watched_start_angle_y = shards_at_start[shard_watched_index].angle_y;
    shard_watched_start_angle_z = shards_at_start[shard_watched_index].angle_z;
    for (i = 0; i < SHARD_COUNT; i++) {
        TURN_CORNER(0);
        TURN_CORNER(1);
        TURN_CORNER(2);
        TURN_CORNER(3);
        flying_shards[i].speed_y += 38.4;
        if (flying_shards[i].y > SHARD_FLOOR + 40 && (flying_shards[i].turns_and_bounces & SHARD_BOUNCES) == 2) {
            flying_shards[i].speed_y = -flying_shards[i].speed_y / 2;
            flying_shards[i].turns_and_bounces = (flying_shards[i].turns_and_bounces & SHARD_TURNS) | 1;
        }
        if (flying_shards[i].y > SHARD_FLOOR + 45 && (flying_shards[i].turns_and_bounces & SHARD_BOUNCES) == 1) {
            flying_shards[i].speed_x = flying_shards[i].speed_x / 2;
            flying_shards[i].speed_y = -flying_shards[i].speed_y / 2;
            flying_shards[i].speed_z = flying_shards[i].speed_z / 2;
            flying_shards[i].turns_and_bounces &= SHARD_TURNS;
        }
        if (flying_shards[i].y > SHARD_FLOOR + 50 && (flying_shards[i].turns_and_bounces & SHARD_BOUNCES) == 0) {
            flying_shards[i].speed_x = 0;
            flying_shards[i].speed_y = 0;
            flying_shards[i].speed_z = 0;
            flying_shards[i].turns_and_bounces &= SHARD_BOUNCES;
        }
        flying_shards[i].x += flying_shards[i].speed_x / 256;
        flying_shards[i].y += flying_shards[i].speed_y / 256;
        flying_shards[i].z += flying_shards[i].speed_z;
        flying_shards[i].angle_x += flying_shards[i].turns_and_bounces >> 6;
        flying_shards[i].angle_y += (flying_shards[i].turns_and_bounces >> 4) & 3;
        flying_shards[i].angle_z += (flying_shards[i].turns_and_bounces >> 2) & 3;
    }
}

/* The vanishing point is (160, 100). */
#define SHARD_SCREEN_X(CORNER) piece->x + (s16)(piece->corners[(CORNER) * 3] * scale / 1024 + 160)
#define SHARD_SCREEN_Y(CORNER) piece->y + (s16)(piece->corners[(CORNER) * 3 + 1] * scale / 1024 + 100)

s32 shards_draw(void) {
    DrawCommand *command;
    Shard *piece;
    u16 scale;
    u16 i;

    for (i = 0; i < SHARD_COUNT; i++) {
        command = COMMAND;
        command->control = DRAW_DISTORTED_SPRITE;
        command->mode = MODE_RGB_GOURAUD;
        command->character = shard_pictures[i][0];
        command->size = shard_pictures[i][1];
        piece = &flying_shards[i];
        scale = piece->z;
        command->x = SHARD_SCREEN_X(0);
        command->y = SHARD_SCREEN_Y(0);
        command->x2 = SHARD_SCREEN_X(1);
        command->y2 = SHARD_SCREEN_Y(1);
        command->x3 = SHARD_SCREEN_X(2);
        command->y3 = SHARD_SCREEN_Y(2);
        command->x4 = SHARD_SCREEN_X(3);
        command->y4 = SHARD_SCREEN_Y(3);
        command->gouraud = shard_pictures[i][2];
        vdp1_command_cursor = (s32)(command + 1);
    }
}

/* Sets the stack pointer for the movie player's launch. Unrelated to the backdrop. */
INCLUDE_ASM(main, stack_pointer_set);
