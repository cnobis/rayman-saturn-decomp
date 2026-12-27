/* The screen after a won side level. The first win shows the new life (a statue of the player that appears with a
   sparkle). Later wins show the time instead. */
#include "common.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/libc.h"
#include "lib/sega_vdp.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "text.h"
#include "world_map.h"

/* screen_frame_count */
enum {
    LIFE_FRAME = 62,
    LEAVE_FRAME = 240,
    BLACK_FRAME = 272
};

#define LIVES_SHOWN 1 /* the loops would handle a row of them */

#define DRAW_TEXT UNDECLARED(text_draw)

extern s8 time_result_first_text[12];
extern s8 time_result_repeat_top_text[12];
extern s8 time_result_repeat_middle_text[16];
extern u8 time_result_format[16]; /* seconds and frames */
extern u8 time_result_text[20];

extern Object *time_result_statues[LIVES_SHOWN];
extern Object *time_result_sparkles[LIVES_SHOWN];

INCLUDE_ASM(main, time_result_format);

s32 time_result_screen_update(void) {
    s16 i;
    s16 done;
    s16 entry;

    UNDECLARED(spiral_draw)();
    frame_dividers_advance();
    if (screen_frame_count == 0) {
        UNDECLARED(fade_in_begin)();
        entry = ((current_world - 1) << 5) - 1;
        entry += current_level;
        /* The clock started FRAMES_BEFORE_CLOCK after the level. */
        libc_sprintf(time_result_text, time_result_format, level_time_limits[entry] - 1 - level_time_left / 60,
                     (level_frame_count - FRAMES_BEFORE_CLOCK) % 60);
    }
    if (timed_level_is_won(current_world, current_level)) {
        DRAW_TEXT(time_result_repeat_top_text, 160, 72, 0, 4);
        DRAW_TEXT(time_result_repeat_middle_text, 160, 122, 2, 0);
        DRAW_TEXT(time_result_text, 160, 162, 0, 5);
    } else {
        DRAW_TEXT(time_result_first_text, 160, 82, 0, 6);
        if (screen_frame_count == LIFE_FRAME) {
            for (i = 0; i < LIVES_SHOWN; i++) {
                time_result_sparkles[i] = sparkle_allocate();
                time_result_sparkles[i]->screen_x = i * 32 + 80;
                time_result_sparkles[i]->screen_y = 62;
                time_result_sparkles[i]->flags |= OBJ_ACTIVE;
                time_result_statues[i] = level_find_idle_type(TYPE_LIFE_STATUE_SHOWN);
                time_result_statues[i]->flags |= OBJ_ACTIVE;
                time_result_statues[i]->screen_x = time_result_sparkles[i]->screen_x;
                time_result_statues[i]->screen_y = time_result_sparkles[i]->screen_y;
                object_animate(time_result_sparkles[i]);
                object_animate(time_result_statues[i]);
                player_add_life();
            }
        }
        if (screen_frame_count > LIFE_FRAME) {
            for (i = 0; i < LIVES_SHOWN; i++) {
                object_animate(time_result_sparkles[i]);
                object_animate(time_result_statues[i]);
                object_remove_at_anim_end(time_result_sparkles[i]);
                if (time_result_statues[i]->flags & OBJ_ACTIVE)
                    object_draw(time_result_statues[i]);
                if (time_result_sparkles[i]->flags & OBJ_ACTIVE)
                    object_draw(time_result_sparkles[i]);
            }
        }
    }
    done = 0;
    if (screen_frame_count == LEAVE_FRAME)
        UNDECLARED(fade_out_begin)();
    if (screen_frame_count > LEAVE_FRAME && fade_frames_left == 0) {
        level_choose_next(&player);
        done = 1;
    }
    /* Sprites are transparent over background page 0 of Picture City. Turn that off now that the screen is black.
       map_place is the world here. */
    if (screen_frame_count == BLACK_FRAME && map_place == WORLD_PICTURE_CITY
        && level_background_pages[map_place][requested_level - 1] == 0)
        vdp2_set_color_calc_ratio(LAYER_SPRITES, UNMIXED);
    if (fade_frames_left)
        UNDECLARED(fade_update)();
    screen_frame_count++;
    return done;
}
