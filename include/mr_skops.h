/* Mr Skops, and the rising floor of level 10 of the Caves of Skops. */
#ifndef MR_SKOPS_H
#define MR_SKOPS_H

#include "object.h"
#include "types.h"

extern s16 mr_skops_is_ready;
extern s16 mr_skops_phase;            /* 0 to 3 in level 10, 4 in level 11 */
extern s16 mr_skops_last_action_step; /* he alternates between two attacks */

extern s16 mr_skops_spark_frames_left; /* 0 without a spark */
extern s8 floor_rise_type;             /* 1: 96 pixels. 2: 196 pixels, slower */
extern s32 floor_rise_steps;           /* pixels risen so far */

/* bosses/mr_skops.c */
s32 mr_skops_hit_direction(void);
void mr_skops_update(Object *o);
void mr_skops_notice_player(Object *o);
void mr_skops_take_hit(Object *o);

#endif
