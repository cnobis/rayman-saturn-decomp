/* objects_build_active_list picks the objects that are in play and stores their ids in active_ids. All later passes of
   the frame go through that list. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "sound.h"

#define LIST_MARGIN 500

/* Runs after the camera has moved. Bringing an object into play brings in its whole group, so an object further down
   the list may already have been handled. OBJ_LISTED marks those. */
void objects_build_active_list(void) {
    Object *o;
    s16 *first;
    s16 *slot;
    Object *last;
    s32 left;
    s32 right;
    s32 top;
    /* Two separate variables compile differently. */
    s32 bottom_or_start;

    first = active_ids;
    active_count = 0;
    *first = -1;
    last = &level_objects.list[level_objects.count - 1];
    left = camera_x - LIST_MARGIN;
    right = camera_x + SCREEN_WIDTH + LIST_MARGIN;
    top = camera_y - LIST_MARGIN;
    bottom_or_start = camera_y + SCREEN_HEIGHT + LIST_MARGIN;
    for (o = level_objects.list; o <= last; o++)
        OBJECT_FLAGS(o)->listed = 0;
    for (o = level_objects.list; o <= last; o++) {
        if (!(o->flags & OBJ_LISTED)) {
            if (type_flags[o->type].has_own_range
                || (o->x > left && o->x < right && o->y > top && o->y < bottom_or_start))
                object_decide_in_play(o->x - camera_x, o->y - camera_y, o);
            else
                OBJECT_FLAGS(o)->active = 0;
        }
    }
    slot = &active_ids[active_count];
    bottom_or_start = (s32)slot;
    for (o = level_objects.list; o <= last; o++) {
        if (o->flags & OBJ_ACTIVE) {
            o->screen_x = o->x - camera_x;
            o->screen_y = o->y - camera_y;
            *slot++ = o->id;
        }
    }
    *slot = -1;
    active_count += slot - (s16 *)bottom_or_start;
}

void player_add_life(void) {
    if (++player_counters.lives > 99)
        player_counters.lives = 99;
    if (player_counters.max_hit_points == 4)
        player.hit_points = 4;
    else
        player.hit_points = 2;
}

/* The extra life and full health objects of the status display. own_6B delays the animation, and the player gets his
   gain when it ends, unless he is dying by then. */
void gain_objects_update(void) {
    Object *o;

    if (life_gain_object_id != -1) {
        o = &level_objects.list[life_gain_object_id];
        if (o->own_6B != 0) {
            o->own_6B--;
            o->frame = 0;
        }
        if (OBJECT_ANIM_ENDS(o)) {
            life_gain_object_id = -1;
            if (player_mode != MODE_DYING && player_mode != MODE_DYING_IN_FLIGHT)
                player_add_life();
            o->flags &= ~OBJ_ALIVE;
        }
    }
    if (full_health_object_id != -1) {
        o = &level_objects.list[full_health_object_id];
        if (o->own_6B != 0) {
            o->own_6B--;
            o->frame = 0;
        }
        if (OBJECT_ANIM_ENDS(o)) {
            full_health_object_id = -1;
            if (player_mode != MODE_DYING && player_mode != MODE_DYING_IN_FLIGHT) {
                player.hit_points = 4;
                player_counters.max_hit_points = 4;
            }
            o->flags &= ~OBJ_ALIVE;
        }
    }
}

/* The echoes are left out because their frames come from the recording of the player. */
void objects_animate(void) {
    s16 i;
    Object *o;

    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]]) {
        if (o->type != TYPE_PLAYER_ECHO && o->type != TYPE_FIST_ECHO)
            object_animate(o);
    }
}

/* An object other than a boss that is at 0 hit points gets one back as soon as it reaches a step that can be hit. */
void objects_update(void) {
    Object *o;
    s16 i;

    if (life_gain_object_id != -1 || full_health_object_id != -1)
        gain_objects_update();
    if (walker_burst_requested) {
        object_scatter_walkers(walker_burst_object, 7);
        walker_burst_requested = 0;
    }
    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]]) {
        current_type = o->type;
        CALLED_AS(void (*)(), object_update_sound)
            (active_ids[i], CALLED_AS(u8 (*)(), object_sound_unused_argument)(o));
        CALLED_AS(void (*)(), object_update_sound_pan)
            (active_ids[i], CALLED_AS(u8 (*)(), object_pan_unused_argument)(o));
    }
    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]]) {
        current_type = o->type;
        if (type_flags[current_type].leaves_at_anim_end || (current_type == TYPE_TING && o->step == 23)
            || (current_type == TYPE_BURST && o->step == 1) || (current_type == TYPE_TRAIL_PIECE && o->step != 35))
            object_remove_at_anim_end(o);
        if (current_type == TYPE_TING)
            continue;
        object_update(o);
        if (type_flags[current_type].is_boss)
            continue;
        if (o->hit_points == 0 && OBJECT_STEP(o).flags & STEP_VULNERABLE)
            o->hit_points++;
    }
}

void objects_move(void) {
    s16 i;
    Object *o;

    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]])
        object_move(o);
}

/* After everything has moved, the player's feet are put on his platform again: own_5E[0] pixels below the top of part
   own_5E[1]. */
void objects_update_screen_pos(void) {
    s16 i;
    Object *o;
    s16 x, y, w, h;

    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]])
        object_update_screen_pos(o);
    if (player.link != -1) {
        o = &level_objects.list[player.link];
        if (o->flags & OBJ_ACTIVE) {
            object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
            player.y = y + o->own_5E[0] - player.offset_y;
            object_update_screen_pos(&player);
        }
    }
}
