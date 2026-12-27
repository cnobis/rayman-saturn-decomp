/* Start values of the objects by type, set when a level begins. object_reset is also called later, for objects that
   come back or are taken from the spares. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "enemies.h"
#include "friends.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "lib/libc.h"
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
#include "world_map.h"

/* 1.0 */
#define STEER_SPEED_SCALE_1 16384

/* Screen line of the water surface while the camera is at the bottom of the level */
#define WATER_LINE 144

/* The drawing pass skips layer 0, and the fist flies through objects on it. */
u8 object_get_type_layer(Object *o) {
    u8 layer;

    switch (o->type) {
    case TYPE_WATER:
    case TYPE_SEAL:
        layer = 1;
        break;
    case TYPE_KING:
    case TYPE_SPACE_MAMA_START:
    case TYPE_PLAYER_ECHO:
    case TYPE_SPACE_MAMA:
    case TYPE_SPELL_BREAKER:
    case TYPE_TEXT_RUNNER:
    case TYPE_DUNE:
        layer = 0;
        break;
    case TYPE_RIDDEN_MOSKITO:
        layer = o->hit_points == 0 ? 2 : 0;
        break;
    case TYPE_BLINKING_CLOUD:
    case TYPE_SPARK_SHOT:
    case TYPE_MR_STONE:
    case TYPE_THROWN_SHOT:
    case TYPE_PIRATE:
    case TYPE_THROWN_RING:
    case TYPE_MR_SAX:
    case TYPE_CANNON_HELMET_RIDING:
    case TYPE_BOMB:
    case TYPE_MARACA:
    case TYPE_BOULDER:
    case TYPE_DROPPED_BOMB:
    case TYPE_POTION:
    case TYPE_WHEEL_OF_FOUR:
    case TYPE_WHEEL_OF_FOUR_CLOSE:
    case TYPE_WHEEL_OF_THREE:
    case TYPE_MR_SAX_CHASING:
    case TYPE_MR_SAX_PASSING:
    case TYPE_VIKING:
    case TYPE_KNIFE:
    case TYPE_MR_STONE_WALKING:
    case TYPE_MR_STONE_JUMPING:
    case TYPE_MR_STONE_SHOOTING:
    case TYPE_SPACE_MAMA_FRONT:
    case TYPE_PENDULUM_PIECE:
    case TYPE_CANNON_HELMET:
    case TYPE_LEVEL_CURTAIN:
        layer = 3;
        break;
    case TYPE_PLANK:
        /* Further in front in the level of the pirate ship */
        if (pirate_ship_id != -1)
            layer = 4;
        else
            layer = 7;
        break;
    case TYPE_HANGING_FRUIT:
    case TYPE_STALK_CREATURE:
    case TYPE_BREAKING_BOULDER:
    case TYPE_ROOTED_BOULDER:
    case TYPE_WASHING_MACHINE:
    case TYPE_WAVES_BACK:
        layer = 5;
        break;
    case TYPE_HEALTH_ORB:
    case TYPE_MUSICIAN:
    case TYPE_FULL_HEALTH:
    case TYPE_FIST_POWER_UP:
    case TYPE_SMALL_FORM_INSECT:
    case TYPE_LIFE_STATUE:
    case TYPE_FIST_ABILITY:
    case TYPE_PIRATE_SHIP:
        layer = 6;
        break;
    case TYPE_GROUP_WAKER:
    case TYPE_EXIT_SIGN:
    case TYPE_DRUM:
    case TYPE_WAVES_FRONT:
        layer = 7;
        break;
    case TYPE_FIST:
        if ((current_level == 4 || current_level == 11) && current_world == WORLD_PICTURE_CITY)
            layer = 2;
        else
            layer = 4;
        break;
    case TYPE_HIT_FLASH:
    case TYPE_SPLASH:
    case TYPE_PHOTOGRAPHER:
    case TYPE_SPIKED_STAR:
    case TYPE_SPIKED_STAR_SCRIPTED:
    case TYPE_TORCH:
    case TYPE_SPIKE_WITH_EYES:
    case TYPE_CAGE:
    case TYPE_CAGE_OPENED:
    case TYPE_ROCK_PIECE:
    case TYPE_BURST:
    case TYPE_NOTE:
    case TYPE_NOTE_BOMB_LIT:
    case TYPE_NOTE_BOMB:
    case TYPE_NOTE_BLUE:
    case TYPE_SMALL_NOTE:
    case TYPE_BOULDER_PIECE:
    case TYPE_CLOUD_SHOT:
    case TYPE_DARK_CREATURE:
    case TYPE_SPARK_SHOT_PAIR:
    case TYPE_SPARKLE:
    case TYPE_LIGHTNING:
    case TYPE_TREBLE_CLEF:
    case TYPE_MR_SKOPS:
    case TYPE_TING:
    case TYPE_CYMBAL_PARTNER:
    case TYPE_FAIRY_DUST:
    case TYPE_ROPED_SLAB:
    case TYPE_ROPE_HIT_MARK:
    case TYPE_MIXED_CLAW:
    case TYPE_LAVA:
    case TYPE_MR_SKOPS_CLAW:
        layer = 2;
        break;
    default:
        layer = 4;
        break;
    }
    return layer;
}

/* Records the start values for object_reset. Types that act alone wait far outside the level until they are needed, and
   a hunter placed left of the map does the same. */
void object_store_start(Object *o) {
    u8 type = o->type;

    if (type_flags[type].acts_alone) {
        o->x = FAR_AWAY;
        o->y = FAR_AWAY;
    } else if ((type == TYPE_HUNTER || type == TYPE_SMALL_HUNTER) && o->x < 0) {
        o->x = FAR_AWAY;
        o->y = FAR_AWAY;
    }
    o->scale = 0;
    o->start_x = o->x;
    o->start_y = o->y;
    o->start_state = o->state;
    o->start_step = o->step;
    o->start_hit_points = o->hit_points;
    o->entry_state = ENTRY_MAY_ENTER;
    switch (o->type) {
    case TYPE_SPACE_MAMA_START:
    case TYPE_SPACE_MAMA:
        space_mama_find_companions();
        break;
    case TYPE_FAIRY:
        o->notice_range = 200;
        break;
    case TYPE_TRUMPET:
    case TYPE_JUMPING_INSECT:
        o->notice_range = 160;
        break;
    case TYPE_MAGICIAN:
    case TYPE_MOSKITO:
    case TYPE_WALKING_THROWER:
    case TYPE_RED_MOSKITO:
        o->notice_range = 60;
        break;
    case TYPE_BANDIT:
    case TYPE_BANDIT_LOBBING:
    case TYPE_STALK_CREATURE:
    case TYPE_MR_SAX_PASSING:
        o->notice_range = 180;
        break;
    case TYPE_STONE_GUARD:
    case TYPE_HAMMER_CLOWN:
    case TYPE_MIMIC_INSECT:
    case TYPE_STONE_GUARD_WALKING:
        o->notice_range = 220;
        break;
    case TYPE_STONE_MAN:
    case TYPE_STONE_CAP:
    case TYPE_STONE_MAN_SPARKING:
    case TYPE_MUSICIAN:
    case TYPE_PIRATE:
    case TYPE_SPIKED_BALL_JUGGLER:
    case TYPE_STONE_CAP_SENT:
        o->notice_range = 100;
        break;
    case TYPE_PAN_FLYER:
    case TYPE_PAN_FLYER_FAST:
        o->notice_range = 150;
        break;
    case TYPE_PAN_FLYER_RIGHT:
    case TYPE_PAN_FLYER_FAST_RIGHT:
        o->notice_range = 50;
        break;
    case TYPE_BOMB_FLYER_HOVERING:
        o->notice_range = 200;
        break;
    case TYPE_SPIKE_WITH_EYES:
        o->notice_range = 250;
        break;
    case TYPE_CYMBALS:
    case TYPE_CYMBAL_PARTNER:
    case TYPE_CYMBAL_LEADER:
        o->notice_range = 0;
        break;
    case TYPE_DRUMSTICK:
        o->own_3C = 0;
        break;
    case TYPE_MR_SKOPS:
        o->notice_range = 160;
        break;
    case TYPE_WATER_CLOWN:
    case TYPE_VIKING:
        o->notice_range = 150;
        break;
    case TYPE_MR_DARK:
    case TYPE_MR_DARK_FIGHT:
        o->notice_range = 150;
        break;
    default:
        o->notice_range = 40;
        break;
    }
    o->own_3E = 0;
}

/* Leaves the object out of play. The caller decides if it is alive. */
void object_reset(Object *o) {
    s16 frames;

    o->script_arg = 0;
    OBJECT_FLAGS(o)->active = 0;
    o->layer = object_get_type_layer(o);
    o->hit_zones = type_hit_zones[o->type];
    /* The sign stays the way it was turned. */
    if (o->type != TYPE_SAUCER_SIGN) {
        o->state = o->start_state;
        o->step = o->start_step;
    }
    o->x = o->start_x;
    o->y = o->start_y;
    o->frame = 0;
    o->speed_x = 0;
    o->speed_y = 0;
    o->anim = OBJECT_STEP(o).anim;
    o->anim_change = 0;
    o->flags &= ~OBJ_FLIP;
    o->counts[0] = 0;
    o->counts[1] = 0;
    o->timer = -1;
    o->link = -1;
    o->noticed = 0;
    o->script_pos = -1;
    OBJECT_FLAGS(o)->script_on = o->script != 0;
    /* tile up to tile_below */
    libc_memset(&o->tile, 0, 5);
    script_update(o);
    o->last_cell = 0;
    o->script_depth = -1;
    o->hit_points = o->start_hit_points;
    o->entry_state = ENTRY_MAY_ENTER;
    o->own_6B = 0;
    o->own_69 = 0;
    OBJECT_FLAGS2(o)->splashed = 0;
    OBJECT_FLAGS2(o)->anim_changed = 0;
    OBJECT_FLAGS2(o)->moved = 0;
    switch (o->type) {
    case TYPE_MR_SAX:
    case TYPE_MR_SAX_CHASING:
    case TYPE_MR_SAX_PASSING:
        mr_sax_init(o);
        break;
    case TYPE_JOE_PLUG:
        /* Joe's plug stays in once the player has put it in. */
        if (!(progress_flags[1] & JOE_PLUG_IN))
            break;
        joe_plug_was_hit = 1;
        object_set_state_and_step(o, 0, 2);
        o->start_step = 2;
        script_go_to_label(o, 1, 1);
        break;
    case TYPE_WAVES_BACK:
    case TYPE_WAVES_FRONT:
        o->x = o->start_x = -15;
        break;
    case TYPE_MIXED_BIRD:
        /* The bird dives straight down to the ground level of the player. */
        steer_target_x = o->x;
        steer_target_y = object_ground_y(&player) - o->offset_y + 16;
        steer_speed_scale = STEER_SPEED_SCALE_1;
        steer_speed_extra = 0;
        break;
    case TYPE_PENCIL_DOWN:
    case TYPE_PENCIL_UP:
        /* Random to keep the pencils out of step */
        o->frame = random_up_to(o->anims[o->anim].frame_count - 1);
        break;
    case TYPE_NUMBERED_PENCIL:
    case TYPE_SHIELD:
        /* For some types hit_points is a parameter from the level file. Here it is the frame. */
        o->frame = o->hit_points;
        break;
    case TYPE_HANGING_NEEDLE:
    case TYPE_STANDING_NEEDLE:
    case TYPE_SIDE_NEEDLE:
    case TYPE_DOUBLE_NEEDLE:
        /* Bit 0 of hit_points is the flip. */
        OBJECT_FLAGS(o)->flip = o->hit_points;
        break;
    case TYPE_PENCIL_DOWN_LEADER:
    case TYPE_PENCIL_UP_LEADER:
        o->own_3E = 0;
        break;
    /* counts[1] is the gravity period. Fruit falls slowly. */
    case TYPE_DROPPED_ORANGE_FRUIT:
    case TYPE_ORANGE_FRUIT:
        o->counts[1] = 5;
        break;
    case TYPE_DROPPED_RED_FRUIT:
        o->counts[1] = 10;
        break;
    case TYPE_SPACE_MAMA_START:
        o->type = TYPE_SPACE_MAMA;
        /* fall through */
    case TYPE_SPACE_MAMA:
        space_mama_set_type(o, 1);
        space_mama_set_arena(o);
        steer_speed_scale = STEER_SPEED_SCALE_1;
        steer_speed_extra = 0;
        throw_from_part = -1;
        boss_in_range = 0;
        hit_point_bar_on = 0;
        o->own_6B = 180;
        interrupted_list_number = -1;
        boss_list_index = 0;
        boss_command_due = 0;
        boss_list_number = 0;
        break;
    case TYPE_RED_MOSKITO:
        boss_list_number = 2;
        goto both_moskitos;
    case TYPE_MOSKITO:
        boss_list_number = 0;
    both_moskitos:
        moskito_set_arena(o);
        steer_speed_scale = STEER_SPEED_SCALE_1;
        steer_speed_extra = 0;
        boss_in_range = 0;
        hit_point_bar_on = 0;
        o->own_6B = 100;
        interrupted_list_number = -1;
        boss_list_index = 0;
        boss_command_due = 0;
        break;
    case TYPE_HUNTER:
        o->own_5E[0] = 30;
        o->flags2 &= ~OBJ2_CARRIES;
        break;
    case TYPE_WALKER_REMEMBERED:
        o->timer = 0;
        break;
    case TYPE_DARK_CREATURE:
        /* own_5E[1] is the variant (set in the level file). */
        switch (o->own_5E[1]) {
        case 1:
            o->own_69 = DARK_WALKS;
            o->notice_range = 0;
            break;
        case 2:
            o->own_69 = DARK_FLIES_THROUGH;
            o->notice_range = 60;
            break;
        case 3:
            o->own_69 = DARK_FLIES_THROUGH | DARK_CHARGES;
            o->notice_range = 170;
            break;
        case 4:
            o->own_69 = DARK_WALKS | DARK_FLIES_THROUGH;
            o->notice_range = 100;
            break;
        case 5:
            /* angle of its wave */
            o->link = 0;
            o->own_69 = DARK_WAVES;
            o->notice_range = 0;
            break;
        case 6:
            o->own_69 = DARK_FLIES;
            o->notice_range = 60;
            break;
        case 7:
            /* 32 is never read. */
            o->own_69 = DARK_FLIES | 32;
            o->notice_range = 120;
            break;
        }
        break;
    case TYPE_PINK_EYES:
        o->own_3C = 40;
        o->timer = 40;
        break;
    case TYPE_PIRATE:
        o->own_69 = 1;
        break;
    case TYPE_CANNON_HELMET_RIDING:
    case TYPE_CANNON_HELMET:
        cannon_helmet_set_riding(o, o->start_step == 14);
        o->timer = 0;
        o->notice_range = 80;
        break;
    /* timer counts down from link. */
    case TYPE_BLINKING_CLOUD:
        o->link = 100;
        o->timer = 100;
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_CRUMBLING_CLOUD:
        /* own_3E is the time from the player's first step on it until it crumbles, own_3C the time until it is gone
           after that. The player falls when own_3C reaches timer. */
        if (current_world != WORLD_DREAM_FOREST) {
            frames = object_anim_frames_left(o, 1) - 2;
            o->own_3C = frames;
            o->timer = o->own_3C;
        } else {
            o->own_3C = 40;
            o->timer = 20;
        }
        o->own_3E = 20;
        o->flags2 |= OBJ2_CARRIES;
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_HURTING_CLOUD:
        o->link = 15;
        o->timer = 15;
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_SPRING:
    case TYPE_SPRING_FLOWER:
    case TYPE_WALKING_DRUM:
    case TYPE_SPRING_STUMP:
    case TYPE_SPRING_PEN:
        o->link = 1;
        o->timer = 1;
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_BOMB_FLYER_HOVERING:
    case TYPE_BOMB_FLYER:
    case TYPE_DIVING_FLYER:
        o->own_69 = 0;
        o->own_3E = 0;
        break;
    case TYPE_MR_SKOPS:
        o->notice_range = 160;
        mr_skops_phase = 0;
        break;
    case TYPE_PHOTOGRAPHER:
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_HANGING_FRUIT:
        o->flags |= OBJ_ALIVE;
        break;
    case TYPE_CYMBAL_PARTNER:
    case TYPE_CYMBAL_LEADER:
        o->own_3E = 0;
        break;
    case TYPE_PAN_FLYER_RIGHT:
    case TYPE_PAN_FLYER_FAST_RIGHT:
        o->flags |= OBJ_FLIP;
        break;
    case TYPE_MR_DARK_FIGHT:
        o->own_3C = 0;
        break;
    case TYPE_JUMPING_INSECT:
        /* Walking backward sets this bit in the step table, which all insects of the level share. */
        o->states[1][0].flags &= ~STEP_BACKWARD;
        o->states[1][2].flags &= ~STEP_BACKWARD;
        o->link = 0;
        break;
    case TYPE_FOLLOWER_LIGHT:
        /* One of the two lights that follow the player has step 57 in the level file. */
        if (o->state == 0 && o->step == 57)
            player_follower_first = o;
        else
            player_follower_second = o;
        o->layer = 3;
        /* fall through */
    case TYPE_FAIRY_DUST:
    case TYPE_SEAL:
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        break;
    }
}

/* record_start is set if the objects come fresh from the disc. */
void level_set_up_objects(u8 record_start) {
    s16 count;
    s16 first_viking = -1;
    s16 second_viking = -1;
    Object *o;
    s16 i;
    s16 unused;

    player_rides_pan = 0;
    split_object_count = 0;
    splash_count = 0;
    boss_in_range = 0;
    boulder_count = 0;
    musician_id = -1;
    scroll_marker_count = 0;
    vehicle_object_id = -1;
    small_form_object_id = -1;
    life_gain_object_id = -1;
    full_health_object_id = -1;
    fairy_id = -1;
    water_leader_id = -1;
    ridden_moskito_id = -1;
    pirate_ship_id = -1;
    viking_id = -1;
    player_echo_id = -1;
    roped_slab_id = -1;
    timed_tings_left = 0;
    mixed_stone_bird_id = -1;
    mixed_viking_id = -1;
    mixed_viking_2_id = -1;
    mixed_bird_id = -1;
    fist_holder_id = -1;
    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        o->id = i;
        if (record_start)
            object_store_start(o);
        o->wake_delay = 0;
        if (o->type == TYPE_SAUCER_SIGN) {
            /* object_reset leaves these two alone. */
            o->state = o->start_state;
            o->step = o->start_step;
        }
        object_reset(o);
        if (type_flags[o->type].acts_alone) {
            o->x = FAR_AWAY;
            o->y = FAR_AWAY;
            o->flags &= ~OBJ_ALIVE;
        } else
            o->flags |= OBJ_ALIVE;
        switch (o->type) {
        case TYPE_PLANK:
            o->x = 1;
            break;
        case TYPE_WAVES_FRONT:
            o->x += 2;
            break;
        case TYPE_POTION:
            /* The potion lies here from the moment the musician gives it (bit4 is POTION_GIVEN) until the player has
               the super helicopter. */
            if (player_abilities[0] & CAN_SUPER_HELICOPTER)
                o->flags &= ~OBJ_ALIVE;
            else
                OBJECT_FLAGS(o)->alive = ((ByteBits *)&progress_flags[1])->bit4;
            break;
        case TYPE_STONE_PENDULUM:
            o->own_3C = 0;
            o->timer = 0;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_FIST_HOLDER:
            fist_holder_id = o->id;
            o->flags |= OBJ_ALIVE;
            break;
        /* The bosses of the last fight wait for their rounds. */
        case TYPE_MIXED_STONE_BIRD:
            mixed_stone_bird_id = o->id;
            o->own_3C = 0;
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_MIXED_BIRD:
            mixed_bird_id = o->id;
            o->own_3C = 0;
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_MIXED_VIKING:
            mixed_viking_id = o->id;
            o->own_3C = 0;
            first_viking = o->id;
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_MIXED_VIKING_2:
            mixed_viking_2_id = o->id;
            o->own_3C = 0;
            second_viking = o->id;
            o->flags = (o->flags | OBJ_FLIP) & ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_ROPED_SLAB:
            o->flags |= OBJ_ALIVE;
            roped_slab_id = i;
            o->timer = 0;
            break;
        case TYPE_ROPE_WEIGHT:
            o->flags |= OBJ_ALIVE;
            o->hit_points = o->start_hit_points >> 2;
            if (roped_slab_id == -1)
                break;
            /* Whatever is computed here is replaced by start_y. */
            if (o->x < level_objects.list[roped_slab_id].x)
                o->y = level_objects.list[roped_slab_id].y + 112;
            else
                o->y = level_objects.list[roped_slab_id].y + 120;
            o->y = o->start_y;
            break;
        case TYPE_PENCIL_DOWN_WAVE:
        case TYPE_PENCIL_UP_WAVE:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_WATER:
            /* The water surface is a row of objects. The one with hit points leads it from the left edge of the screen.
               Outside Dream Forest its hit points then count the pieces, and own_3C is the x of the last one. */
            if (o->hit_points) {
                o->x = camera_x - o->offset_x;
                if (current_world == WORLD_DREAM_FOREST) {
                    /* Starts below the screen. hit_points is the number of frames until the row is laid out, 1 if the
                       player already has the seed. */
                    if (player_abilities[0] & CAN_PLANT_SEED)
                        o->hit_points = 1;
                    o->y = camera_y_max + SCREEN_HEIGHT;
                } else {
                    o->own_3C = o->x;
                    o->hit_points = 0;
                    if (current_world != WORLD_BLUE_MOUNTAINS || current_level != 7) {
                        o->start_y = o->y = camera_y_max + WATER_LINE;
                        if ((current_world == WORLD_CAVES && current_level == 8) || current_world == WORLD_PICTURE_CITY)
                            o->start_y = o->y = camera_y_max + WATER_LINE + 10;
                    } else {
                        /* no effect, but compiles differently without it */
                        o->start_y = o->start_y;
                        o->own_26 = 0;
                    }
                }
                o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                water_leader_id = i;
                o->timer = 0;
                object_update_screen_pos(o);
                break;
            }
            /* The other pieces from left to right. The four steps are used in rotation. In Dream Forest water_update
               does this later. */
            if (water_leader_id != -1 && current_world != WORLD_DREAM_FOREST) {
                o->flags &= ~OBJ_FLIP;
                o->speed_y = 0;
                o->speed_x = 0;
                o->x = level_objects.list[water_leader_id].own_3C += WATER_PIECE_WIDTH;
                o->y = level_objects.list[water_leader_id].y;
                if (current_world != WORLD_BLUE_MOUNTAINS || current_level != 7) {
                    o->start_y = camera_y_max + WATER_LINE;
                    if (current_world == WORLD_PICTURE_CITY)
                        o->start_y = camera_y_max + WATER_LINE + 10;
                    if (current_world == WORLD_CAVES && current_level == 8)
                        o->start_y = o->y = level_objects.list[water_leader_id].y + water_leader_id - o->id;
                } else {
                    o->start_y = o->y;
                    o->own_26 = 0;
                }
                object_update_screen_pos(o);
                o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                o->step = ++level_objects.list[water_leader_id].hit_points;
                if (o->step > 3)
                    o->step -= 4;
                o->timer = 0;
            } else
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_TARAYZAN:
            OBJECT_FLAGS(o)->alive = !(player_abilities[0] & CAN_PLANT_SEED);
            break;
        case TYPE_FAIRY:
            o->flags |= OBJ_ALIVE;
            fairy_id = i;
            break;
        case TYPE_RIDDEN_MOSKITO:
            /* With hit points this is an invisible marker that tells the real Moskito where on the screen to fly. The
               real one has none and comes in from the left. */
            if (o->hit_points) {
                o->flags |= OBJ_ALIVE;
                break;
            }
            o->x = o->start_x = player.x - 200;
            o->y = player.y - 50;
            object_set_state_and_step(o, 0, 9);
            o->speed_x = 2;
            o->speed_y = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE | OBJ_FLIP;
            o->own_3C = 0;
            o->own_3E = 0;
            o->own_6B = 0;
            ridden_moskito_id = i;
            break;
        case TYPE_SMALL_FORM:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            small_form_object_id = i;
            break;
        case TYPE_START_POSITION:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case TYPE_SCROLL_SIGN:
            scroll_marker_ids[scroll_marker_count] = i;
            o->y = o->start_y;
            o->x = o->start_x;
            scroll_marker_count++;
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_CYMBALS:
            split_object_ids[split_object_count++] = i;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_PLAYER:
            o->flags &= ~OBJ_ALIVE;
            vehicle_object_id = i;
            break;
        case TYPE_FIST_ECHO:
            o->flags &= ~OBJ_ALIVE;
            fist_echo_id = o->id;
            break;
        case TYPE_FIST:
            o->step = o->start_step = player_fist.power;
            fist_id = i;
            o->unk_62 = 7;
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_HIT_FLASH:
            status_sprites_id = i;
            o->unk_62 = 7;
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_WALKER:
            o->unk_62 = 7;
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_PINK_EYES:
            o->timer = 40;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_PHOTOGRAPHER:
            o->own_6B = 0;
            break;
        case TYPE_SPLASH:
            splash_ids[splash_count++] = i;
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_PLANTED_SEED:
            o->timer = 0;
            /* never read, but compiles differently without it */
            unused = i / 100;
            goto not_alive;
        case TYPE_WALKING_THROWER:
            o->flags |= OBJ_ALIVE;
            o->own_3E = 0;
            break;
        case TYPE_GIVING_WAY_PLATFORM:
        case TYPE_GIVING_WAY_PLATFORM_2:
            /* Time in game frames until the last frame of the animation */
            {
                Step *step = &OBJECT_STEP(o);

                o->own_3E = o->own_3C = (o->anims[step->anim].frame_count - 1) * (step->timing >> 4);
            }
            o->flags &= ~OBJ_ALIVE;
            o->unk_62 = 7;
            break;
        case TYPE_STALK_CREATURE:
            o->unk_62 = 7;
            o->own_6B = 0;
            o->flags |= OBJ_ALIVE;
            break;
        /* Spares */
        case TYPE_BULLET:
        case TYPE_BULLET_LOBBED:
        case TYPE_TRAIL_PIECE:
        case TYPE_HOT_ROCK:
        case TYPE_SPARK_SHOT:
        case TYPE_DROPPED_ORANGE_FRUIT:
        case TYPE_DROPPED_RED_FRUIT:
        case TYPE_CAGE_OPENED:
        case TYPE_WATER_BALL:
        case TYPE_THROWN_SHOT:
        case TYPE_NOTE_UNUSED:
        case TYPE_THROWN_RING:
        case TYPE_BOMB:
        case TYPE_ROCK_PIECE:
        case TYPE_BURST:
        case TYPE_NOTE:
        case TYPE_NOTE_BOMB_LIT:
        case TYPE_NOTE_BOMB:
        case TYPE_NOTE_BLUE:
        case TYPE_BOULDER:
        case TYPE_SMALL_NOTE:
        case TYPE_FIST_CARRIER:
        case TYPE_BOULDER_PIECE:
        case TYPE_WASHING_MACHINE:
        case TYPE_RAIN_CLOUD:
        case TYPE_DROPPED_BOMB:
        case TYPE_CLOUD_SHOT:
        case TYPE_STONE_CAP_SENT:
        case TYPE_DARK_EYE:
        case TYPE_SPARK_SHOT_PAIR:
        case TYPE_MARACA_HANDLE:
        case TYPE_SPARKLE:
        case TYPE_LIGHTNING:
        case TYPE_THROWN_PAN:
        case TYPE_SPACE_SHOT:
        case TYPE_SPACE_POT:
        case TYPE_SPACE_POT_PIECE:
        case TYPE_ICICLE:
        case TYPE_SEAL:
        case TYPE_BUD:
        case TYPE_TRAIL_FLAME:
        case TYPE_TRAIL_FLAME_2:
        case TYPE_FIRE_LINE:
        case TYPE_MIXED_VIKING_SHOT:
        case TYPE_SPACE_SHOT_2:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            o->unk_62 = 7;
            break;
        case TYPE_PLAYER_ECHO:
            {
                Object *original = &player;

                o->anims = original->anims;
            }
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            o->unk_62 = 7;
            player_echo_id = o->id;
            break;
        case TYPE_KNIFE:
            o->link = 1;
            o->timer = 1;
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            o->unk_62 = 7;
            break;
        case TYPE_LEAPING_FISH:
            /* If two in a row have the same x, the second one is dropped. */
            if (i > 0) {
                Object *previous = &level_objects.list[i - 1];

                o->flags |= OBJ_ALIVE;
                if (previous->type == TYPE_LEAPING_FISH && previous->x == o->x)
                    o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            }
            break;
        case TYPE_MR_STONE:
        case TYPE_MR_STONE_WALKING:
        case TYPE_MR_STONE_JUMPING:
            mr_stone_reset(o);
            break;
        case TYPE_ROOTED_BOULDER:
            /* The player had to knock the boulder loose to get the potion. */
            if (progress_flags[1] & POTION_GIVEN) {
                object_set_step(o, 10);
                o->start_step = 10;
            }
            /* fall through */
        case TYPE_BREAKING_BOULDER:
            o->unk_62 = 7;
            boulder_ids[boulder_count] = o->id;
            boulder_count++;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_MUSICIAN:
            o->flags |= OBJ_ALIVE;
            o->unk_62 = 7;
            musician_id = o->id;
            if (progress_flags[1] & POTION_GIVEN) {
                o->start_step = 4;
                object_set_state_and_step(o, 0, 4);
            }
            break;
        case TYPE_FULL_HEALTH:
            o->unk_62 = 7;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_LIFE_STATUE:
        case TYPE_FIST_ABILITY:
            o->unk_62 = 7;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_PIRATE_SHIP:
            o->own_3C = -1;
            o->own_3E = 0;
            o->own_6B = 0;
            pirate_ship_id = i;
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_VIKING:
            viking_id = i;
            /* fall through */
        case TYPE_GROUP_WAKER:
        case TYPE_SPIKED_BALL:
        case TYPE_PLUM:
        case TYPE_SMALL_HUNTER:
        case TYPE_TORCH:
        case TYPE_CAGE:
        case TYPE_DRUM:
        case TYPE_STRIPED_FISH:
        case TYPE_NOSED_FISH:
        case TYPE_TUSKED_FISH:
        case TYPE_PLUM_FLOATING:
        case TYPE_TREBLE_CLEF:
        case TYPE_MONK_WITH_SIX_BALLS:
        case TYPE_WARY_HUNTER:
        case TYPE_PLUM_HANGING:
        case TYPE_ROLLING_BALL:
            o->flags |= OBJ_ALIVE;
            break;
        case TYPE_SEED:
        case TYPE_SPACE_MAMA_FRONT:
        case TYPE_MIXED_CLAW:
        case TYPE_TEXT_RUNNER:
        not_alive:
            o->flags &= ~OBJ_ALIVE;
            break;
        case TYPE_MR_DARK:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            o->x = o->start_x = 0;
            o->y = o->start_y = 0;
            break;
        }
        /* All six cages are open. */
        if (map_places[current_map_place].done_count == 6 && o->type == TYPE_CAGE) {
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            object_set_done(o->id);
        }
        /* Timed levels bring back what was taken before. Numbered orbs never appear. */
        if ((!level_has_time_limit && type_flags[o->type].stays_done && object_is_done(o->id))
            || o->type == TYPE_NUMBERED_ORB)
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        if (level_has_time_limit && o->type == TYPE_TING)
            timed_tings_left++;
    }
    if (first_viking != -1 && second_viking != -1) {
        level_objects.list[first_viking].own_3E = second_viking;
        level_objects.list[second_viking].own_3E = first_viking;
    }
    /* Only the Tings collected here count in a timed level. The player's own are set aside. */
    if (level_has_time_limit) {
        tings_before_timed_level = player_counters.ting_count;
        player_counters.ting_count = 0;
    }
}
