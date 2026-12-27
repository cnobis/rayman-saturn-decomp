/* There are two passes over the active objects. The first runs only while the player can be hurt. It handles what hurts
   him and some of the things he collects. The second is player_touch_objects and always runs, for the types with
   is_taken_by_touch such as Tings and exit signs. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "last_fight.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "slave_cpu.h"
#include "sound.h"

enum {
    FIST_POWER_UP_STRONG = 7, /* strong fist of the same power */
    FIST_POWER_UP_NEXT = 14   /* next power */
};

/* Frames of protection after a hit in the second pass */
#define SAFE_FRAMES 60
#define SAFE_FRAMES_TRAIL 10

#define TINGS_FOR_LIFE 100
#define TING_TAKEN 23

#define PLAYER_IS_HIT() \
    ((player.state == PLAYER_IN_AIR && player.step == AIR_HIT) \
     || (player.state == PLAYER_STANDING && player.step == STAND_HIT_LYING))

#define DOTS_START(program) CALLED_AS(s32 (*)(s16), dots_start_program)(program)

/* Scenery goes back to the side it was drawn for. Creatures face the player, and some start to walk. */
void object_appear(Object *o) {
    object_play_sound(SOUND_OBJECT_APPEARS, o->id);
    switch (o->type) {
    case TYPE_SPIKE_WITH_EYES:
        if (o->step == 4) {
            object_face_player(o);
            break;
        }
    case TYPE_LIFT:
    case TYPE_PLATFORM:
    case TYPE_THIN_PLATFORM:
    case TYPE_SCRIPTED_CLOUD:
    case TYPE_HURTING_CLOUD:
    case TYPE_CRUMBLING_CLOUD:
    case TYPE_SPRINGY_CLOUD:
    case TYPE_BLINKING_CLOUD:
    case TYPE_SPRING:
    case TYPE_SPIKED_STAR:
    case TYPE_EXIT_SIGN:
    case TYPE_SPIKED_STAR_SCRIPTED:
    case TYPE_HOT_ROCK_FLYING:
    case TYPE_CAGE:
    case TYPE_SCRIPTED_CLOUD_THIN:
    case TYPE_SPRINGY_PLATFORM:
    case TYPE_HOT_ROCK_FALLING:
    case TYPE_FULL_HEALTH:
    case TYPE_SPIKED_BALL_ON_CHAIN:
    case TYPE_ICE_CURTAIN:
    case TYPE_SCRIPTED_HAZARD:
    case TYPE_SPIKED_ICE_BALL:
    case TYPE_BREAKING_BOULDER:
    case TYPE_LIFE_STATUE:
    case TYPE_PINK_EYES:
    case TYPE_CRYSTAL_TARGET:
    case TYPE_SPRING_PEN:
        o->flags &= ~OBJ_FLIP;
        break;
    case TYPE_HUNTER:
    case TYPE_SMALL_HUNTER:
    case TYPE_WARY_HUNTER:
        object_face_player(o);
        if (o->flags & OBJ_FLIP)
            script_go_to_label(o, LABEL_GO_RIGHT, 1);
        else
            script_go_to_label(o, LABEL_GO_LEFT, 1);
        break;
    case TYPE_DARK_CREATURE:
        /* own_5E[1] is the variant of the creature. */
        switch (o->own_5E[1]) {
        case 2:
        case 3:
        case 6:
        case 7:
            break;
        default:
            object_face_player(o);
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
            else
                script_go_to_label(o, LABEL_GO_LEFT, 1);
            break;
        }
        break;
    case TYPE_HAMMER_CLOWN:
        object_face_player(o);
        script_go_to_label(o, 7, 1);
        break;
    default:
        object_face_player(o);
        break;
    }
}

/* The whole group enters play in this frame. The first is the object that groups_release_triggers has left in own_3E.
   Objects that are done for good stay away if their type has stays_done. */
void group_objects_appear(Object *toucher) {
    s16 id = toucher->own_3E;
    s16 last;
    Object *o;

    if (id == toucher->id)
        return;
    do {
        o = &level_objects.list[id];
        if (!type_flags[o->type].stays_done || !object_is_done(o->id)) {
            object_reset(o);
            o->flags |= OBJ_ALIVE;
            object_enter_play(o, 1);
            object_appear(o);
        }
        last = id;
        id = group_next[o->id];
        object_leave_group(o);
    } while (last != id);
}

/* Cymbals strike in frames 20 to 22. A player close to the middle is caught: he disappears and is linked to them.
   Farther out he is hit. If he jumps against them at any other time his jump ends there and he moves along.

   For a TYPE_CYMBAL_LEADER the zones of its partner are tested two frames ahead of where the partner is. */
void cymbals_touch_player(Object *o) {
    s16 zone;
    s16 strike_step;
    s16 dy;
    s16 partner_id;
    Object *partner;
    s16 dx;

    zone = 0;
    if (o->type == TYPE_CYMBAL_LEADER) {
        partner_id = group_next[o->id];
        strike_step = 10;
        if (partner_id != o->id) {
            partner = &level_objects.list[partner_id];
            if (partner->type == TYPE_CYMBAL_PARTNER) {
                if (partner->speed_y > 128)
                    partner->speed_y = 1;
                else if (partner->speed_y < -128)
                    partner->speed_y = -1;
                partner->y += partner->speed_y << 1;
                zone = object_meets_box_in_zones(TYPE_PLAYER, player_box_x, player_box_y, player_box_w, player_box_h,
                                                 partner);
                partner->y -= partner->speed_y << 1;
                dy = partner->speed_y * 2;
            }
        }
    } else {
        zone = object_meets_box_in_zones(TYPE_PLAYER, player_box_x, player_box_y, player_box_w, player_box_h, o);
        dy = o->speed_y;
        strike_step = 1;
    }
    if (zone == -1)
        return;
    zone--; /* zones are counted from 1 */
    if (player.state == PLAYER_IN_AIR && player.step != AIR_TOP && player.step != AIR_FALL) {
        if (player.step != AIR_HIT)
            object_set_step(&player, AIR_TOP);
        if (dy > 128)
            dy = 1;
        else if (dy < -128)
            dy = -1;
        player.y += dy;
        player.own_3E = 0;
        player.speed_y = 0;
    }
    if (PLAYER_IS_HIT())
        return;
    if (o->frame < 20 || o->frame > 22)
        return;
    if (o->state != 0)
        return;
    if (o->step != strike_step)
        return;
    if ((o->own_5E[1] == 1 || zone == 1) && player.flags & OBJ_ALIVE && !PLAYER_IS_HIT()) {
        dx = player.x + player.offset_x - o->x - o->offset_x;
        if (ABS(dx) <= 24) {
            player.speed_x = 0;
            player.speed_y = 0;
            player_fine_speed_x = 0;
            player.flags &= ~OBJ_ACTIVE;
            player.timer = -1;
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
            player.link = o->id;
            return;
        }
        if (dx < 0)
            player.flags |= OBJ_FLIP;
        else
            player.flags &= ~OBJ_FLIP;
        player_take_hit(1, o);
        return;
    }
    if (o->own_5E[1] == 0 || zone == 0)
        player.flags |= OBJ_FLIP;
    else
        player.flags &= ~OBJ_FLIP;
    player_take_hit(1, o);
}

/* A small creature with a crown. The sound function is a stub, so nothing happens. */
void king_touch_player(Object *unused) {
    UNDECLARED(sound_stub_king)();
}

/* Types without a case hurt him. While the protection of a hit in this pass runs, touching one still knocks him back
   but costs nothing. */
void player_touch_objects(void) {
    Object *o;
    s16 i;
    s16 hit;
    s16 timer;

    i = 0;
    for (o = &level_objects.list[active_ids[0]]; i < active_count; i++, o = &level_objects.list[active_ids[i]]) {
        if (!type_flags[o->type].is_taken_by_touch)
            continue;
        if (!(OBJECT_STEP(o).flags & STEP_TOUCHES))
            continue;
        if (player.state == PLAYER_SPECIAL && player.step == MOVE_DIE_SHRINK)
            continue;
        if (o->type == TYPE_CYMBALS || o->type == TYPE_CYMBAL_LEADER)
            hit = 0; /* tested in cymbals_touch_player */
        else
            hit = object_meets_box(TYPE_PLAYER, player_box_x, player_box_y, player_box_w, player_box_h, o);
        if (hit == -1)
            continue;
        switch (o->type) {
        case TYPE_KING:
            king_touch_player(o);
            continue;
        case TYPE_TING:
            object_play_sound(SOUND_TING_TAKEN, o->id);
            object_set_step(o, TING_TAKEN);
            /* The last Ting of a timed level starts the 32 frames until it ends (see timed_level_update_win). */
            if (level_has_time_limit != 0) {
                timed_tings_left--;
                player_counters.ting_count = ++pending_ting_count;
                if (timed_tings_left == 0)
                    screen_frame_count = -32;
            } else
                player_counters.ting_count++;
            /* The life counts when its object in the status display is done, or at once if no object is free. */
            if (player_counters.ting_count >= TINGS_FOR_LIFE) {
                sparkle_show_at_object(o);
                if (level_has_time_limit != 0)
                    life_gain_object_id = -1;
                else
                    life_gain_object_id = sparkle_allocate_on_screen();
                if (life_gain_object_id == -1)
                    player_add_life();
                player_counters.ting_count -= TINGS_FOR_LIFE;
                life_from_hundred_given = 1;
            }
            UNDECLARED(slave_queue_particle_burst)(o->screen_x + 10, o->screen_y + 10);
            continue;
        case TYPE_LIFE_STATUE:
            sparkle_show_at_object(o);
            object_play_sound(SOUND_LIFE_TAKEN, o->id);
            /* A life that is still on display counts now. */
            if (life_gain_object_id != -1) {
                player_add_life();
                level_objects.list[life_gain_object_id].flags &= ~OBJ_ALIVE;
            }
            life_gain_object_id = sparkle_allocate_on_screen();
            if (life_gain_object_id == -1)
                player_add_life();
            o->flags &= ~OBJ_ALIVE;
            object_set_done(o->id);
            continue;
        case TYPE_FULL_HEALTH:
            sparkle_show_at_object(o);
            if (full_health_object_id != -1) {
                player.hit_points = FULL_HIT_POINTS;
                player_counters.max_hit_points = FULL_HIT_POINTS;
                level_objects.list[full_health_object_id].flags &= ~OBJ_ALIVE;
            }
            full_health_object_id = sparkle_allocate_on_screen();
            if (full_health_object_id == -1) {
                player.hit_points = FULL_HIT_POINTS;
                player_counters.max_hit_points = FULL_HIT_POINTS;
            }
            o->flags &= ~OBJ_ALIVE;
            object_play_sound(SOUND_FULL_HEALTH_TAKEN, o->id);
            continue;
        case TYPE_DOTS_TRIGGER:
            /* The programs show, hide or speed up the drifting dots. */
            o->flags &= ~OBJ_ALIVE;
            switch (o->step) {
            case 32:
                DOTS_START(0);
                break;
            case 21:
                DOTS_START(1);
                break;
            case 22:
                DOTS_START(2);
                break;
            case 23:
                DOTS_START(3);
                break;
            case 24:
                DOTS_START(4);
                break;
            case 25:
                DOTS_START(5);
                break;
            case 26:
                DOTS_START(6);
                break;
            case 27:
                DOTS_START(7);
                break;
            case 28:
                DOTS_START(8);
                break;
            case 29:
                DOTS_START(9);
                break;
            case 30:
                DOTS_START(10);
                break;
            }
            continue;
        case TYPE_GROUP_TRIGGER:
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            group_objects_appear(o);
            continue;
        case TYPE_SMALL_FORM_INSECT:
            /* The lost hit point starts the insect's recovery (see small_form_insect_heal). */
            if (small_form_object_id == -1)
                continue;
            if (o->hit_points != o->start_hit_points)
                continue;
            sparkle_show_at_object(o);
            o->hit_points--;
            o->speed_x = 0;
            o->speed_y = 0;
            player_toggle_small_form();
            continue;
        case TYPE_EXIT_SIGN:
            player_end_level_move();
            life_from_hundred_given = 0;
            continue;
        case TYPE_CYMBALS:
        case TYPE_CYMBAL_LEADER:
            cymbals_touch_player(o);
            continue;
        case TYPE_FIST_CARRIER:
            fist_carrier_give_fist(o);
            continue;
        case TYPE_TRAIL_FLAME:
        case TYPE_TRAIL_FLAME_2:
            /* The first two branches are the same. Merged they compile differently. */
            timer = player.timer;
            if (timer >= SAFE_FRAMES_TRAIL) {
                player_take_hit(1, o);
                if (player_mode != MODE_DYING)
                    player.timer = SAFE_FRAMES_TRAIL;
            } else if (timer == -1) {
                player_take_hit(1, o);
                if (player_mode != MODE_DYING)
                    player.timer = SAFE_FRAMES_TRAIL;
            } else {
                player_take_hit(0, o);
                player.timer = timer;
            }
            continue;
        case TYPE_START_AGAIN_SIGN:
            /* A timed level ends here, and the Tings taken in it are lost. */
            if (level_has_time_limit != 0) {
                player_counters.ting_count = tings_before_timed_level;
                tings_before_timed_level = 0;
                level_entered_anew = 0;
                level_choose_next(&player);
                continue;
            }
            if (player.state == PLAYER_IN_AIR && player.step == AIR_HIT)
                continue;
            if (player.hit_points == NO_HIT_POINTS_LEFT)
                continue;
            if (player_override != 0)
                continue;
            world_exit_requested = 1;
            checkpoint_restore(&level_start_record);
            if (life_from_hundred_given == 0)
                continue;
            if (--player_counters.lives == -1)
                player_counters.lives = 0;
            life_from_hundred_given = 0;
            continue;
        }
        /* As above, the first and the last branch are the same. */
        timer = player.timer;
        if (timer >= SAFE_FRAMES) {
            player_take_hit(0, o);
            player.timer = timer;
        } else if (timer == -1) {
            player_take_hit(1, o);
            if (player_mode != MODE_DYING && player_mode != MODE_DYING_IN_FLIGHT)
                player.timer = SAFE_FRAMES;
        } else {
            player_take_hit(0, o);
            player.timer = timer;
        }
    }
}

/* The first pass. It ends with the first object that hurts him. */
void player_check_object_hits(void) {
    Object *o;
    Object *fist;
    s16 i;
    s16 hit;

    if (player.own_69) {
        player_sit_dazed();
    } else if (player.timer == -1 && OBJECT_STEP(&player).flags & STEP_VULNERABLE) {
        i = 0;
        for (o = &level_objects.list[active_ids[0]]; i < active_count; i++, o = &level_objects.list[active_ids[i]]) {
            /* The previous object may have ended the level or the fight. */
            if (world_exit_requested || level_change_requested || level_ending || boss_defeated)
                break;
            if (type_flags[o->type].touched_later)
                continue;
            if (!(OBJECT_STEP(o).flags & STEP_TOUCHES))
                continue;
            if (type_flags[o->type].is_taken_by_touch)
                continue;
            hit = object_meets_box(TYPE_PLAYER, player_box_x, player_box_y, player_box_w, player_box_h, o);
            if (o->type == TYPE_FAIRY_DUST && (o->frame > 3 || o->frame == 0))
                hit = -1;
            else if (o->type == TYPE_RIDDEN_MOSKITO && o->hit_points != 0)
                hit = -1;
            if (hit == -1)
                continue;
            switch (o->type) {
            case TYPE_DRUMSTICK:
                /* Works only on the ground, and not while the screen scrolls by itself. */
                if (player_abilities[2] & IS_CHANGED_BY_DRUMSTICK)
                    break;
                if (forced_scroll_x != -1)
                    break;
                if (forced_scroll_y != -1)
                    break;
                if (player.state > PLAYER_WALKING)
                    break;
                player_toggle_drumstick_form();
                break;
            case TYPE_FIST_CARRIER:
                fist_carrier_give_fist(o);
                break;
            case TYPE_SPELL_BREAKER:
                /* Breaks Mr Dark's spells. Setting both FORCED_WALK bits makes this the last level of the walk. */
                if (!(player_abilities[1] & (FORCED_WALK | SIDES_SWAPPED | IS_SMALL)))
                    break;
                sparkle_show_at_object(&player);
                if (player_abilities[1] & FORCED_WALK)
                    player_abilities[1] |= FORCED_WALK;
                if (player_abilities[1] & SIDES_SWAPPED)
                    player_toggle_followers();
                if (player_abilities[1] & IS_SMALL)
                    player_toggle_small_form();
            case TYPE_MIXED_VIKING_SHOT:
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                break;
            case TYPE_PLAYER_ECHO:
            case TYPE_FIST_ECHO:
                if (player_record_full == 1)
                    player.hit_points = 0;
                break;
            case TYPE_BOMB:
            case TYPE_DROPPED_BOMB:
                object_replace_with_burst(o);
                break;
            case TYPE_CYMBALS:
            case TYPE_CYMBAL_LEADER:
                cymbals_touch_player(o);
                break;
            case TYPE_FIST_ABILITY:
                sparkle_show_at_object(o);
                player_abilities[0] |= CAN_SWING;
                o->flags &= ~OBJ_ALIVE;
                break;
            case TYPE_FIST_POWER_UP:
                fist = &level_objects.list[fist_id];
                if (o->step == FIST_POWER_UP_STRONG) {
                    if (!(player_abilities[0] & CAN_THROW_FIST))
                        fist->start_step = FIST_STRONG_1;
                    else
                        switch (fist->start_step) {
                        case FIST_POWER_2:
                            fist->start_step = FIST_STRONG_2;
                            break;
                        case FIST_POWER_1:
                            fist->start_step = FIST_STRONG_1;
                            break;
                        case FIST_POWER_3:
                            fist->start_step = FIST_STRONG_3;
                            break;
                        }
                } else if (o->step == FIST_POWER_UP_NEXT) {
                    if (!(player_abilities[0] & CAN_THROW_FIST))
                        fist->start_step = FIST_POWER_1;
                    else
                        switch (fist->start_step) {
                        case FIST_POWER_1:
                            fist->start_step = FIST_POWER_2;
                            break;
                        case FIST_POWER_2:
                            fist->start_step = FIST_POWER_3;
                            break;
                        case FIST_POWER_3:
                            fist->start_step = FIST_POWER_3;
                            break;
                        case FIST_STRONG_1:
                            fist->start_step = FIST_STRONG_2;
                            break;
                        case FIST_STRONG_2:
                        case FIST_STRONG_3:
                            fist->start_step = FIST_STRONG_3;
                            break;
                        }
                }
                sparkle_show_at_object(o);
                o->flags &= ~OBJ_ALIVE;
                player_abilities[0] |= CAN_THROW_FIST;
                fist->step = fist->start_step;
                player_fist.power = fist->start_step;
                object_play_sound(SOUND_FIST_TAKEN, o->id);
                break;
            case TYPE_HEALTH_ORB:
                sparkle_show_at_object(o);
                player.hit_points += o->hit_points;
                if (player.hit_points > player_counters.max_hit_points)
                    player.hit_points = player_counters.max_hit_points;
                o->flags &= ~OBJ_ALIVE;
                object_play_sound(SOUND_HEALTH_TAKEN, o->id);
                break;
            case TYPE_LIFE_STATUE:
                sparkle_show_at_object(o);
                object_play_sound(SOUND_LIFE_TAKEN, o->id);
                life_gain_object_id = sparkle_allocate_on_screen();
                if (life_gain_object_id == -1)
                    player_add_life();
                o->flags &= ~OBJ_ALIVE;
                object_set_done(o->id);
                break;
            case TYPE_POTION:
                object_play_sound(SOUND_POTION_TAKEN, o->id);
                sparkle_show_at_object(o);
                player_abilities[0] |= CAN_SUPER_HELICOPTER;
                o->flags &= ~OBJ_ALIVE;
                break;
            case TYPE_SEED:
                player_abilities[0] |= CAN_PLANT_SEED;
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                object_play_sound(SOUND_SEED_TAKEN, o->id);
                break;
            case TYPE_FIRE_LINE:
                fire_line_touch_player(o);
                break;
            }
            if (type_flags[o->type].hurts_player && player.timer == -1
                && (player.state != PLAYER_SPECIAL || player.step != MOVE_DIE_SHRINK)
                && !(player_abilities[1] & IS_UNHURT)) {
                player_take_hit(1, o);
                break;
            }
        }
    } else if (player.timer > -1) {
        player.timer--;
    }
    player_touch_objects();
}
