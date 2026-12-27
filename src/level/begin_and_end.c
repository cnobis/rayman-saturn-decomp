/* level_entered_anew is 0 only on the way back from a side level. The player, the camera and the objects then return to
   where they were. A death stays inside the level: level_reset runs again, and the checkpoint is restored on top of
   it. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "friends.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "mr_skops.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "slave_cpu.h"
#include "text.h"
#include "world_map.h"

/* never read */
extern u8 D_060A9F26;
extern u8 D_060A6DA7;

/* new_level is 0 after a death. */
void level_reset(u8 new_level) {
    s32 count;

    UNDECLARED(slave_clear_particles)();
    UNDECLARED(slave_prepare_dots)();
    hit_point_bar_on = 0;
    text_screen_requested = 0;
    screen_frame_count = 0;
    on_map_screen = 0;
    mr_skops_spark_frames_left = 0;
    mr_skops_is_ready = 0;
    mr_skops_last_action_step = 0;
    floor_rise_type = 0;
    joe_triggered = ((ByteBits *)&progress_flags[1])->bit5; /* JOE_PLUG_IN */
    floor_rise_steps = 0;
    /* The arena of Mr Skops uses only the upper 32 rows. Both limits are overwritten further down. */
    if (current_world == WORLD_CAVES && current_level == 10) {
        level_map.h = 32;
        arena_y_max = 312;
        camera_y_max = 312;
    }
    level_frame_count = 0;
    level_time_left = NO_TIME_LIMIT;
    frame_dividers_clear();
    player.id = -1;
    active_ids[0] = (active_count = 0) - 1; /* empty list */

    camera_x = 0;
    camera_y = 0;
    camera_y_max = level_map.h * 16 - SCREEN_HEIGHT;
    camera_x_max = (level_map.w << 4) - (SCREEN_WIDTH + 1);
    if (camera_x_max < 0)
        camera_x_max = 0;
    if (camera_y_max < 0)
        camera_y_max = 0;
    camera_follow_speed_x = camera_follow_speed_y = scroll_dx = scroll_dy = 0;
    arena_x_min = 0;
    arena_x_max = camera_x_max;
    arena_y_min = 0;
    arena_y_max = camera_y_max;

    air_frames = 0;
    player_life_lost = 0;
    play_frame_count = 0;
    player_fine_speed_x = 0;
    push_x = 0;
    wanted_push_x = 0;
    camera_shake_step = 0;
    walker_burst_requested = 0;
    air_move_timer = -1;
    level_ending = 0;
    boss_defeated = 0;
    trail_scene_text_shown = 0;
    if (game_over == 0)
        death_countdown = DEATH_COUNTDOWN_IDLE;

    player_init_level(new_level);
    if (level_has_time_limit == 0 && level_entered_anew != 0 && checkpoint_record.is_set != 0) {
        /* Tings survive a death. */
        count = player_counters.ting_count;
        checkpoint_restore(&checkpoint_record);
        player_counters.ting_count = count;
    }
    if (level_entered_anew == 0) {
        /* Back from a side level */
        player.flags |= OBJ_ACTIVE | OBJ_ALIVE;
        player.x = return_player_x;
        player.y = return_player_y;
        camera_x = return_camera_x;
        camera_y = return_camera_y;
    } else {
        pending_ting_count = 0;
    }
    level_set_up_objects(new_level);
    groups_check_types();
    pirate_ship_remove_group();
    level_init_type_tables();
    /* Joe's light lasts for one dark level. map_place is the world here. */
    if (player_abilities[1] & HAS_FIREFLY && map_place == WORLD_CAVES && requested_level == 4)
        UNDECLARED(firefly_init)();
    if (player_abilities[1] & HAS_FIREFLY && map_place == WORLD_CAVES && requested_level == 5)
        UNDECLARED(vdp2_nbg3_picture_remove)();
    objects_update();
    checkpoint_update_objects();
}

/* Runs before every visit to the title. What a new game resets is in game_reset_progress. */
void game_init_new(void) {
    type_routines_init();
    level_fill_time_limits();
    timed_levels_clear_won();
    button_config_set_defaults();
    progress_flags_clear();
    level_change_requested = 1;
    world_exit_requested = 1;
    player_counters.lives = 3;
    player.hit_points = 2;
    player_fist.power = 1;
    level_entered_anew = 1;
    continues_left = 5;
    player_override = 0;
    last_place_finished = 0;
    random_sum = 17171;
    random_count = 0;
    scale_set_origin(160, 170);
    player_clear_abilities();
    forced_scroll_x = -1;
    forced_scroll_y = -1;
    camera_rest_shift_right = 0;
    camera_rest_shift_left = 0;
    title_loop_exit = 0;
    D_060A9F26 = 1;
    D_060A6DA7 = 1;
    level_time_left = 0;
    life_from_hundred_given = 0;
    D_060AB638 = 1800;
}

void level_request_start(void) {
    world_exit_requested = 0;
    level_change_requested = 1;
}

void level_begin(u8 new_level) {
    if (game_over) {
        return;
    }
    level_has_time_limit = level_get_time_limit() != NO_TIME_LIMIT;
    if (level_has_time_limit == 0 && level_entered_anew != 0) {
        checkpoint_clear();
    }
    level_reset(new_level);
    if (level_has_time_limit == 0 && level_entered_anew != 0) {
        checkpoint_save(0, &checkpoint_record);
        checkpoint_save(0, &level_start_record);
        life_from_hundred_given = 0;
    }
    if (level_entered_anew == 0) {
        level_entered_anew = 1;
        objects_restore_alive_flags();
    } else {
        pending_ting_count = 0;
    }
    groups_release_triggers();
    level_change_requested = 0;
    player_mode = MODE_NORMAL;
    free_move_speed = 16;
}

/* Undoes groups_release_triggers. While the level runs, a TYPE_GROUP_TRIGGER is out of its group and has the id
   of a former neighbor in own_3E. A live trigger is linked in again in front of that neighbor. For a dead one the whole
   group is relinked from the checkpoint. */
void groups_restore_triggers(void) {
    Object *o;
    s16 count;
    s16 i;
    s16 next;
    s16 id;
    s16 kept;
    s32 member;

    i = 0;
    o = level_objects.list;
    count = level_objects.count;
    while (i < count) {
        if (o->type == TYPE_GROUP_TRIGGER) {
            if (o->flags & OBJ_ALIVE) {
                /* Find the member in front of kept and insert o between them. */
                kept = o->own_3E;
                next = kept;
                do {
                    id = next;
                    next = group_next[id];
                } while (next != kept);
                group_next[o->id] = next;
                group_next[id] = o->id;
                o->flags |= OBJ_LINKED;
                level_objects.list[id].flags |= OBJ_LINKED;
            } else {
                id = o->id;
                member = id;
                next = checkpoint_record.group_links[member];
                if (member != next) {
                    do {
                        next = checkpoint_record.group_links[member];
                        group_next[member] = next;
                        if (member != next)
                            level_objects.list[member].flags |= OBJ_LINKED;
                        else
                            level_objects.list[member].flags &= ~OBJ_LINKED;
                        member = next;
                    } while (o->id != member);
                }
            }
        }
        o++;
        i++;
    }
}

/* The Moskito turns back into the player, who keeps its hit points. */
void level_loop_end(void) {
    s16 saved_camera_x;
    s16 saved_camera_y;

    groups_restore_triggers();
    /* A level with a side level keeps its checkpoint. side_level_of returns 0 for the Blue Mountains, although they
       have two. */
    if (level_has_time_limit == 0 && level_entered_anew != 0 && side_level_of(current_level) == 0)
        checkpoint_clear_at_level_end();
    if (vehicle_object_id != -1 && (level_change_requested != 0 || world_exit_requested != 0)) {
        player_form_scratch = player;
        player = player_other_form;
        saved_camera_x = camera_x;
        saved_camera_y = camera_y;
        player_init_level(1);
        camera_x = saved_camera_x;
        camera_y = saved_camera_y;
        player.hit_points = player_form_scratch.hit_points;
        player.start_hit_points = player_form_scratch.start_hit_points;
        player.hit_test = player_form_scratch.hit_test;
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
        player_mode = MODE_FREE;
    }
    if (standing_anim_swapped)
        player_swap_standing_anim();
    /* A demo ends with a level that has a fairy. */
    if (fairy_id != -1)
        demo_state.playing = 0;
}

void level_restart_after_death(void) {
    if (death_countdown == 0) {
        groups_restore_triggers();
        level_reset(0);
        groups_release_triggers();
    }
}

/* The player becomes a copy of the level's Moskito. His own object waits in player_other_form until level_loop_end. */
void player_mount_moskito(u8 *flag) {
    if (*flag && vehicle_object_id != -1) {
        player_other_form = player;
        player = level_objects.list[vehicle_object_id];
        player_init_level(1);
        player.hit_points = player_other_form.hit_points;
        player.start_hit_points = player_other_form.start_hit_points;
        player.hit_test = player_other_form.hit_test;
        object_set_state_and_step(&player, PLAYER_FLYING, FLY_SLOW);
        player_mode = MODE_FLYING;
        *flag = 0;
    }
}
