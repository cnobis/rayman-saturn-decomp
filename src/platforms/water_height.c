#include "common.h"
#include "level.h"
#include "platforms.h"

#define WAVE_FRAMES 14

extern s16 water_wave_phases[4];            /* first frame of the wave by animation */
extern s16 water_wave_heights[WAVE_FRAMES]; /* height at the middle of a piece by frame */

/* Only the piece nearest to x is used. The height of its wave counts fully in its middle and fades to nothing at its
   edges. */
s16 water_height_at(s16 x) {
    s16 nearest;
    s16 index;
    s16 weight;
    s16 phase;

    if (water_leader_id == -1)
        return 0;
    nearest = (x + 50) / WATER_PIECE_WIDTH;
    index = nearest % WATER_PIECES + water_leader_id;
    weight = 51 - ABS(x - nearest * WATER_PIECE_WIDTH);
    phase = (level_objects.list[index].frame + water_wave_phases[level_objects.list[index].anim]) % WAVE_FRAMES;
    return level_objects.list[index].y - water_wave_heights[phase] * weight / 50;
}
