#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "player.h"
#include "progress.h"

void frame_dividers_clear(void) {
    u8 i;

    for (i = 0; i < 25; i++)
        frame_divider[i] = 0;
}

void frame_dividers_advance(void) {
    u8 i;

    for (i = 0; i < 25; i++) {
        if (++frame_divider[i] >= i)
            frame_divider[i] = 0;
    }
    level_frame_count++;
}

/* These fill the next entries of level_time_limits. */
#define SECONDS(N) *limit++ = (N);
#define NONE_1 *limit++ = NO_TIME_LIMIT;
#define NONE_2 NONE_1 NONE_1
#define NONE_4 NONE_2 NONE_2
#define NONE_8 NONE_4 NONE_4
#define NONE_16 NONE_8 NONE_8

/* In seconds. Only the side levels have a limit. */
void level_fill_time_limits(void) {
    s16 world;
    s16 *limit;
    s16 row;

    for (world = WORLD_DREAM_FOREST; world <= WORLD_CANDY_CHATEAU; world++) {
        row = (world - 1) << 5;
        limit = level_time_limits + row;
        switch (world) {
        case WORLD_DREAM_FOREST:
            NONE_16 NONE_1
            SECONDS(30) SECONDS(45) SECONDS(35) SECONDS(25) /* levels 18 to 21 */
            NONE_8 NONE_2 NONE_1
            break;
        case WORLD_BAND_LAND:
            NONE_16
            SECONDS(40) SECONDS(25) /* 17 and 18 */
            NONE_8 NONE_4 NONE_2
            break;
        case WORLD_BLUE_MOUNTAINS:
            NONE_8 NONE_2 NONE_1
            SECONDS(45) SECONDS(20) /* 12 and 13 */
            NONE_16 NONE_2 NONE_1
            break;
        case WORLD_PICTURE_CITY:
            NONE_8 NONE_2 NONE_1
            SECONDS(35) SECONDS(50) /* 12 and 13 */
            NONE_16 NONE_2 NONE_1
            break;
        case WORLD_CAVES:
            NONE_8 NONE_2 NONE_1
            SECONDS(35) /* 12 */
            NONE_16 NONE_4
            break;
        case WORLD_CANDY_CHATEAU:
            NONE_16 NONE_16
            break;
        }
    }
}

s16 level_get_time_limit(void) {
    s16 row = ((current_world - 1) << 5) - 1;

    return level_time_limits[(s16)(current_level + row)];
}

/* Before the clock starts, time_limit_draw keeps the player inactive. When time runs out with Tings left, he goes
   back to the main level. Those he has are in pending_ting_count and still get added there. */
void level_run_time_limit(void) {
    s16 i = ((current_world - 1) << 5) - 1;
    s16 seconds;
    s32 end;

    i += current_level;
    if (level_frame_count == 1) {
        seconds = level_time_limits[i];
        level_time_left = seconds;
        if (seconds != NO_TIME_LIMIT)
            level_time_left *= 60;
    }
    if (level_time_limits[i] != NO_TIME_LIMIT && level_time_left && level_frame_count > FRAMES_BEFORE_CLOCK) {
        player.flags |= OBJ_ACTIVE;
        end = level_time_limits[i] * 60 + FRAMES_BEFORE_CLOCK;
        level_time_left = end - level_frame_count;
        if (level_time_left == 0 && timed_tings_left) {
            player_counters.ting_count = tings_before_timed_level;
            tings_before_timed_level = 0;
            level_entered_anew = 0;
            level_choose_next(&player);
        }
    }
}

/* The fade-out begins halfway through the death countdown. */
void level_run_fades(void) {
    if (level_frame_count == 0)
        UNDECLARED(fade_in_begin)();
    if (death_countdown == 32)
        UNDECLARED(fade_out_begin)();
    if (fade_frames_left != 0)
        UNDECLARED(fade_update)();
}
