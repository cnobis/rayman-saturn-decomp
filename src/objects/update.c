/* One frame of an object. type_flags selects which of the shared parts run, and type_routines has the function for the
   type itself. */
#include "common.h"
#include "boss.h"
#include "effects.h"
#include "enemies.h"
#include "friends.h"
#include "graphics.h"
#include "last_fight.h"
#include "moskito.h"
#include "mr_sax.h"
#include "mr_skops.h"
#include "mr_stone.h"
#include "object.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"
#include "script.h"
#include "space_mama.h"
#include "viking.h"

typedef void ObjectRoutine(Object *o);

extern ObjectRoutine *type_routines[256];

/* The background waves from 50 lines above the lava down (background_scroll_bands). */
void lava_update(Object *o) {
    lava_screen_y = o->screen_y - 50;
}

void object_update(Object *o) {
    if (type_flags[current_type].is_bullet)
        bullet_set_step_speeds(o);
    if (type_flags[current_type].notices_player)
        object_notice_player(o);
    if (type_flags[current_type].reads_ground)
        object_read_ground(o);
    if (type_flags[current_type].has_script)
        script_update(o);
    else
        o->command = COMMAND_NONE;
    type_routines[current_type](o);
    if (o->state == STATE_IN_AIR)
        object_fall(o);
    if (o->flags2 & OBJ2_CARRIES)
        object_carry(o);
    else
        o->own_40 = OUT_OF_REACH;
    if (type_flags[current_type].is_platform)
        object_update_as_platform(o);
    if (type_flags[current_type].notices_player)
        object_react_to_player(o);
}

/* Called once by game_init_new. A type that is not listed follows its script and does nothing else. */
void type_routines_init(void) {
    u8 type;

    for (type = 0; type < TYPE_NONE; type++) {
        switch (type) {
        case TYPE_FIST:
            type_routines[type] = fist_update_flight;
            break;
        case TYPE_DARK_EYE:
            type_routines[type] = dark_eye_keep_speed;
            break;
        case TYPE_HIT_POINT_SIGN:
            type_routines[type] = hit_point_sign_update;
            break;
        case TYPE_STANDING_HAZARD:
            type_routines[type] = standing_hazard_update;
            break;
        case TYPE_MUSICIAN:
            type_routines[type] = musician_update;
            break;
        case TYPE_PLUM:
        case TYPE_PLUM_FLOATING:
        case TYPE_PLUM_HANGING:
            type_routines[type] = plum_update;
            break;
        case TYPE_WATER_BALL:
            type_routines[type] = water_ball_update;
            break;
        case TYPE_SPACE_POT:
            type_routines[type] = space_pot_count_down;
            break;
        case TYPE_SPACE_SHOT:
        case TYPE_SPACE_SHOT_2:
            type_routines[type] = space_shot_update;
            break;
        case TYPE_JOE:
            type_routines[type] = joe_update;
            break;
        case TYPE_JOE_BALL:
            type_routines[type] = joe_ball_update;
            break;
        case TYPE_PIRATE_SHIP:
            type_routines[type] = pirate_ship_release_group;
            break;
        case TYPE_MIXED_VIKING:
        case TYPE_MIXED_VIKING_2:
            type_routines[type] = mixed_viking_update;
            break;
        case TYPE_MIXED_VIKING_SHOT:
            type_routines[type] = mixed_viking_shot_update;
            break;
        case TYPE_ROPE_WEIGHT:
            type_routines[type] = rope_weight_take_hit;
            break;
        case TYPE_ROPE_HIT_MARK:
            type_routines[type] = rope_hit_mark_update;
            break;
        case TYPE_ROPED_SLAB:
            type_routines[type] = roped_slab_press_down;
            break;
        case TYPE_MIXED_STONE_BIRD:
            type_routines[type] = mixed_stone_bird_update;
            break;
        case TYPE_MIXED_BIRD:
            type_routines[type] = mixed_bird_update;
            break;
        case TYPE_PLAYER_ECHO:
            type_routines[type] = player_echo_repeat;
            break;
        case TYPE_PENCIL_DOWN_LEADER:
        case TYPE_PENCIL_DOWN_WAVE:
        case TYPE_PENCIL_UP_LEADER:
        case TYPE_PENCIL_UP_WAVE:
            type_routines[type] = pencil_wave_update;
            break;
        case TYPE_STONE_GUARD_WALKING:
            type_routines[type] = stone_guard_walking_update;
            break;
        case TYPE_STONE_GUARD:
            type_routines[type] = stone_guard_update;
            break;
        case TYPE_MOSKITO:
        case TYPE_RED_MOSKITO:
            type_routines[type] = moskito_update;
            break;
        case TYPE_DARK_CREATURE:
            type_routines[type] = dark_creature_update;
            break;
        case TYPE_SCRIPTED_CLOUD:
        case TYPE_SPRING_FLOWER:
        case TYPE_SPIKED_STAR_SCRIPTED:
        case TYPE_STONE_SLAB:
        case TYPE_SCRIPTED_CLOUD_THIN:
        case TYPE_GIVING_WAY_PLATFORM:
        case TYPE_GIVING_WAY_PLATFORM_2:
        case TYPE_SCRIPTED_HAZARD:
        case TYPE_WHEEL_OF_FOUR:
        case TYPE_SWING_RING:
        case TYPE_WHEEL_OF_FOUR_CLOSE:
        case TYPE_WHEEL_OF_THREE:
        case TYPE_SCRIPTED_CRYSTAL:
            type_routines[type] = object_follow_script_speeds;
            break;
        case TYPE_SAUCER:
            type_routines[type] = saucer_update;
            break;
        case TYPE_MARACA:
            type_routines[type] = maraca_update;
            break;
        case TYPE_WALKER:
        case TYPE_WALKER_REMEMBERED:
            type_routines[type] = walker_update;
            break;
        case TYPE_MAGICIAN:
            type_routines[type] = magician_update;
            break;
        case TYPE_SPACE_MAMA_START:
        case TYPE_SPACE_MAMA:
            type_routines[type] = space_mama_update;
            break;
        case TYPE_STONE_MAN:
            type_routines[type] = stone_man_update;
            break;
        case TYPE_STONE_MAN_SPARKING:
            type_routines[type] = stone_man_sparking_update;
            break;
        case TYPE_STONE_CAP:
        case TYPE_STONE_CAP_SENT:
            type_routines[type] = stone_cap_update;
            break;
        case TYPE_HOT_ROCK:
        case TYPE_HOT_ROCK_FLYING:
        case TYPE_HOT_ROCK_FALLING:
            type_routines[type] = hot_rock_update;
            break;
        case TYPE_SMALL_FORM_INSECT:
            type_routines[type] = small_form_insect_heal;
            break;
        case TYPE_WATER:
            type_routines[type] = water_update;
            break;
        case TYPE_WALKING_THROWER:
            type_routines[type] = walking_thrower_update;
            break;
        case TYPE_LIGHTNING:
            type_routines[type] = lightning_update;
            break;
        case TYPE_STONE_PENDULUM:
            type_routines[type] = stone_pendulum_update;
            break;
        case TYPE_MR_STONE:
            type_routines[type] = mr_stone_update;
            break;
        case TYPE_MR_STONE_WALKING:
            type_routines[type] = mr_stone_walking_update;
            break;
        case TYPE_MR_STONE_JUMPING:
            type_routines[type] = mr_stone_jumping_update;
            break;
        case TYPE_MR_STONE_SHOOTING:
            type_routines[type] = mr_stone_shooting_update;
            break;
        case TYPE_MR_SAX:
            type_routines[type] = mr_sax_update;
            break;
        case TYPE_MR_SAX_CHASING:
            type_routines[type] = mr_sax_chasing_update;
            break;
        case TYPE_MR_SAX_PASSING:
            type_routines[type] = mr_sax_passing_update;
            break;
        case TYPE_BOULDER:
            type_routines[type] = boulder_update;
            break;
        case TYPE_DRUMSTICK:
            type_routines[type] = drumstick_update;
            break;
        case TYPE_CAGE_OPENED:
            type_routines[type] = cage_opened_update;
            break;
        case TYPE_CLOUD_SHOT:
            type_routines[type] = cloud_shot_update;
            break;
        case TYPE_RAIN_CLOUD:
            type_routines[type] = rain_cloud_update;
            break;
        case TYPE_CAGE:
            type_routines[type] = cage_update;
            break;
        case TYPE_PIRATE:
            type_routines[type] = pirate_update;
            break;
        case TYPE_CANNON_HELMET_RIDING:
        case TYPE_CANNON_HELMET:
            type_routines[type] = cannon_helmet_update;
            break;
        case TYPE_THROWN_RING:
            type_routines[type] = thrown_ring_update;
            break;
        case TYPE_ROCK_PIECE:
            type_routines[type] = rock_piece_update;
            break;
        case TYPE_TRUMPET:
            type_routines[type] = trumpet_update;
            break;
        case TYPE_CYMBALS:
            type_routines[type] = cymbals_update;
            break;
        case TYPE_STALK_CREATURE:
            type_routines[type] = stalk_creature_update;
            break;
        case TYPE_MIMIC_INSECT:
            type_routines[type] = mimic_insect_update;
            break;
        case TYPE_JUMPING_INSECT:
            type_routines[type] = jumping_insect_update;
            break;
        case TYPE_NOTE_UNUSED:
        case TYPE_NOTE_BOMB:
        case TYPE_NOTE_BLUE:
        case TYPE_NOTE_IN_ROW:
            type_routines[type] = note_update;
            break;
        case TYPE_NOSED_FISH:
            type_routines[type] = nosed_fish_update;
            break;
        case TYPE_TUSKED_FISH:
            type_routines[type] = tusked_fish_update;
            break;
        case TYPE_EYES:
        case TYPE_PINK_EYES:
            type_routines[type] = eyes_aim_and_fire;
            break;
        case TYPE_BOMB_FLYER_HOVERING:
            type_routines[type] = bomb_flyer_hovering_update;
            break;
        case TYPE_BOMB_FLYER:
            type_routines[type] = bomb_flyer_update;
            break;
        case TYPE_DIVING_FLYER:
            type_routines[type] = diving_flyer_update;
            break;
        case TYPE_BOMB:
            type_routines[type] = bomb_update;
            break;
        case TYPE_RIDDEN_MOSKITO:
            type_routines[type] = ridden_moskito_update;
            break;
        case TYPE_WALKING_DRUM:
            type_routines[type] = walking_drum_update;
            break;
        case TYPE_PEPPER:
        case TYPE_SMALL_PEPPER:
            type_routines[type] = pepper_update;
            break;
        case TYPE_FAIRY:
            type_routines[type] = fairy_update;
            break;
        case TYPE_MR_SKOPS:
            type_routines[type] = mr_skops_update;
            break;
        case TYPE_CYMBAL_PARTNER:
        case TYPE_CYMBAL_LEADER:
            type_routines[type] = cymbal_pair_update;
            break;
        case TYPE_WARY_HUNTER:
            type_routines[type] = wary_hunter_update;
            break;
        case TYPE_LEAPING_FISH:
            type_routines[type] = leaping_fish_update;
            break;
        case TYPE_TARAYZAN:
            type_routines[type] = tarayzan_update;
            break;
        case TYPE_PHOTOGRAPHER:
            type_routines[type] = photographer_update;
            break;
        case TYPE_SPIKED_BALL_JUGGLER:
            type_routines[type] = spiked_ball_juggler_update;
            break;
        case TYPE_PAN_FLYER:
        case TYPE_PAN_FLYER_RIGHT:
        case TYPE_PAN_FLYER_FAST:
        case TYPE_PAN_FLYER_FAST_RIGHT:
            type_routines[type] = pan_flyer_update;
            break;
        case TYPE_VIKING:
            type_routines[type] = viking_update;
            break;
        case TYPE_KNIFE:
            type_routines[type] = knife_update;
            break;
        case TYPE_SEAL:
            type_routines[type] = seal_update;
            break;
        case TYPE_BEETLE:
            type_routines[type] = beetle_update;
            break;
        case TYPE_ICICLE:
            type_routines[type] = icicle_steer_to_player;
            break;
        case TYPE_SAUCER_SIGN:
            type_routines[type] = saucer_sign_update;
            break;
        case TYPE_BUD:
            type_routines[type] = (ObjectRoutine *)bud_update_stub;
            break;
        case TYPE_RIDDEN_PAN:
            type_routines[type] = ridden_pan_carry_rider;
            break;
        case TYPE_MR_DARK_FIGHT:
            type_routines[type] = last_fight_update;
            break;
        case TYPE_FIRE_LINE:
            type_routines[type] = fire_line_grow;
            break;
        case TYPE_SPARKLE:
            type_routines[type] = sparkle_update;
            break;
        case TYPE_JOE_SIGN:
            type_routines[type] = joe_sign_update;
            break;
        case TYPE_NEVER_DRAWN:
            type_routines[type] = never_drawn_hide;
            break;
        case TYPE_MR_DARK:
            type_routines[type] = trail_scene_update;
            break;
        case TYPE_TRAIL_PIECE:
            type_routines[type] = trail_piece_update;
            break;
        case TYPE_FIST_CARRIER:
            type_routines[type] = fist_carrier_update;
            break;
        case TYPE_TRAIL_FLAME:
        case TYPE_TRAIL_FLAME_2:
            type_routines[type] = trail_flame_update;
            break;
        case TYPE_LAVA:
            type_routines[type] = lava_update;
            break;
        default:
            type_routines[type] = object_follow_command;
            break;
        }
    }
}
