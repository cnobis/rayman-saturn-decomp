/* The update of a platform leaves in own_40 the vertical distance from the player's feet to the part he can stand on.
   It is negative if he is slightly beside that part and OUT_OF_REACH if he is farther off. player.link is the platform
   he is on. */
#include "common.h"
#include "arithmetic.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"
#include "progress.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

/* current is the platform he stands on, which he keeps if no other one takes him, or -1 in the air. *falling is set to
   0 when one takes him. */
void player_find_platform(u8 *falling, s16 current) {
    Object *o;
    s16 i;
    s16 x, y, w, h;
    s16 min_reach;
    s16 reach;

    if (player_abilities[1] & IS_SMALL)
        min_reach = 8;
    else
        min_reach = 4;
    player.link = -1;
    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count; i++, o = &level_objects.list[active_ids[i]]) {
        if (!(o->flags2 & OBJ2_CARRIES))
            continue;
        if (o->id == current)
            continue;
        /* The reach is how far the two approach each other in this frame plus 2 pixels. */
        if (type_flags[o->type].fine_speed_y)
            reach = speed_to_frame_pixels(o->speed_y);
        else
            reach = o->speed_y;
        reach += o->own_38 - player.speed_y;
        reach = ABS(reach) + 2;
        if (reach < min_reach)
            reach = min_reach;
        if (o->type == TYPE_BREAKING_BOULDER || o->type == TYPE_PENCIL_UP_LEADER || o->type == TYPE_PENCIL_DOWN_WAVE)
            reach += 8;
        if (ABS(o->own_40) >= reach)
            continue;
        if (tile_flags[(u8)object_find_block_above(&player, 2)].is_block)
            continue;

        player.link = active_ids[i];
        /* The frame count is made even here, except in a timed level, where it is the clock. */
        if (level_time_left == NO_TIME_LIMIT && (level_frame_count & 1))
            level_frame_count++;
        player.own_3C = -1;
        on_firm_ground = 1;

        if (player.state == PLAYER_IN_AIR) {
            switch (o->type) {
            case TYPE_MONK_WITH_DRUMS:
                object_play_sound(SOUND_DRUM_1, o->id);
                break;
            case TYPE_LIFT:
                if (current_world != WORLD_DREAM_FOREST && current_world != WORLD_PICTURE_CITY)
                    object_play_sound(SOUND_LANDING_BY_WORLD, -1);
                else
                    object_play_sound(SOUND_LANDING, -1);
                break;
            case TYPE_PLATFORM:
            case TYPE_THIN_PLATFORM:
                if (current_world != WORLD_PICTURE_CITY && current_world != WORLD_CAVES)
                    object_play_sound(SOUND_LANDING_BY_WORLD, -1);
                else
                    object_play_sound(SOUND_LANDING, -1);
                break;
            case TYPE_SCRIPTED_CLOUD:
            case TYPE_CRUMBLING_CLOUD:
            case TYPE_SPRINGY_CLOUD:
            case TYPE_BLINKING_CLOUD:
            case TYPE_SCRIPTED_CLOUD_THIN:
                if (current_world != WORLD_PICTURE_CITY)
                    object_play_sound(SOUND_LANDING_BY_WORLD, -1);
                else
                    object_play_sound(SOUND_LANDING, -1);
                break;
            case TYPE_SPRING_STUMP:
                object_play_sound(SOUND_SPRING_STUMP, -1);
                break;
            case TYPE_SPRING_PEN:
                object_play_sound(SOUND_SPRING_PEN, -1);
                break;
            case TYPE_MONK:
            case TYPE_MARACA:
            case TYPE_DRUM_WITH_EYE:
            case TYPE_DRUM:
            case TYPE_MONK_WITH_SIX_BALLS:
            case TYPE_PENCIL_DOWN_LEADER:
            case TYPE_PENCIL_DOWN_WAVE:
                break;
            default:
                object_play_sound(SOUND_LANDING, -1);
                break;
            }
        }

        switch (o->type) {
        case TYPE_CYMBALS:
            o->own_3E = 0;
            break;
        case TYPE_PLUM:
        case TYPE_PLUM_FLOATING:
        case TYPE_PLUM_HANGING:
            if (o->state == 0 && o->step == 13)
                object_set_state_and_step(o, 0, 15);
            break;
        case TYPE_OPENING_PLATFORM:
            if (o->step == 3)
                script_go_to_label(o, 0, 1);
            break;
        case TYPE_MARACA:
            if (o->step == 4) {
                if (o->hit_points == 0)
                    object_set_step(o, 5);
                else
                    maraca_drop_handle(o);
            }
            break;
        case TYPE_DRUM_WITH_EYE:
            o->own_69 = 16;
            if (o->state == 0 && o->step == 7) {
                object_set_state_and_step(o, 2, 0);
                object_play_sound(SOUND_DRUM_1, o->id);
            } else if (o->state == 0 && o->step == 9) {
                object_set_state_and_step(o, 2, 2);
                object_play_sound(SOUND_DRUM_3, o->id);
            }
            break;
        case TYPE_DRUM:
            o->own_69 = 16;
            object_set_state_and_step(o, 2, 1);
            object_play_sound(SOUND_DRUM_2, o->id);
            break;
        case TYPE_CYMBAL_LEADER:
            if (o->state == 0 && o->step == 13)
                cymbal_pair_start(o);
            break;
        case TYPE_WHEEL_OF_FOUR:
            if (o->state == 0 && o->step == 10)
                script_go_to_label(o, 1, 1);
            break;
        case TYPE_WHEEL_OF_FOUR_CLOSE:
            if (o->state == 0 && o->step == 13)
                script_go_to_label(o, 1, 1);
            break;
        case TYPE_WHEEL_OF_THREE:
            if (o->state == 0 && o->step == 15)
                script_go_to_label(o, 1, 1);
            break;
        case TYPE_STONE_SLAB:
            if (o->state == 0 && o->step == 0)
                script_go_to_label(o, 0, 1);
            break;
        case TYPE_SCRIPTED_CLOUD_THIN:
            if (o->state != 0 || o->step != 10)
                script_go_to_label(o, 0, 1);
            break;
        case TYPE_PLATFORM:
        case TYPE_THIN_PLATFORM:
            script_go_to_label(o, 0, 1);
            break;
        case TYPE_SAUCER:
            if (progress_flags[1] & JOE_PLUG_IN)
                saucer_set_off(o);
            break;
        case TYPE_RIDDEN_PAN:
            /* The pan stops being a platform and stays under his feet from now on. The fist is the only ability he
               keeps. Assigning the two bytes directly compiles differently. */
            if (o->state != 0 || o->step != 1) {
                object_set_state_and_step(o, 0, 1);
                o->flags2 &= ~OBJ2_CARRIES;
                player_rides_pan = 1;
                player.link = -1;
                player.speed_x = 1;
                player_abilities_back_up();
                {
                    u8 *abilities = player_abilities;
                    s32 value;

                    value = CAN_THROW_FIST;
                    *abilities++ = value;
                    value = 0;
                    *abilities = value;
                }
            }
            break;
        case TYPE_RED_FLOWER:
            if (o->state == 0 && o->step == 2)
                object_set_step(o, 9);
            break;
        case TYPE_SPRINGY_CLOUD:
        case TYPE_SPRINGY_PLATFORM:
            /* gives way by the speed of the landing */
            o->link = MAX(player.speed_y, 2);
            break;
        }

        if (player.state == PLAYER_IN_AIR) {
            if (ABS(player.speed_x) >= signed_shift_right(player.states[PLAYER_WALKING][WALK_RUN].speed_right, 4)
                && (player_abilities[1] & CAN_RUN)) {
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_RUN);
            } else {
                object_set_state(&player, PLAYER_STANDING);
                object_set_step(&player, STAND_LAND);
                if (player.own_3E > 200)
                    player_show_hard_landing();
            }
        }
        /* the distance to the top of the part, which he covers with his own movement */
        object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
        player.speed_y = o->own_5E[0] + y - player.offset_y - player.y;
        *falling = 0;
        player.own_3E = -1;
        air_move_timer = -1;
        break;
    }
    if (current != -1 && player.link == -1)
        player.link = current;
    else if (player.link != -1)
        level_objects.list[player.link].own_40 = 0;
}
