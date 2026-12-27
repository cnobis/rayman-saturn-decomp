/* The levels of a world are numbered in order and those of one map place are consecutive, so the next level is normally
   current_level + 1. The last level of a place returns to the map and opens the places behind it. The highest numbers
   of a world are its side levels. The magician sends the player there, and each leads back to the level the magician is
   in. side_level_of in friends/magician.c repeats this table, but without the Blue Mountains. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

#define IS_OPEN(PLACE) (map_places[PLACE].flags & PLACE_OPEN)
#define OPEN_PLACE(PLACE) map_places[PLACE].flags |= PLACE_OPENING

#define BY_MAGICIAN (o->type == TYPE_MAGICIAN)
#define GO_TO_LEVEL(LEVEL) (requested_level = (LEVEL), level_is_chosen = 1)

void level_save_return_position(void) {
    return_player_x = player.x;
    return_player_y = player.y;
    return_camera_x = camera_x;
    return_camera_y = camera_y;
    level_entered_anew = 1; /* already 1 */
}

/* o is the magician if he sends the player to a side level, otherwise the player or whatever ended the level. */
void level_choose_next(Object *o) {
    s32 level_is_chosen;
    s32 save_place; /* the constant alone compiles differently */

    level_is_chosen = 0;
    if (level_entered_anew != 0) {
        level_save_return_position();
        /* Skip a level whose reward the player already has, and a boss he has already defeated. If nothing is left
           behind it, leave the world. */
        if (!BY_MAGICIAN) {
            switch (current_world) {
            case WORLD_DREAM_FOREST:
                if (current_level == 2 && (player_abilities[0] & CAN_THROW_FIST))
                    requested_level++;
                if (current_level == 5 && (progress_flags[0] & MOSKITO_DEFEATED))
                    requested_level++;
                if (current_level == 7 && (player_abilities[0] & CAN_HANG))
                    world_exit_requested = 1;
                if (current_level == 13 && (progress_flags[0] & RED_MOSKITO_DEFEATED))
                    requested_level++;
                if (current_level == 15 && (progress_flags[0] & RED_MOSKITO_DEFEATED))
                    world_exit_requested = 1;
                if (current_level == 16 && (player_abilities[0] & CAN_SWING))
                    world_exit_requested = 1;
                break;
            case WORLD_BAND_LAND:
                /* No code sets this bit. */
                if (current_level == 5 && (progress_flags[1] & 128))
                    world_exit_requested = 1;
                if (current_level == 9 && (progress_flags[0] & MR_SAX_DEFEATED))
                    world_exit_requested = 1;
                if (current_level == 10 && (player_abilities[0] & CAN_HELICOPTER))
                    world_exit_requested = 1;
                if (current_level == 14 && (progress_flags[0] & MR_SAX_DEFEATED))
                    world_exit_requested = 1;
                break;
            case WORLD_BLUE_MOUNTAINS:
                if (current_level == 1 && (progress_flags[0] & MR_STONE_DEFEATED))
                    world_exit_requested = 1;
                if (current_level == 9 && (progress_flags[0] & MR_STONE_DEFEATED))
                    world_exit_requested = 1;
                if (current_level == 10 && (player_abilities[1] & CAN_RUN))
                    world_exit_requested = 1;
                break;
            case WORLD_PICTURE_CITY:
                if (current_level == 3 && (progress_flags[0] & VIKING_DEFEATED))
                    world_exit_requested = 1;
                if (current_level == 10 && (progress_flags[0] & SPACE_MAMA_DEFEATED))
                    world_exit_requested = 1;
                break;
            case WORLD_CAVES:
                if (current_level == 9 && (progress_flags[0] & MR_SKOPS_DEFEATED))
                    world_exit_requested = 1;
                break;
            case WORLD_CANDY_CHATEAU:
                if (current_level == 1 && (progress_flags[0] & MR_DARK_DEFEATED))
                    world_exit_requested = 1;
                break;
            }
        }
    }
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        switch (current_level) {
        case 2:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(21);
            break;
        case 4:
            if (BY_MAGICIAN) {
                GO_TO_LEVEL(20);
            } else {
                world_exit_requested = 1;
                save_place = 18;
                if (!IS_OPEN(1)) {
                    OPEN_PLACE(1);
                    OPEN_PLACE(save_place);
                }
            }
            break;
        case 8:
            world_exit_requested = 1;
            if (!IS_OPEN(2))
                OPEN_PLACE(2);
            if (!IS_OPEN(4))
                OPEN_PLACE(4);
            break;
        case 11:
            if (BY_MAGICIAN) {
                GO_TO_LEVEL(18);
            } else {
                world_exit_requested = 1;
                if (!IS_OPEN(3))
                    OPEN_PLACE(3);
            }
            break;
        case 12:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(19);
            break;
        case 17:
            world_exit_requested = 1;
            break;
        case 18:
            GO_TO_LEVEL(11);
            break;
        case 19:
            GO_TO_LEVEL(12);
            break;
        case 20:
            GO_TO_LEVEL(4);
            break;
        case 21:
            GO_TO_LEVEL(2);
            break;
        }
        break;
    case WORLD_BAND_LAND:
        switch (current_level) {
        case 4:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(17);
            break;
        case 6:
            world_exit_requested = 1;
            save_place = 19;
            if (!IS_OPEN(5)) {
                OPEN_PLACE(5);
                OPEN_PLACE(save_place);
            }
            break;
        case 9:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(18);
            break;
        case 11:
            world_exit_requested = 1;
            if (!IS_OPEN(6))
                OPEN_PLACE(6);
            if (!IS_OPEN(8))
                OPEN_PLACE(8);
            break;
        case 13:
            world_exit_requested = 1;
            if (!IS_OPEN(7)) {
                OPEN_PLACE(7);
                OPEN_PLACE(20);
            }
            break;
        case 16:
            world_exit_requested = 1;
            break;
        case 17:
            GO_TO_LEVEL(4);
            break;
        case 18:
            GO_TO_LEVEL(9);
            break;
        }
        break;
    case WORLD_BLUE_MOUNTAINS:
        switch (current_level) {
        case 2:
            world_exit_requested = 1;
            if (!IS_OPEN(9))
                OPEN_PLACE(9);
            break;
        case 4:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(12);
            break;
        case 5:
            world_exit_requested = 1;
            if (!IS_OPEN(10)) {
                OPEN_PLACE(10);
                OPEN_PLACE(21);
            }
            break;
        case 9:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(13);
            break;
        case 11:
            world_exit_requested = 1;
            if (!IS_OPEN(11))
                OPEN_PLACE(11);
            break;
        case 12:
            GO_TO_LEVEL(4);
            break;
        case 13:
            GO_TO_LEVEL(9);
            break;
        }
        break;
    case WORLD_PICTURE_CITY:
        switch (current_level) {
        case 3:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(12);
            break;
        case 4:
            world_exit_requested = 1;
            if (!IS_OPEN(12))
                OPEN_PLACE(12);
            break;
        case 7:
            world_exit_requested = 1;
            if (!IS_OPEN(13))
                OPEN_PLACE(13);
            break;
        case 9:
            if (BY_MAGICIAN)
                GO_TO_LEVEL(13);
            break;
        case 11:
            world_exit_requested = 1;
            if (!IS_OPEN(14)) {
                text_screen_requested = 1;
                OPEN_PLACE(14);
                OPEN_PLACE(22);
            }
            break;
        case 12:
            GO_TO_LEVEL(3);
            break;
        case 13:
            GO_TO_LEVEL(9);
            break;
        }
        break;
    case WORLD_CAVES:
        switch (current_level) {
        case 2:
            if (BY_MAGICIAN) {
                GO_TO_LEVEL(12);
            } else {
                world_exit_requested = 1;
                if (!IS_OPEN(15)) {
                    OPEN_PLACE(15);
                    OPEN_PLACE(22);
                }
            }
            break;
        case 8:
            world_exit_requested = 1;
            if (!IS_OPEN(16)) {
                OPEN_PLACE(16);
                OPEN_PLACE(23);
            }
            break;
        case 11:
            world_exit_requested = 1;
            text_screen_requested = 1;
            break;
        case 12:
            GO_TO_LEVEL(2);
            break;
        }
        break;
    case WORLD_CANDY_CHATEAU:
        if (current_level == 4) {
            world_exit_requested = 1;
            last_place_finished = 1;
            game_over = 1;
            game_completed = 1;
        }
        break;
    }
    if (!IS_OPEN(PLACE_CANDY_CHATEAU) && cage_done_count >= CAGE_COUNT)
        OPEN_PLACE(PLACE_CANDY_CHATEAU);
    if (world_exit_requested == 0 && level_is_chosen == 0)
        requested_level++;
    level_change_requested = 1;
}

/* The player's celebration at the end of a level. It is called every frame until it is over. In the air he drops to the
   ground first. While player_override is 2 the calls come from player_run_override. */
void player_end_level_move(void) {
    if (player.state == PLAYER_IN_AIR && player.step != AIR_HIT) {
        if (player.speed_x != 0 && player_fine_speed_x == 0)
            player.x -= player.speed_x;
        hard_landing_off = 1;
        player.speed_x = 0;
        player_fine_speed_x = 0;
        if (player.speed_y < 0)
            player.speed_y = 0;
    } else if (player.state <= PLAYER_WALKING && player.timer == -1 && player_override == 0) {
        if (level_ending)
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_WORLD_DONE);
        else
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LEVEL_DONE);
        player.frame = 0;
        if (player_fist.flying) {
            player_fist.flying = 0;
            level_objects.list[fist_id].flags &= ~OBJ_ALIVE;
            sparkle_show_at_object(&level_objects.list[fist_id]);
            fist_drop_carried(&level_objects.list[fist_id], 0);
        }
        if (player_rides_pan == 1) {
            player_abilities_restore();
            player_fine_speed_x = 0;
            player_set_air_speeds(0);
            player_set_air_speeds(1);
            player_rides_pan = 0;
        }
        player_take_pending_gains();
        player_fine_speed_x = 0;
        player.speed_x = 0;
        if (level_ending == 0 && player_rides_pan == 0 && current_world != WORLD_CANDY_CHATEAU)
            player_override = 2;
        music_play_level_done();
    } else if (player.state == PLAYER_SPECIAL && (player.step == MOVE_LEVEL_DONE || player.step == MOVE_WORLD_DONE)) {
        if (OBJECT_ANIM_ENDS(&player)) {
            level_finish();
            player_override = 0;
        } else {
            /* Keep the player and the platform under him still. */
            player.speed_x = 0;
            player.speed_y = 0;
            player_fine_speed_x = 0;
            scroll_marker_count = 0;
            if (player.link != -1) {
                level_objects.list[player.link].speed_y = 0;
                level_objects.list[player.link].speed_x = 0;
                level_objects.list[player.link].counts[0] = 0;
                level_objects.list[player.link].counts[1] = 0;
            }
        }
    } else if (player.state == PLAYER_FLYING) {
        if (player.step != FLY_LEVEL_DONE) {
            music_play_level_done();
            object_set_step(&player, FLY_LEVEL_DONE);
            player.frame = 0;
        }
        player_override = 2;
        player_fine_speed_x = 0;
        player.speed_x = 0;
        player.speed_y = 0;
        if (player.step == FLY_LEVEL_DONE && OBJECT_ANIM_ENDS(&player)) {
            level_finish();
            player_override = 0;
        }
    }
}
