/* Objects in the air: gravity, ceilings and landings. The functions above object_fall are landings of single types. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "enemies.h"
#include "level.h"
#include "mr_sax.h"
#include "mr_stone.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "viking.h"

/* In pixels per frame, or 16 times as much for types with fine_speed_y. */
#define RISE_SPEED_MAX (-8)
#define FALL_SPEED_MAX 6

void water_ball_land(Object *o) {
    object_set_state_and_step(o, STATE_IN_AIR, 3);
    o->speed_y = 0;
    o->speed_x = 0;
}

void hunter_land(Object *o) {
    object_put_on_ground(o);
    if (o->hit_points != o->start_hit_points) {
        object_set_state_and_step(o, STATE_WALKING, OBJECT_STEP(o).flags & STEP_LOW ? 2 : 11);
    } else {
        object_set_state_and_step(o, STATE_WALKING, 0);
        o->flags |= OBJ_SCRIPT_ON;
    }
    object_face_player(o);
    script_go_to_label(o, o->flags & OBJ_FLIP ? LABEL_GO_RIGHT : LABEL_GO_LEFT, 1);
}

/* While link is above 500 an insect rushes or jumps (enemies/insects.c). The landing ends that. */
void insect_land(Object *o) {
    if (o->speed_y > 0) {
        object_put_on_ground(o);
        script_go_to_label(o, 2, 1);
        if (o->link > 500)
            o->link = 0;
    }
}

void clown_land(Object *o) {
    if (o->hit_points != o->start_hit_points) {
        if (o->state == STATE_IN_AIR && o->step == 1) {
            object_set_state_and_step(o, STATE_AT_REST, 2);
            o->speed_x = 0;
            o->flags |= OBJ_SCRIPT_ON;
        }
    } else {
        object_set_state(o, STATE_WALKING);
        object_set_step(o, 0);
        o->flags |= OBJ_SCRIPT_ON;
    }
    o->speed_y = 0;
    if (!(o->flags & OBJ_FLIP))
        script_go_to_label(o, LABEL_GO_LEFT, 1);
    else
        script_go_to_label(o, LABEL_GO_RIGHT, 1);
}

/* Walkers that burst out of the player bounce until they come to rest. */
void walker_land(Object *o) {
    if (player_life_lost && o->step == 1) {
        object_bounce_then_set(o, STATE_WALKING, 0);
        return;
    }
    if (o->step != 0) {
        script_go_to_label(o, 1, 1);
        o->speed_y = 0;
        object_put_on_ground(o);
    }
}

void stone_cap_land(Object *o) {
    if (o->step == 2) {
        script_go_to_label(o, 4, 1);
        object_put_on_ground(o);
    }
}

/* A stone cap that rises along a wall continues its script at label 6 (wall on the right) or 7 (left). A falling one
   turns around. */
void stone_cap_check_wall(Object *o) {
    s32 x;
    s32 left;
    s32 right;
    s32 row;
    u16 tile_left;
    u16 tile_right;

    x = o->x + o->offset_x;
    left = (x - 2) >> 4;
    right = (x + 2) >> 4;
    row = ((o->y + o->offset_y) >> 4) * level_map.w;
    tile_left = ((MapCell *)level_map.map)[left + row].type;
    tile_right = ((MapCell *)level_map.map)[right + row].type;
    if (o->state != STATE_IN_AIR)
        return;
    if (tile_flags[o->tile].is_ground)
        return;
    if ((tile_flags[tile_left].is_wall && !(o->flags & OBJ_FLIP))
        || (tile_flags[tile_right].is_wall && (o->flags & OBJ_FLIP))) {
        if (o->speed_y < 0) {
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, 6, 1);
            else
                script_go_to_label(o, 7, 1);
        } else {
            o->x += o->speed_x / 16;
            script_go_to_label(o, 4, 1);
            OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
        }
    }
}

void walking_thrower_land(Object *o) {
    object_set_state_and_step(o, STATE_WALKING, 0);
    if (o->flags & OBJ_FLIP)
        script_go_to_label(o, 3, 1);
    else
        script_go_to_label(o, 1, 1);
}

void trumpet_land(Object *o) {
    script_go_to_label(o, 8, 1);
    object_put_on_ground(o);
}

void object_land_default(Object *o) {
    object_set_state_and_step(o, o->start_state, o->start_step);
    object_put_on_ground(o);
}

void object_fall(Object *o) {
    s16 x, y, w, h;
    s16 gravity_was_due;

    /* The rules with a period count in object_apply_gravity. */
    if (OBJECT_STEP_BITS(o)->gravity != GRAVITY_BY_PERIOD && OBJECT_STEP_BITS(o)->gravity != GRAVITY_UP_BY_PERIOD) {
        if (++o->counts[0] > 2)
            o->counts[0] = 0;
        if (++o->counts[1] > 3)
            o->counts[1] = 0;
    }
    gravity_was_due = object_apply_gravity(o);

    if (o->type == TYPE_WALKER) {
        if (o->speed_y >= 0 && o->step == 0)
            object_set_step(o, 1);
        if (!player_life_lost && o->speed_y > 2 && o->step == 1) {
            object_set_step(o, 2);
            o->speed_x = 0;
        }
    } else if (o->type == TYPE_STONE_CAP || o->type == TYPE_STONE_CAP_SENT) {
        stone_cap_check_wall(o);
        if (o->state == STATE_IN_AIR) {
            if (o->speed_y > 0) {
                if (o->step != 2)
                    object_set_step(o, 2);
            } else if (o->speed_y < 0) {
                if (tile_flags[CALLED_AS(u8 (*)(), object_find_block_above)(o, 1)].is_wall)
                    o->speed_y = 0;
            }
        }
    } else if (o->type == TYPE_NOTE_BOMB_LIT) {
        if (--o->timer == 0)
            note_bomb_burst(o);
    }

    /* The top of the body, own_5E[0] pixels below y. For an object that carries it is measured from part own_5E[1]. */
    if (type_flags[o->type].stops_under_ceiling && o->speed_y < 0) {
        if (o->flags2 & OBJ2_CARRIES) {
            object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
            x = o->x + o->offset_x;
            y += o->own_5E[0];
        } else {
            x = o->x + o->offset_x;
            y = o->y + o->own_5E[0];
        }
        if (tile_flags[CALLED_AS(s16 (*)(s16, s16), tile_at)(x, y + o->speed_y)].is_block)
            o->speed_y = 0;
    }

    if (type_flags[o->type].reads_ground && tile_flags[o->tile].is_ground) {
        switch (o->type) {
        case TYPE_TRUMPET:
            trumpet_land(o);
            break;
        case TYPE_MIXED_BIRD:
            object_face_player(o);
            object_put_on_ground(o);
            script_go_to_label(o, 3, 1);
            /* The impact throws a standing player into the air. */
            if (player.state != PLAYER_IN_AIR) {
                dust_show_pair(o);
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
                jump_button_phase = 1;
                player_start_jump();
                player.speed_y = -8;
            }
            camera_shake_step = 1;
            break;
        case TYPE_DARK_CREATURE:
            switch (o->own_5E[1]) { /* variant */
            case 7:
                /* It flew until now. */
                o->own_69 = DARK_WALKS;
                object_face_player(o);
                /* fall through */
            case 1:
            case 4:
                object_set_state_and_step(o, STATE_WALKING, 0);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, LABEL_GO_RIGHT, 1);
                else
                    script_go_to_label(o, LABEL_GO_LEFT, 1);
                object_put_on_ground(o);
                o->speed_y = 0;
                break;
            case 2:
                object_set_state_and_step(o, STATE_AT_REST, 0);
                object_put_on_ground(o);
                o->speed_y = 0;
                break;
            }
            break;
        case TYPE_WASHING_MACHINE:
            /* This never stops bouncing. */
            if (o->speed_y > 0) {
                object_put_on_ground(o);
                o->speed_y = -o->speed_y;
            }
            break;
        case TYPE_WATER_BALL:
            water_ball_land(o);
            break;
        case TYPE_MIMIC_INSECT:
        case TYPE_JUMPING_INSECT:
            insect_land(o);
            break;
        case TYPE_STONE_GUARD_WALKING:
            if (o->speed_y >= 0) {
                script_go_to_label(o, 16, 1);
                o->own_69 = 0;
            }
            break;
        case TYPE_DROPPED_BOMB:
            object_play_sound(SOUND_BOMB_LANDS, o->id);
            object_replace_with_burst(o);
            break;
        case TYPE_HUNTER:
        case TYPE_SMALL_HUNTER:
        case TYPE_WARY_HUNTER:
            hunter_land(o);
            break;
        case TYPE_HOT_ROCK_FLYING:
        case TYPE_HOT_ROCK_FALLING:
            if (o->speed_y)
                object_play_sound(SOUND_ROCK_LANDS, o->id);
            object_throw_up_from_ground(o);
            break;
        case TYPE_HOT_ROCK:
            if (o->speed_y)
                object_play_sound(SOUND_ROCK_LANDS, o->id);
            object_bounce_without_brake(o, gravity_was_due, 1);
            break;
        case TYPE_STONE_CAP:
        case TYPE_STONE_CAP_SENT:
            stone_cap_land(o);
            break;
        case TYPE_BOMB:
            object_bounce_with_brake(o, gravity_was_due, 1);
            break;
        /* Fruit bounces own_3C times. speed_y is fixed first, so every bounce is equally high. */
        case TYPE_ORANGE_FRUIT:
            if (o->own_3C) {
                object_play_sound(SOUND_FRUIT_BOUNCES, o->id);
                o->speed_y = 6;
                object_bounce_with_brake(o, 1, 1);
                o->own_3C--;
            }
            break;
        case TYPE_DROPPED_ORANGE_FRUIT:
            if (o->own_3C) {
                object_play_sound(SOUND_FRUIT_BOUNCES, o->id);
                o->speed_y = 7;
                object_bounce_with_brake(o, 1, 1);
                o->own_3C--;
            }
            break;
        case TYPE_DROPPED_RED_FRUIT:
            if (o->own_3C) {
                object_play_sound(SOUND_FRUIT_BOUNCES, o->id);
                o->speed_y = 6;
                object_bounce_without_brake(o, 1, 1);
                o->own_3C--;
            }
            break;
        case TYPE_SPIKED_BALL:
        case TYPE_PLUM:
        case TYPE_SEED:
        case TYPE_DARK_EYE:
        case TYPE_PLUM_FLOATING:
        case TYPE_PLUM_HANGING:
        case TYPE_ROLLING_BALL:
            switch (o->type) {
            case TYPE_PLUM:
            case TYPE_PLUM_FLOATING:
            case TYPE_PLUM_HANGING:
                object_play_sound(SOUND_FRUIT_BOUNCES, o->id);
                break;
            case TYPE_SPIKED_BALL:
            case TYPE_ROLLING_BALL:
                object_play_sound(SOUND_BALL_LANDS, o->id);
                break;
            case TYPE_SEED:
            case TYPE_DARK_EYE:
                object_play_sound(SOUND_NONE, o->id);
                break;
            }
            object_bounce_with_brake(o, gravity_was_due, 0);
            break;
        case TYPE_CAGE:
            object_set_state_and_step(o, STATE_AT_REST, 11);
            o->speed_y = 0;
            break;
        case TYPE_WALKER:
            walker_land(o);
            break;
        case TYPE_CANNON_HELMET_RIDING:
        case TYPE_CANNON_HELMET:
            if (o->step == 2)
                object_set_state_and_step(o, STATE_AT_REST, 7);
            else if (o->speed_y >= 0)
                object_set_state_and_step(o, STATE_AT_REST, 10);
            object_put_on_ground(o);
            o->speed_y = 0;
            o->speed_x = 0;
            break;
        case TYPE_PIRATE:
            object_put_on_ground(o);
            object_set_state_and_step(o, STATE_AT_REST, 5);
            o->speed_y = 0;
            o->speed_x = 0;
            break;
        case TYPE_POTION:
            o->speed_x = 0;
            o->speed_y = 0;
            break;
        case TYPE_NOTE:
        case TYPE_NOTE_BOMB_LIT:
        case TYPE_NOTE_BOMB:
        case TYPE_NOTE_BLUE:
        case TYPE_NOTE_IN_ROW:
            launched_object_land(o);
            break;
        case TYPE_BOULDER:
            boulder_land(o);
            break;
        case TYPE_HAMMER_CLOWN:
        case TYPE_WATER_CLOWN:
            clown_land(o);
            break;
        case TYPE_WALKING_THROWER:
            walking_thrower_land(o);
            break;
        case TYPE_MR_STONE:
            if (o->timer <= 9)
                mr_stone_land(o);
            break;
        case TYPE_MR_STONE_WALKING:
            mr_stone_walking_land(o);
            break;
        case TYPE_MR_STONE_JUMPING:
            mr_stone_jumping_land(o);
            break;
        case TYPE_MR_SAX_CHASING:
            mr_sax_chasing_land(o);
            break;
        case TYPE_MR_SAX:
            mr_sax_land(o);
            break;
        case TYPE_VIKING:
            viking_land(o);
            break;
        case TYPE_KNIFE:
            knife_land(o);
            break;
        case TYPE_PENDULUM_PIECE:
            pendulum_piece_bounce(o);
            break;
        case TYPE_BEETLE:
            if (o->state == STATE_IN_AIR && o->speed_y > 0) {
                object_set_state_and_step(o, STATE_AT_REST, 29);
                o->speed_x = 0;
                o->speed_y = 0;
                OBJECT_FLAGS(o)->flip = player.x > o->x;
            }
            break;
        case TYPE_BULLET:
        case TYPE_BULLET_LOBBED:
        case TYPE_SPRINGY_CLOUD:
        case TYPE_MR_DARK:
        case TYPE_MOSKITO:
        case TYPE_SPRINGY_PLATFORM:
        case TYPE_THROWN_RING:
        case TYPE_DRUM_WITH_EYE:
        case TYPE_DRUM:
        case TYPE_SPACE_MAMA_START:
        case TYPE_SMALL_NOTE:
        case TYPE_STRIPED_FISH:
        case TYPE_NOSED_FISH:
        case TYPE_BOULDER_PIECE:
        case TYPE_TUSKED_FISH:
        case TYPE_MARACA_HANDLE:
        case TYPE_RIDDEN_MOSKITO:
        case TYPE_MR_SKOPS:
        case TYPE_BULLET_WAITING:
        case TYPE_PLAYER_ECHO:
        case TYPE_FIST_ECHO:
        case TYPE_MR_DARK_FIGHT:
        case TYPE_SPACE_MAMA:
        case TYPE_SMALL_ROPE_WEIGHT:
        case TYPE_RED_MOSKITO:
            break;
        default:
            object_land_default(o);
            break;
        }
    }

    if (type_flags[o->type].fine_speed_y) {
        if (o->speed_y > FALL_SPEED_MAX * 16)
            o->speed_y = FALL_SPEED_MAX * 16;
        if (o->speed_y < RISE_SPEED_MAX * 16)
            o->speed_y = RISE_SPEED_MAX * 16;
    } else {
        if (o->speed_y > FALL_SPEED_MAX)
            o->speed_y = FALL_SPEED_MAX;
        if (o->speed_y < RISE_SPEED_MAX)
            o->speed_y = RISE_SPEED_MAX;
    }
}
