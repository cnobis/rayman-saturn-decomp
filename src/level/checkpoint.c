/* checkpoint_record is where a death leads back to: the start of the level, or the last photographer who took the
   player's picture. level_start_record always holds the start. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "lib/libc.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "script.h"

/* Never called. */
s32 checkpoint_return_zero(void) {
    return 0;
}

void checkpoint_clear(void) {
    checkpoint_record.is_set = 0;
}

void checkpoint_clear_at_level_end(void) {
    checkpoint_record.is_set = 0;
}

/* toucher is the photographer, or 0 at the start of a level. */
void checkpoint_save(Object *toucher, Checkpoint *record) {
    u8 j;
    s16 i;
    s16 count;
    s16 word_index;
    Object *o;
    s32 bit;

    record->ting_count = player_counters.ting_count;
    record->camera_x = camera_x;
    record->camera_y = camera_y;
    record->play_frames = play_frame_count;
    record->player_x = player.x;
    record->player_y = player.y;
    record->screen_x = player.screen_x;
    record->screen_y = player.screen_y;
    record->flip = OBJECT_FLAGS(&player)->flip;
    record->swapped_sides = ABILITIES->sides_swapped;
    record->can_super_helicopter = ABILITIES->can_super_helicopter;
    record->can_attack = ABILITIES->can_throw_fist;
    if (toucher != 0) {
        record->toucher_id = toucher->id;
        record->toucher_x = toucher->x;
        record->toucher_y = toucher->y;
        record->toucher_noticed = toucher->noticed;
        record->toucher_marked = OBJECT_FLAGS(toucher)->marked;
    } else {
        record->toucher_id = -1;
    }
    memcpy(record->group_links, group_next, level_objects.count);
    for (j = 0; j <= 4; j++)
        record->tiles[j] = (&player.tile)[j];
    record->anim = player.anim;
    record->frame = player.frame;
    record->state = player.state;
    record->step = player.step;
    for (j = 0; j <= 7; j++)
        record->depth_counts[j] = dots_shown_counts[j];
    record->dots_speed_x = dots_speed_x;
    record->dots_speed_y = dots_speed_y;
    record->fist_power = player_fist.power;
    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_DOTS_TRIGGER || o->type == TYPE_GROUP_TRIGGER) {
            word_index = i >> 5;
            bit = 1 << (i & 31);
            if (OBJECT_FLAGS(o)->alive)
                record->alive_bits[word_index] |= bit;
            else
                record->alive_bits[word_index] &= ~bit;
        }
    }
    record->death_countdown = death_countdown;
    record->is_set = 1;
}

/* Used for a death with checkpoint_record, and by the sign that leaves the level with level_start_record, so that the
   player goes away with what he brought. In the second case world_exit_requested is set, and positions and groups are
   left alone. */
void checkpoint_restore(Checkpoint *record) {
    u8 j;
    s16 i;
    s16 count;
    s16 word_index;
    Object *o;
    s32 bit;

    if (record->is_set == 0)
        return;
    /* back to full size */
    if (player_abilities[1] & IS_SMALL) {
        player = player_other_form;
        player_abilities[1] &= ~IS_SMALL;
    }
    player_counters.ting_count = record->ting_count;
    if (world_exit_requested == 0) {
        camera_x = record->camera_x;
        camera_y = record->camera_y;
    }
    play_frame_count = record->play_frames;
    if (world_exit_requested == 0) {
        player.x = record->player_x;
        player.y = record->player_y;
        player.screen_x = record->screen_x;
        player.screen_y = record->screen_y;
        OBJECT_FLAGS(&player)->flip = record->flip;
    }
    ABILITIES->can_super_helicopter = record->can_super_helicopter;
    /* In this level fire swaps the directions of the pad and takes the fist away. */
    if (current_world == WORLD_CANDY_CHATEAU && current_level == 3) {
        ABILITIES->can_throw_fist = record->can_attack;
        ABILITIES->sides_swapped = record->swapped_sides;
    }
    if (record->toucher_id != -1) {
        o = &level_objects.list[record->toucher_id];
        o->x = record->toucher_x;
        o->y = record->toucher_y;
        o->noticed = record->toucher_noticed;
        OBJECT_FLAGS(o)->marked = record->toucher_marked;
    }
    if (record == &checkpoint_record) {
        for (j = 0; j < level_objects.count; j++) {
            if ((group_next[j] = record->group_links[j]) != j)
                level_objects.list[j].flags |= OBJ_LINKED;
            else
                level_objects.list[j].flags &= ~OBJ_LINKED;
        }
    }
    for (j = 0; j <= 4; j++)
        (&player.tile)[j] = record->tiles[j];
    if (world_exit_requested == 0) {
        player.anim = record->anim;
        player.frame = record->frame;
        player.state = record->state;
        player.step = record->step;
    }
    /* A death costs one level of fist power and the strong fist. The record itself is lowered, so the next death
       costs another level. */
    if (record == &checkpoint_record) {
        switch (record->fist_power) {
        case FIST_POWER_3:
        case FIST_STRONG_3:
            record->fist_power = FIST_POWER_2;
            break;
        case FIST_POWER_1:
        case FIST_POWER_2:
        case FIST_STRONG_1:
        case FIST_STRONG_2:
            record->fist_power = FIST_POWER_1;
            break;
        }
    }
    player_fist.power = record->fist_power;
    level_objects.list[fist_id].start_step = player_fist.power;
    death_countdown = record->death_countdown;
    player_fine_speed_x = 0;
    push_x = 0;
    for (j = 0; j <= 7; j++)
        dots_shown_counts[j] = record->depth_counts[j];
    dots_speed_x = record->dots_speed_x;
    dots_speed_y = record->dots_speed_y;
    player.speed_x = 0;
    player.speed_y = 0;
    player.timer = -1;
    player.flags |= OBJ_ACTIVE | OBJ_ALIVE;
    scroll_dx = 0;
    scroll_dy = 0;
    /* Remove what was spawned since, and reset the triggers. */
    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_WALKER || o->type == TYPE_BULLET || o->type == TYPE_BULLET_LOBBED
            || o->type == TYPE_CAGE_OPENED || o->type == TYPE_HOT_ROCK
            || o->type == TYPE_THROWN_SHOT || o->type == TYPE_WATER_BALL) {
            OBJECT_FLAGS(o)->alive = 0;
        } else if (o->type == TYPE_DOTS_TRIGGER || o->type == TYPE_GROUP_TRIGGER) {
            word_index = i >> 5;
            bit = 1 << (i & 31);
            if (record->alive_bits[word_index] & bit)
                OBJECT_FLAGS(o)->alive = 1;
            else
                OBJECT_FLAGS(o)->alive = 0;
        }
    }
    player_life_lost = 0;
}

/* The photographers. When the player stands still in front of one, its script starts and he is inactive while it is
   in step 1. own_6B counts those frames, and once the step is over a value other than 0 means that the picture was
   taken. OBJ_MARKED stops a second try. */
void checkpoint_update_objects(void) {
    s16 i;
    Object *o;
    s16 x;

    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count; o = &level_objects.list[active_ids[i]]) {
        if (o->type == TYPE_PHOTOGRAPHER) {
            if (o->step == 1) {
                /* 0 means that no picture was taken, so skip it on overflow. */
                if (++o->own_6B == 0)
                    o->own_6B++;
            } else if (o->own_6B != 0) {
                player.flags |= OBJ_ACTIVE;
                groups_restore_triggers();
                checkpoint_save(o, &checkpoint_record);
                groups_release_triggers();
                o->own_6B = 0;
            } else if (!(player_abilities[1] & IS_SMALL) && !(o->flags & OBJ_MARKED) && object_player_in_zone(o)
                       && player.link == -1 && player_fine_speed_x == 0 && player.state == PLAYER_STANDING
                       && player.step == STAND_REST
                       && (x = o->x + 42,
                           boxes_meet(x, o->y + 48, 5, 15, player_box_x, player_box_y, player_box_w, player_box_h))) {
                player.speed_x = 0;
                o->flags |= OBJ_MARKED;
                player.flags &= ~OBJ_ACTIVE;
                script_go_to_label(o, 0, 1);
            }
        }
        i++;
    }
}
