#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"

/* The super helicopter, the seed and the small form are missing here because player_init_level resets them. */
void player_clear_abilities(void) {
    ABILITIES->can_throw_fist = 0;
    ABILITIES->can_hang = 0;
    ABILITIES->can_helicopter = 0;
    ABILITIES->can_run = 0;
    ABILITIES->bit3 = 0;
    ABILITIES->bit2 = 0;
    ABILITIES->has_firefly = 0;
    ABILITIES->forced_walk = 0;
    ABILITIES->sides_swapped = 0;
    ABILITIES->can_swing = 0;
    ABILITIES->is_changed_by_drumstick = 0;
    PLAYER_FLAGS->marked = 0;
    player_counters.max_hit_points = 2;
    player_counters.ting_count = 0;
}

/* For a new level, after a death, and when he mounts or leaves the Moskito. new_level 0 lets him keep the super
   helicopter. A swapped pad is only restored in Candy Chateau 3, if the checkpoint was set while it was swapped. */
void player_init_level(u8 new_level) {
    s16 n;
    s16 i;
    Object *start;

    player_override = 0;
    if (player.state == PLAYER_FLYING)
        player_mode = MODE_FLYING;
    else
        player_mode = MODE_NORMAL;
    idle_frames = 0;
    if (player_abilities[1] & IS_SMALL) {
        /* The hit points of the small form carry over. */
        player_other_form.hit_points = player.hit_points;
        player = player_other_form;
    }
    camera_x = 0;
    camera_y = 0;
    player.type = TYPE_PLAYER;
    player.screen_x = 0;
    player.screen_y = 0;
    player.speed_x = 0;
    player.speed_y = 0;
    player.x = 100;
    player.y = 10;
    player.offset_x = 80;
    player.offset_y = 78;
    player.own_5E[0] = 20;
    player.anim = 0;
    player.frame = 0;
    PLAYER_FLAGS->flip = 1;
    player.state = PLAYER_IN_AIR;
    player.step = AIR_FALL;
    player.link = -1;
    player.own_3E = -1;
    PLAYER_FLAGS->active = 1;
    PLAYER_FLAGS->alive = 1;
    player.timer = -1;
    player.own_69 = 0;
    player.own_6B = 0;
    player.flags2 &= ~OBJ2_SPLASHED;
    on_firm_ground = 1;
    player_target_x = NO_TARGET;
    player_record_full = 0;
    player_record_index = 0;
    died_in_water = 0;
    player_step_speed_off = 0;
    hard_landing_off = 0;
    player_fine_speed_x = 0;
    game_completed = 0;
    was_hit_in_air = 0;
    for (n = 0; n <= 9; n++)
        player_x_history[n] = player.x;
    player_fist.flying = 0;
    player_fist.charging = 0;
    if (new_level)
        player_abilities[0] &= ~CAN_SUPER_HELICOPTER;
    /* The seed is for Dream Forest 9 only. */
    if ((current_level != 9 || current_world != WORLD_DREAM_FOREST) && !demo_playing)
        player_abilities[0] &= ~CAN_PLANT_SEED;
    if (player_abilities[2] & IS_CHANGED_BY_DRUMSTICK) {
        /* player_toggle_drumstick_form does nothing unless both bits agree. */
        ABILITIES->is_small = ABILITIES->is_changed_by_drumstick;
        player_toggle_drumstick_form();
    }
    player_abilities[1] &= ~(FORCED_WALK | IS_SMALL);
    if (checkpoint_record.swapped_sides && checkpoint_record.toucher_id != -1) {
        player_abilities[1] &= ~(FORCED_WALK | SIDES_SWAPPED | IS_SMALL);
        if (current_world == WORLD_CANDY_CHATEAU && current_level == 3)
            player_toggle_followers();
    } else {
        /* Setting a bit first makes the toggle switch the spell and its lights off. */
        player_abilities[1] = (player_abilities[1] & ~SIDES_SWAPPED) | SIDES_SWAPPED_BEGIN;
        player_toggle_followers();
    }
    for (i = 0, start = level_objects.list, n = level_objects.count; i < n; start++, i++) {
        if (start->type == TYPE_START_POSITION) {
            camera_x = start->offset_x + start->x - 160;
            camera_y = start->y - 10;
            if (camera_x >= camera_x_max)
                camera_x = camera_x_max;
            if (camera_y >= camera_y_max)
                camera_y = camera_y_max;
            if (camera_x < 0)
                camera_x = 0;
            if (camera_y < 0)
                camera_y = 0;
            player.x = start->x;
            player.y = start->y;
            break;
        }
    }
    object_read_ground(&player);
}
