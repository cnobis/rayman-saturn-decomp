/* fist_update_flight calls fist_check_hits until the fist has hit something. Its switch has the reaction of every
   object type. The longer ones are in the files of the bosses and enemies. */
#include "common.h"
#include "boss.h"
#include "effects.h"
#include "enemies.h"
#include "friends.h"
#include "game.h"
#include "last_fight.h"
#include "level.h"
#include "moskito.h"
#include "mr_sax.h"
#include "mr_skops.h"
#include "mr_stone.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "space_mama.h"
#include "viking.h"

/* Same bit as STEP_CAN_JUMP. For some types it marks the steps in which the fist does damage. */
#define STEP_OPEN_TO_FIST 128

enum {
    CAGE_IS_OPEN = 8, /* start step of a cage that was opened before */
    CAGE_IS_HIT = 10,
    CAGE_OPENS = 12
};

/* 1 is right */
#define FACED_SIDE(o) ((ObjectFlagsAt *)(o))->flip

#define TURN_TO_FIST(o, fist) \
    if ((fist)->speed_x > 0) \
        (o)->flags &= ~OBJ_FLIP; \
    else if ((fist)->speed_x < 0) \
        (o)->flags |= OBJ_FLIP

void fist_turn_back(void) {
    Object *fist;

    hit_flash_show_at_fist();
    player_fist.hit_something = 1;
    fist = &level_objects.list[fist_id];
    if (player_fist.returning == 0) {
        player_fist.returning = 1;
        player_fist.charge = 0;
        fist->speed_x = 0;
        fist_turn_round(fist, 1);
        fist->anim = OBJECT_STEP(fist).anim;
    }
}

/* A stone man cannot be killed. At 0 all hit points come back and the script starts over. TYPE_STONE_MAN_SPARKING
   throws no rocks. */
void stone_man_take_hit(Object *o) {
    u8 side;

    if (o->state != 0 || o->step != 1)
        object_take_fist_damage(o);
    side = FACED_SIDE(o);
    object_face_player(o);
    script_go_to_label(o, 8, 1);
    if (FACED_SIDE(o) != side) {
        script_go_to_label(o, 1, 1);
        if (o->type == TYPE_STONE_MAN)
            object_throw_rock_or_spark(o, -2, 0);
    }
    if (o->hit_points > 2)
        return;
    if (o->type == TYPE_STONE_MAN)
        object_throw_rock_or_spark(o, -2, 0);
    if (o->hit_points == 0) {
        o->hit_points = o->start_hit_points;
        script_go_to_label(o, 0, 1);
    } else {
        script_go_to_label(o, 1, 1);
        o->anim_change = 2;
    }
}

/* Like the stone man, but the limit is 14 hit points. A hit that makes it turn skips the refill at 0. */
void stone_guard_take_hit(Object *o) {
    u8 side;

    object_take_fist_damage(o);
    o->own_6B = 0;
    side = FACED_SIDE(o);
    object_face_player(o);
    object_play_sound(SOUND_STONE_GUARD_HIT, o->id);
    if (FACED_SIDE(o) != side) {
        stone_guard_throw(o, 0);
        script_go_to_label(o, 1, 1);
    } else if (o->hit_points <= 14) {
        stone_guard_throw(o, 0);
        if (o->hit_points == 0) {
            o->hit_points = o->start_hit_points;
            script_go_to_label(o, 0, 1);
        } else {
            if (o->state != 1)
                script_go_to_label(o, 1, 1);
            o->anim_change = 2;
        }
    }
}

/* The tile test uses only the center of the fist. Only the first active object that is hit takes the damage. */
void fist_check_hits(void) {
    Object *fist;
    Object *o;
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 i;
    s16 hit_points_before;
    s32 value; /* an angle, later a gravity rule */
    s32 hit;   /* index of the part or zone that was hit (-1 for none) */
    u8 tile;
    s32 push;

    tile = TILE_EMPTY;
    fist = &level_objects.list[fist_id];
    object_part_box(fist, 0, &x, &y, &w, &h);
    /* Both branches are the same in the original. */
    if (fist->speed_x > 0)
        tile = tile_at(fist->x + fist->offset_x, fist->y + ((fist->offset_y + fist->own_5E[0]) >> 1));
    else if (fist->speed_x < 0)
        tile = tile_at(fist->x + fist->offset_x, fist->y + ((fist->offset_y + fist->own_5E[0]) >> 1));
    if (tile_flags[tile].is_ground) {
        fist_turn_back();
        fist_drop_carried(fist, 1);
        return;
    }
    for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
         i++, o = &level_objects.list[active_ids[i]]) {
        if (world_exit_requested)
            return;
        if (level_change_requested)
            return;
        if (level_ending)
            return;
        if (boss_defeated)
            return;
        if (!o->layer)
            continue;
        if (!o->hit_points)
            continue;
        if (!(OBJECT_STEP(o).flags & STEP_VULNERABLE))
            continue;
        hit = object_meets_box(TYPE_FIST, x, y, w, h, o);
        if (hit == -1)
            continue;
        hit_points_before = o->hit_points;
        switch (o->type) {
        /* Bosses. hit tells whether the vulnerable part was met. */
        case TYPE_MIXED_STONE_BIRD:
            if (hit == 6 && !player_fist.returning && OBJECT_STEP(o).flags & STEP_OPEN_TO_FIST) {
                player_fist.damage = 1;
                object_take_fist_damage(o);
                if (o->hit_points) {
                    if (o->step == 2)
                        object_set_step(o, 4);
                    else
                        object_set_step(o, 13);
                } else {
                    if (o->step == 2) {
                        level_objects.list[o->own_3E].flags &= ~OBJ_ALIVE;
                        sparkle_show_at_object(&level_objects.list[o->own_3E]);
                    }
                    object_set_step(o, 8);
                    o->own_3C = 1;
                }
            }
            break;
        case TYPE_MIXED_BIRD:
            if (OBJECT_STEP(o).flags & STEP_OPEN_TO_FIST && (hit == 3 || hit == 6)) {
                player_fist.damage = 1;
                object_take_fist_damage(o);
                if (o->hit_points) {
                    script_go_to_label(o, 4, 1);
                } else {
                    script_go_to_label(o, 2, 1);
                    o->own_3C = 1;
                }
            }
            break;
        case TYPE_SPACE_MAMA_START:
        case TYPE_SPACE_MAMA:
            space_mama_take_hit(o, hit);
            break;
        case TYPE_MR_DARK_FIGHT:
            last_fight_take_hit(o);
            break;
        case TYPE_SPIKED_BALL_JUGGLER:
            if (hit == 2)
                spiked_ball_juggler_take_hit(o);
            break;
        case TYPE_VIKING:
            if (hit == 5)
                viking_take_hit(o);
            break;
        case TYPE_MOSKITO:
        case TYPE_RED_MOSKITO:
            moskito_take_hit(o);
            break;
        case TYPE_LIFE_STATUE:
            /* The fist carries it to the player. */
            if (player_abilities[0] & CAN_SWING && player_mode != MODE_DYING)
                fist->link = o->id;
            break;
        case TYPE_SWING_RING:
            if (player_abilities[0] & CAN_SWING && player_mode != MODE_DYING) {
                if (ABS(player.y + player.offset_y - o->y - o->offset_y) <= 249) {
                    player_enter_swing();
                    swing_pivot_id = o->id;
                    /* The angle has 512 units to a turn. */
                    value = object_angle_to_player(o);
                    o->own_3A = value;
                    if (value > 256 || (value == 256 && !(player.flags & OBJ_FLIP)))
                        o->own_3E = -1;
                    else
                        o->own_3E = 1;
                    if (o->state == 0 && o->step == 0)
                        script_go_to_label(o, 0, 1);
                    player_fist.flying = 0;
                    player_fist.returning = 0;
                    fist->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                    fist_drop_carried(fist, 0);
                }
            }
            break;
        case TYPE_WALKING_DRUM:
            if (o->state == 0 && o->step == 2)
                break;
            object_set_state_and_step(o, 1, 1);
            if (!(o->flags & OBJ_FLIP)) {
                o->flags |= OBJ_FLIP;
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
            } else {
                o->flags &= ~OBJ_FLIP;
                script_go_to_label(o, LABEL_GO_LEFT, 1);
            }
            break;
        case TYPE_DARK_CREATURE:
            object_take_fist_damage(o);
            if (o->hit_points)
                break;
            object_set_state_and_step(o, 0, 4);
            o->speed_y = 0;
            if (fist->speed_x < 0)
                o->flags |= OBJ_FLIP;
            else if (fist->speed_x > 0)
                o->flags &= ~OBJ_FLIP;
            else if (fist->flags & OBJ_FLIP)
                o->flags &= ~OBJ_FLIP;
            else
                o->flags |= OBJ_FLIP;
            dark_eye_put_at(o);
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, LABEL_GO_LEFT, 1);
            else
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
            break;
        case TYPE_SPIKED_BALL_ON_CHAIN:
            if (hit == 4 && o->step == 5) {
                if (fist->speed_x < 0)
                    object_set_step(o, 6);
                else if (fist->speed_x > 0)
                    object_set_step(o, 9);
                else if (fist->flags & OBJ_FLIP)
                    object_set_step(o, 9);
                else
                    object_set_step(o, 6);
            }
            break;
        case TYPE_PINK_EYES:
            if (--o->hit_points) {
                object_set_step(o, 5);
                o->timer = 50;
            } else {
                object_set_step(o, 6);
            }
            break;
        case TYPE_CANNON_HELMET_RIDING:
        case TYPE_CANNON_HELMET:
            cannon_helmet_take_hit(o, hit);
            break;
        case TYPE_PIRATE:
            pirate_take_hit(o);
            break;
        case TYPE_CAGE:
            object_take_fist_damage(o);
            if (!o->hit_points) {
                /* The level now starts with the cage open. */
                o->start_state = 0;
                o->start_step = CAGE_IS_OPEN;
                o->start_x = o->x;
                o->start_y = o->y;
                object_set_step(o, CAGE_OPENS);
                o->unk_62 = 7; /* never read */
                seal_show();
                cage_done_count++;
                walker_burst_requested = 5; /* any value but 0 */
                walker_burst_object = o;
                object_set_done(o->id);
            } else
                object_set_step(o, CAGE_IS_HIT);
            break;
        case TYPE_MR_STONE:
            if (hit == 9)
                mr_stone_lose_boulder(o);
            break;
        case TYPE_NOTE:
        case TYPE_NOTE_BOMB_LIT:
        case TYPE_NOTE_BOMB:
        case TYPE_NOTE_BLUE:
        case TYPE_NOTE_IN_ROW:
            launched_object_take_hit(o);
            break;
        case TYPE_STONE_PENDULUM:
            stone_pendulum_take_hit(o, hit);
            break;
        case TYPE_ROOTED_BOULDER:
            if (o->state)
                break;
            if (musician_id < 0)
                break;
            object_play_sound(SOUND_ROOTED_BOULDER_HIT, o->id);
            switch (--o->hit_points) {
            case 3:
                object_set_step(o, 4);
                object_throw_boulder_piece(o, 7);
                object_set_step(&level_objects.list[musician_id], 6);
                break;
            case 2:
                object_set_step(o, 6);
                object_throw_boulder_piece(o, 8);
                break;
            case 1:
                object_set_step(o, 8);
                object_throw_boulder_piece(o, 9);
                break;
            case 0:
                if (level_objects.list[musician_id].step == 6) {
                    object_play_sound(SOUND_ROOTED_BOULDER_HIT, o->id);
                    object_set_step(o, 9);
                    level_objects.list[musician_id].step = 3;
                    level_objects.list[musician_id].start_step = 4;
                    o->start_step = 10;
                }
                break;
            }
            break;
        case TYPE_BREAKING_BOULDER:
            if (o->state)
                break;
            object_take_fist_damage(o);
            if (o->hit_points == 0) {
                object_burst_into_boulder_pieces(o);
                o->flags &= ~OBJ_ACTIVE;
                if (player.link == o->id) {
                    player.link = -1;
                    o->own_40 = 1000;
                    object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_FALL);
                }
                o->flags &= ~OBJ_ALIVE;
            } else {
                object_set_step(o, 1);
                o->frame = 0;
            }
            break;
        case TYPE_SAUCER_LEVER:
            saucer_lever_flip_sign(o);
            break;
        case TYPE_WALKING_THROWER:
            object_take_fist_damage(o);
            if (o->hit_points == 0) {
                object_set_state_and_step(o, 0, 7);
                o->frame = 0;
                o->flags &= ~OBJ_SCRIPT_ON;
                break;
            }
            if (o->state == 0) {
                if (o->step == 2 || o->step == 3 || o->step == 4 || o->step == 5)
                    o->script_depth = -1; /* drops the pending script calls */
            }
            o->own_3C = 0;
            if (level_objects.list[fist_id].speed_x > 0) {
                script_go_to_label(o, 3, 1);
                o->flags |= OBJ_FLIP;
            } else {
                script_go_to_label(o, 1, 1);
                o->flags &= ~OBJ_FLIP;
            }
            script_call_label(o, 6, 1);
            o->frame = 0;
            script_call_label(o, 7, 1);
            break;
        case TYPE_STONE_CAP:
        case TYPE_STONE_CAP_SENT:
            object_take_fist_damage(o);
            if (o->hit_points == 0) {
                object_set_state_and_step(o, 0, 3);
                o->flags &= ~OBJ_SCRIPT_ON;
                break;
            }
            script_go_to_label(o, 5, 1);
            o->counts[1] = 7;
            o->anim_change = 2;
            TURN_TO_FIST(o, fist);
            break;
        case TYPE_HOT_ROCK:
        case TYPE_HOT_ROCK_FLYING:
        case TYPE_HOT_ROCK_FALLING:
            object_set_step(o, 1);
            object_break_apart(o);
            break;
        case TYPE_STONE_MAN:
        case TYPE_STONE_MAN_SPARKING:
            stone_man_take_hit(o);
            break;
        case TYPE_STONE_GUARD:
        case TYPE_STONE_GUARD_WALKING:
            stone_guard_take_hit(o);
            break;
        case TYPE_LIFT:
            if (hit == o->hit_test) {
                if (fist->speed_x > 0)
                    object_set_step(o, 25);
                else if (fist->speed_x < 0)
                    object_set_step(o, 26);
            }
            break;
        case TYPE_SPIKED_BALL:
        case TYPE_PLUM:
        case TYPE_PLUM_FLOATING:
        case TYPE_PLUM_HANGING:
        case TYPE_ROLLING_BALL:
            switch (o->type) {
            case TYPE_PLUM_FLOATING:
            case TYPE_PLUM_HANGING:
            case TYPE_PLUM:
                object_play_sound(SOUND_PLUM_HIT, o->id);
                break;
            case TYPE_SPIKED_BALL:
            case TYPE_ROLLING_BALL:
                object_play_sound(SOUND_BALL_HIT, o->id);
                break;
            }
            /* The two extra points of a strong fist do not count here. For a power that is not listed push is
               uninitialized. */
            switch (player_fist.power) {
            case FIST_POWER_1:
            case FIST_POWER_2:
            case FIST_POWER_3:
                push = player_fist.damage;
                break;
            case FIST_STRONG_1:
            case FIST_STRONG_2:
            case FIST_STRONG_3:
                push = player_fist.damage - 2;
                break;
            }
            push = push * 5 + 10;
            if (fist->speed_x < 0)
                push = -push;
            object_thrown_by_fist(o, push);
            break;
        case TYPE_TARAYZAN:
            object_set_state_and_step(o, 0, 1);
            o->command = COMMAND_GO_LEFT;
            break;
        case TYPE_STALK_CREATURE:
            if (hit == 0) {
                player_fist.damage = 1;
                object_take_fist_damage(o);
                if (o->hit_points == 0)
                    script_go_to_label(o, 4, 1);
                else
                    script_go_to_label(o, 3, 1);
            } else {
                script_go_to_label(o, 2, 1);
            }
            break;
        case TYPE_BANDIT:
        case TYPE_BANDIT_LOBBING:
            if (!(OBJECT_STEP(o).flags & STEP_OPEN_TO_FIST))
                break;
        case TYPE_LEAPING_FISH:
            object_take_fist_damage(o);
            if (o->hit_points) {
                o->speed_x = 0;
                o->speed_y = 0;
                object_set_state_and_step(o, 0, 1);
            } else {
                object_set_state_and_step(o, 0, 3);
            }
            if (o->type == TYPE_LEAPING_FISH)
                leaping_fish_remove_companions(o);
            if (!(o->flags & OBJ_FLIP))
                o->command = COMMAND_GO_LEFT;
            else
                o->command = COMMAND_GO_RIGHT;
            break;
        case TYPE_SMALL_HUNTER:
        case TYPE_WARY_HUNTER:
            /* hit is never 255, so the step alone counts. */
            if (hit != 255 && !(OBJECT_STEP(o).flags & STEP_OPEN_TO_FIST))
                break;
            object_take_fist_damage(o);
            if (o->hit_points == 0) {
                object_set_state_and_step(o, 0, 3);
                script_go_to_label(o, 2, 1);
                o->y -= 2;
                o->flags &= ~OBJ_SCRIPT_ON;
                break;
            }
            /* A fist flying back at 1 pixel per frame matches neither test. */
            if (fist->flags & OBJ_FLIP) {
                if (fist->speed_x > -1)
                    script_go_to_label(o, LABEL_GO_RIGHT, 1);
                else if (fist->speed_x < -1)
                    script_go_to_label(o, LABEL_GO_LEFT, 1);
            } else {
                if (fist->speed_x > 1)
                    script_go_to_label(o, LABEL_GO_RIGHT, 1);
                else if (fist->speed_x < 1)
                    script_go_to_label(o, LABEL_GO_LEFT, 1);
            }
            o->y -= 2;
            o->speed_x = 0;
            o->speed_y = -4;
            object_set_state_and_step(o, 2, 2);
            object_play_sound(SOUND_HUNTER_HIT, o->id);
            break;
        case TYPE_HUNTER:
            object_take_fist_damage(o);
            if (fist->speed_x > 0)
                script_go_to_label(o, LABEL_GO_RIGHT, 1);
            else if (fist->speed_x < 0)
                script_go_to_label(o, LABEL_GO_LEFT, 1);
            o->y -= 2;
            o->speed_x = 0;
            if (o->hit_points) {
                o->speed_y = -4;
                object_set_state_and_step(o, 2, OBJECT_STEP(o).flags & STEP_LOW ? 10 : 2);
                object_play_sound(SOUND_HUNTER_HIT, o->id);
            } else {
                o->speed_y = -8;
                object_set_state_and_step(o, 0, OBJECT_STEP(o).flags & STEP_LOW ? 6 : 3);
            }
            break;
        case TYPE_TRUMPET:
            object_take_fist_damage(o);
            TURN_TO_FIST(o, fist);
            if (o->hit_points == 0) {
                object_set_state_and_step(o, 0, 1);
                o->flags &= ~OBJ_SCRIPT_ON;
                o->command = COMMAND_WAIT;
            } else {
                o->y -= 2;
                script_go_to_label(o, 4, 1);
            }
            break;
        case TYPE_HAMMER_CLOWN:
        case TYPE_WATER_CLOWN:
            object_take_fist_damage(o);
            TURN_TO_FIST(o, fist);
            if (o->hit_points) {
                o->y -= 2;
                script_go_to_label(o, 4, 1);
            } else {
                object_set_state_and_step(o, 0, 3);
                o->flags &= ~OBJ_SCRIPT_ON;
                o->command = COMMAND_GO_LEFT;
            }
            break;
        case TYPE_BOMB_FLYER_HOVERING:
        case TYPE_BOMB_FLYER:
        case TYPE_DIVING_FLYER:
            object_take_fist_damage(o);
            TURN_TO_FIST(o, fist);
            if (o->hit_points) {
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, 5, 1);
                else
                    script_go_to_label(o, 6, 1);
            } else {
                object_set_state_and_step(o, 0, 2);
                o->flags &= ~OBJ_SCRIPT_ON;
            }
            break;
        case TYPE_JUMPING_INSECT:
            if (hit == 1) {
                TURN_TO_FIST(o, fist);
            }
        case TYPE_MIMIC_INSECT:
            if (hit == 1) {
                object_take_fist_damage(o);
                if (o->hit_points) {
                    script_go_to_label(o, 4, 1);
                } else {
                    object_set_state_and_step(o, 0, 3);
                    o->flags &= ~OBJ_SCRIPT_ON;
                }
            }
            break;
        case TYPE_MR_SKOPS:
            mr_skops_take_hit(o);
            break;
        case TYPE_PAN_FLYER:
        case TYPE_PAN_FLYER_RIGHT:
        case TYPE_PAN_FLYER_FAST:
        case TYPE_PAN_FLYER_FAST_RIGHT:
            pan_flyer_take_hit(o);
            break;
        case TYPE_MIXED_VIKING:
        case TYPE_MIXED_VIKING_2:
            mixed_viking_take_hit(o);
            break;
        case TYPE_BEETLE:
            beetle_take_hit(o);
            break;
        case TYPE_JOE_PLUG:
            if (fist->screen_x + 30 > o->screen_x && o->state == 0 && o->step == 0) {
                script_go_to_label(o, 2, 1);
                o->start_step = 2;
                joe_plug_was_hit = 1;
                progress_flags[1] |= JOE_PLUG_IN;
            }
            break;
        case TYPE_TUSKED_FISH:
            if (o->state == 2 && o->step == 18)
                break;
            script_go_to_label(o, 12, 1);
            o->speed_x = 0;
            o->speed_y = 0;
            o->hit_points = 0;
            break;
        case TYPE_HIT_POINT_SIGN:
            if (o->hit_points == 2 || o->hit_points == 4)
                o->hit_points--;
            break;
        }
        fist_turn_back();
        o->counts[0] = 0;
        /* counts[1] is the period of these two rules and must stay. */
        value = OBJECT_STEP(o).timing & 15;
        if (value != GRAVITY_BY_PERIOD && value != GRAVITY_UP_BY_PERIOD)
            o->counts[1] = 0;
        if (o->hit_points == hit_points_before && type_flags[o->type].sounds_unhurt)
            object_play_sound(SOUND_FIST_WITHOUT_EFFECT, o->id);
        return;
    }
}

/* Never called. Without a hit the result is uninitialized. */
s16 object_first_part_met(s16 x, s16 y, s16 w, s16 h, Object *o) {
    s16 part_x;
    s16 part_w;
    s16 found;
    s16 part_y;
    s16 part_h;
    s16 i;

    for (i = 0; i < PART_COUNT(&o->anims[o->anim]); i++) {
        object_part_box(o, i, &part_x, &part_y, &part_w, &part_h);
        if (boxes_meet(x, y, w, h, part_x, part_y, part_w, part_h) != 0) {
            found = i;
            break;
        }
    }
    return found;
}
