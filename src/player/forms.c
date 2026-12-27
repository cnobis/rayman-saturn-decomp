/* The small player is a complete second Object. player always holds the form in use and player_other_form the other
   one. A change copies position, step and timers over, so the new form continues where the old one was.

   The small insect and Mr Dark's fire line toggle the size until the next toggle. The small form from a drumstick hit
   wears off, and he loses most abilities until then. */
#include "common.h"
#include "camera.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "sound.h"
#include "sounds.h"

extern u8 player_override_saved; /* while suspended */

/* Mr Dark's spell that swaps left and right on the pad. Two lights follow the player as long as it lasts. */
void player_toggle_followers(void) {
    if (!(player_abilities[1] & SIDES_SWAPPED)) {
        player_abilities[1] = (player_abilities[1] & ~SIDES_SWAPPED) | SIDES_SWAPPED_BEGIN;
        if (player_follower_first) {
            player_follower_first->flags |= OBJ_ALIVE;
            player_follower_first->flags |= OBJ_ACTIVE;
            player_follower_first->layer = 3;
        }
        if (player_follower_second) {
            player_follower_second->flags |= OBJ_ALIVE;
            player_follower_second->flags |= OBJ_ACTIVE;
            player_follower_second->layer = 1;
        }
    } else {
        player_abilities[1] &= ~SIDES_SWAPPED;
        if (player_follower_first) {
            player_follower_first->flags &= ~OBJ_ALIVE;
            player_follower_first->flags &= ~OBJ_ACTIVE;
            player_follower_first->layer = 3;
        }
        if (player_follower_second) {
            player_follower_second->flags &= ~OBJ_ALIVE;
            player_follower_second->flags &= ~OBJ_ACTIVE;
            player_follower_second->layer = 3;
        }
    }
}

void player_toggle_small_form(void) {
    ABILITIES->is_small = !ABILITIES->is_small;
    if (ABILITIES->is_small) {
        player_other_form = player;
        player = level_objects.list[small_form_object_id];
        player.anims = player_other_form.anims;
        object_play_sound(SOUND_PLAYER_SHRINKS, -1);
    } else {
        player_form_scratch = player_other_form;
        player_other_form = player;
        player = player_form_scratch;
        object_play_sound(SOUND_PLAYER_GROWS, -1);
    }
    /* player_other_form is now the form that was in use so far. */
    player.type = TYPE_PLAYER;
    player.screen_x = player_other_form.screen_x;
    player.screen_y = player_other_form.screen_y;
    player.speed_x = player_other_form.speed_x;
    player.speed_y = player_other_form.speed_y;
    player.x = player_other_form.x;
    player.y = player_other_form.y;
    player.offset_x = player_other_form.offset_x;
    player.offset_y = player_other_form.offset_y;
    player.own_5E[0] = player_other_form.own_5E[0];
    player.anim = player_other_form.anim;
    player.frame = player_other_form.frame;
    player.flags = (player_other_form.flags & OBJ_FLIP) | (player.flags & ~OBJ_FLIP);
    player.own_3C = player_other_form.own_3C;
    player.state = player_other_form.state;
    player.step = player_other_form.step;
    player.link = player_other_form.link;
    player.own_3E = player_other_form.own_3E;
    player.flags |= OBJ_ACTIVE | OBJ_ALIVE;
    player.timer = player_other_form.timer;
    player.own_69 = player_other_form.own_69;
    player.own_6B = player_other_form.own_6B;
    player.hit_points = player_other_form.hit_points;
    player.start_hit_points = player_other_form.start_hit_points;
    player.hit_test = player_other_form.hit_test;
    if (tile_flags[(u8)object_find_block_above(&player, 2)].is_block)
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE);
}

/* Ignored while he is small for another reason. */
void player_toggle_drumstick_form(void) {
    if (ABILITIES->is_small != ABILITIES->is_changed_by_drumstick)
        return;
    ABILITIES->is_changed_by_drumstick ^= 1;
    ABILITIES->is_small = ABILITIES->is_changed_by_drumstick;
    if (ABILITIES->is_changed_by_drumstick) {
        player_other_form = player;
        player = level_objects.list[small_form_object_id];
        player.anims = player_other_form.anims;
        player.unk_08 = player_other_form.unk_08;
        player.sprites = player_other_form.sprites;
        player_abilities_back_up();
        ABILITIES->can_hang = 0;
        ABILITIES->bit3 = 0;
        ABILITIES->bit2 = 0;
        ABILITIES->can_swing = 0;
        ABILITIES->can_run = 0;
        ABILITIES->forced_walk = 0;
        ABILITIES->sides_swapped = 0;
        ABILITIES->can_helicopter = 0;
        ABILITIES->can_super_helicopter = 0;
        ABILITIES->is_changed_by_drumstick = 1;
        ABILITIES->is_small = ABILITIES->is_changed_by_drumstick;
    } else {
        player_form_scratch = player_other_form;
        player_other_form = player;
        player = player_form_scratch;
        player_abilities_restore();
        ABILITIES->is_changed_by_drumstick = 0;
        ABILITIES->is_small = ABILITIES->is_changed_by_drumstick;
    }
    player.type = TYPE_PLAYER;
    player.screen_x = player_other_form.screen_x;
    player.screen_y = player_other_form.screen_y;
    player.speed_x = player_other_form.speed_x;
    player.speed_y = player_other_form.speed_y;
    player.x = player_other_form.x;
    player.y = player_other_form.y;
    player.offset_x = player_other_form.offset_x;
    player.offset_y = player_other_form.offset_y;
    player.own_5E[0] = player_other_form.own_5E[0];
    player.anim = player_other_form.anim;
    player.frame = player_other_form.frame;
    player.flags = (player_other_form.flags & OBJ_FLIP) | (player.flags & ~OBJ_FLIP);
    player.own_3C = player_other_form.own_3C;
    player.state = player_other_form.state;
    player.step = player_other_form.step;
    player.link = player_other_form.link;
    player.own_3E = player_other_form.own_3E;
    player.flags |= OBJ_ACTIVE | OBJ_ALIVE;
    player.timer = player_other_form.timer;
    player.own_69 = player_other_form.own_69;
    player.own_6B = player_other_form.own_6B;
    player.hit_points = player_other_form.hit_points;
    player.start_hit_points = player_other_form.start_hit_points;
    player.hit_test = player_other_form.hit_test;
    if (tile_flags[(u8)object_find_block_above(&player, 2)].is_block)
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_LIE);
}

/* 2 plays the player's last move in a level with the camera standing still. 3 freezes everything. */
void player_run_override(void) {
    if (player_override != 3) {
        if (player_override == 2) {
            frame_dividers_advance();
            player_end_level_move();
            scroll_dx = 0;
            scroll_dy = 0;
            object_animate(&player);
        } else
            seal_run_while_held();
    }
}

/* Never called. */
void player_toggle_suspend(void) {
    if (player_override != 3) {
        player_override_saved = player_override;
        player_override = 3;
    } else
        player_override = player_override_saved;
}
