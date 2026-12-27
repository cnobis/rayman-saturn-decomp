/* Throwing by the bandits, the stone men, the stone guards and the walking thrower. The projectiles are idle objects of
   the level (as in attacks.c). own_3E is set after a throw and prevents a second one in the same step. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

/* Steps of a bandit */
enum {
    BANDIT_DRAW = 2,
    BANDIT_FIRE = 11
};

#define BULLET_FLY 2           /* in STATE_IN_AIR */

/* Script labels of a bullet */
enum {
    BULLET_LABEL_LEFT = 1,
    BULLET_LABEL_RIGHT = 3
};

/* Steps of the walking thrower */
enum {
    THROWER_THROW = 3,
    THROWN_SHOT_FLY = 9 /* for the shot */
};

/* Script labels at the end of a step */
enum {
    LABEL_PLAYER_NEAR = 7,
    LABEL_PLAYER_GONE = 8, /* stone men */
    LABEL_GUARD_PLAYER_GONE = 12
};

/* how in stone_guard_throw. stone_guard_take_hit passes a plain 0. */
enum {
    THROW_WHEN_HIT,            /* knocked out of its hands (up and behind it) */
    THROW_DOWN,
    THROW_AT_PLAYER            /* or at the spot where he jumped off */
};

#define ROCK_LIFE 200          /* in own_6B (units of three frames) */

/* Both types of bullet fly in the same step, so its entry in the step table is rewritten for each bullet before the
   update. */
void bullet_set_step_speeds(Object *o) {
    Step *step = &OBJECT_STEP(o);

    if (o->type == TYPE_BULLET_LOBBED) {
        step->speed_left = -1;
        step->speed_right = 1;
        step->timing = (step->timing & 0xF0) | GRAVITY_BY_PERIOD;
    } else if (o->type == TYPE_BULLET) {
        step->speed_left = -2;
        step->speed_right = 2;
        step->timing &= 0xF0;
    }
}

/* Each rock throws one piece per direction. *done is set once it has. */
void rock_piece_place(Object *rock, Object *o, u8 *done) {
    if (*done)
        return;
    o->x = rock->x + rock->offset_x - o->offset_x;
    o->y = rock->y + rock->offset_y - o->offset_y;
    switch (o->step) {
    case PIECE_UP_LEFT:
        o->x -= o->offset_x / 2 - o->offset_x;
        o->y -= o->offset_y / 3 + o->offset_y;
        break;
    case PIECE_UP_RIGHT:
        o->x += o->offset_x / 2 - o->offset_x;
        o->y -= o->offset_y / 3 + o->offset_y;
        break;
    case PIECE_LEFT:
        o->x -= o->offset_x / 2 - o->offset_x;
        o->y -= o->offset_y;
        break;
    case PIECE_RIGHT:
        o->x += o->offset_x / 2 - o->offset_x;
        o->y -= o->offset_y;
        break;
    case PIECE_DOWN_LEFT:
        o->x -= o->offset_x / 2 - o->offset_x;
        o->y += o->offset_y / 3 - o->offset_y;
        break;
    case PIECE_DOWN_RIGHT:
        o->x += o->offset_x / 2 - o->offset_x;
        o->y += o->offset_y / 3 - o->offset_y;
        break;
    }
    object_update_screen_pos(o);
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->flags2 &= ~OBJ2_SPLASHED;
    *done = 1;
}

/* The pieces fly back the way the rock came: up, horizontal and down. */
void object_throw_rock_pieces(Object *o) {
    u8 done[3];
    u8 step_up;
    u8 step_horizontal;
    u8 step_down;
    u8 to_right;
    s16 count;
    s16 i;
    Object *piece;

    done[2] = 0;
    done[1] = 0;
    done[0] = 0;
    to_right = 0;
    if (o->speed_x > 0)
        to_right = 1;
    switch (to_right) {
    case 0:
        step_up = PIECE_UP_RIGHT;
        step_horizontal = PIECE_RIGHT;
        step_down = PIECE_DOWN_RIGHT;
        break;
    case 1:
        step_up = PIECE_UP_LEFT;
        step_horizontal = PIECE_LEFT;
        step_down = PIECE_DOWN_LEFT;
        break;
    }
    piece = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; piece++, i++) {
        if (piece->type == TYPE_ROCK_PIECE && !(piece->flags & OBJ_ACTIVE)) {
            if (piece->step == step_up)
                rock_piece_place(o, piece, &done[0]);
            else if (piece->step == step_horizontal)
                rock_piece_place(o, piece, &done[1]);
            else if (piece->step == step_down)
                rock_piece_place(o, piece, &done[2]);
        }
    }
}

/* An aimed rock scatters pieces to both sides. TYPE_HOT_ROCK becomes available for the next throw, all others are
   parked far below the screen. */
void object_break_apart(Object *o) {
    sound_play(SOUND_ROCK_BREAKS);
    if (!(o->flags & OBJ_ACTIVE))
        return;
    if (o->state == STATE_IN_AIR && o->step == ROCK_AIMED) {
        o->x += 20;
        o->speed_x = -1;
        object_throw_rock_pieces(o);
        o->x -= 20;
        o->speed_x = 1;
        object_throw_rock_pieces(o);
        o->x += 10;
    } else
        object_throw_rock_pieces(o);
    o->flags &= ~OBJ_ACTIVE;
    if (o->type == TYPE_HOT_ROCK)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    else
        o->y = camera_y + 484;
    object_show_burst(o);
}

void bandit_throw(Object *o) {
    Object *bullet;
    s16 i;
    s16 count;

    if (o->state == STATE_AT_REST && o->step == BANDIT_FIRE) {
        if (o->own_3E == 0) {
            bullet = level_objects.list;
            for (i = 0, count = level_objects.count; i < count; bullet++, i++) {
                if ((bullet->type == TYPE_BULLET || bullet->type == TYPE_BULLET_LOBBED)
                    && !(bullet->flags & OBJ_ACTIVE)) {
                    OBJECT_FLAGS(bullet)->flip = OBJECT_FLAGS(o)->flip;
                    bullet->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                    object_set_state_and_step(bullet, STATE_IN_AIR, BULLET_FLY);
                    bullet->frame = 0;
                    bullet->anim = bullet->states[STATE_IN_AIR][BULLET_FLY].anim;
                    bullet->x = o->x + o->offset_x - bullet->offset_x + (bullet->flags & OBJ_FLIP ? 64 : -64);
                    bullet->y = o->y;
                    bullet->start_x = bullet->x;
                    bullet->start_y = bullet->y;
                    object_update_screen_pos(bullet);
                    object_play_sound(SOUND_BANDIT_FIRES, bullet->id);
                    if (bullet->flags & OBJ_FLIP)
                        script_go_to_label(bullet, BULLET_LABEL_RIGHT, 1);
                    else
                        script_go_to_label(bullet, BULLET_LABEL_LEFT, 1);
                    if (o->type == TYPE_BANDIT_LOBBING) {
                        /* i is reused for the rise of the arc (1 pixel per frame for every 32 pixels of distance). */
                        i = ABS(o->x - player.x) >> 5;
                        bullet->type = TYPE_BULLET_LOBBED;
                        bullet->speed_y = (player.y - o->y) * 2 / ABS(o->x - player.x) - i;
                        bullet->counts[1] = 10;
                    } else {
                        bullet->type = TYPE_BULLET;
                        bullet->speed_y = 0;
                    }
                    object_update_screen_pos(bullet);
                    break;
                }
            }
            o->own_3E = 1;
        }
    } else if (o->state == STATE_AT_REST && o->step == BANDIT_DRAW)
        o->own_3E = 0;
}

/* TYPE_STONE_MAN throws the rock he holds, the other type sends a spark along the ground. same_way is 0 if the fist
   hit him and the projectile flies off behind his back. */
void object_throw_rock_or_spark(Object *o, s16 speed_y, u8 same_way) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 i;
    s16 count;
    s16 part;
    Object *thrown;

    if (o->type == TYPE_STONE_MAN) {
        for (i = 0, thrown = level_objects.list, count = level_objects.count; i < count; thrown++, i++) {
            thrown->own_6B = ROCK_LIFE; /* bug: hits every object of any type that the search passes */
            if (thrown->type == TYPE_HOT_ROCK && !(thrown->flags & OBJ_ACTIVE)) {
                if (same_way)
                    OBJECT_FLAGS(thrown)->flip = OBJECT_FLAGS(o)->flip;
                else
                    OBJECT_FLAGS(thrown)->flip = !OBJECT_FLAGS(o)->flip;
                thrown->speed_y = speed_y;
                if (!(thrown->flags & OBJ_FLIP))
                    thrown->speed_x = OBJECT_STEP(thrown).speed_left;
                else
                    thrown->speed_x = OBJECT_STEP(thrown).speed_right;
                /* The part of the drawing that shows the rock in this frame */
                if (o->frame >= 53 && o->frame <= 122)
                    part = 3;
                else if (o->frame >= 123 && o->frame <= 144)
                    part = 0;
                else
                    part = -1;
                if (part == -1)
                    return;
                object_part_box(o, part, &x, &y, &w, &h);
                thrown->x = x - thrown->offset_x + (w >> 1);
                thrown->y = y - thrown->own_5E[0];
                thrown->start_x = thrown->x;
                thrown->start_y = thrown->y;
                object_set_state_and_step(thrown, STATE_IN_AIR, ROCK_TOSSED);
                object_speed_from_step(thrown);
                object_update_screen_pos(thrown);
                thrown->counts[0] = 0;
                thrown->counts[1] = 7;
                thrown->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                thrown->flags2 &= ~OBJ2_SPLASHED;
                return;
            }
        }
    } else {
        for (i = 0, thrown = level_objects.list, count = level_objects.count; i < count; thrown++, i++) {
            if (thrown->type == TYPE_SPARK_SHOT && !(thrown->flags & OBJ_ACTIVE)) {
                object_play_sound(SOUND_SPARK_SHOT, thrown->id);
                if (same_way)
                    OBJECT_FLAGS(thrown)->flip = OBJECT_FLAGS(o)->flip;
                else
                    OBJECT_FLAGS(thrown)->flip = !OBJECT_FLAGS(o)->flip;
                thrown->speed_y = speed_y;
                if (!(thrown->flags & OBJ_FLIP))
                    thrown->speed_x = OBJECT_STEP(thrown).speed_left;
                else
                    thrown->speed_x = OBJECT_STEP(thrown).speed_right;
                object_part_box(o, 7, &x, &y, &w, &h);
                thrown->x = x + w - thrown->offset_x;
                thrown->y = y - 6;
                thrown->start_x = thrown->x;
                thrown->start_y = thrown->y;
                script_go_to_label(thrown, OBJECT_FLAGS(thrown)->flip, 1);
                object_update_screen_pos(thrown);
                thrown->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                return;
            }
        }
    }
}

void stone_man_update(Object *o) {
    stone_man_walk(o);
    if (o->state == STATE_AT_REST) {
        if (o->step != STONE_THROW_OVERHEAD || o->frame <= 143)
            o->own_3E = 0;
        if (o->step == STONE_NOTICE || o->step == STONE_THROW_OVERHEAD) {
            if (OBJECT_ANIM_ENDS(o)) {
                if (o->noticed)
                    script_go_to_label(o, LABEL_PLAYER_NEAR, 1);
                else
                    script_go_to_label(o, LABEL_PLAYER_GONE, 1);
            }
        }
        if (o->step == STONE_THROW_OVERHEAD && o->own_3E == 0 && o->frame == 144
            && frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
            object_throw_rock_or_spark(o, -2, 1);
            o->own_3E = 1;
        }
    } else
        o->own_3E = 0;
}

void stone_man_sparking_update(Object *o) {
    u8 pace;

    stone_man_walk(o);
    if (o->state == STATE_AT_REST) {
        if (o->step != STONE_SEND_SPARK)
            o->own_3E = 0;
        if (o->step == STONE_NOTICE || o->step == STONE_SEND_SPARK) {
            if (OBJECT_ANIM_ENDS(o)) {
                if (o->noticed)
                    script_go_to_label(o, LABEL_PLAYER_NEAR, 1);
                else
                    script_go_to_label(o, LABEL_PLAYER_GONE, 1);
            }
        }
        if (o->step == STONE_SEND_SPARK && o->own_3E == 0) {
            /* The last game frame before the animation first advances */
            pace = OBJECT_STEP(o).timing >> 4;
            if (frame_divider[pace] == pace - 1) {
                object_throw_rock_or_spark(o, 0, 1);
                o->own_3E = 1;
            }
        }
    } else
        o->own_3E = 0;
}

/* Nothing happens unless the guard has a rock in its hands (part 3) in this frame. A guard that loses its rock to the
   fist gets all but one point of the damage back. */
void stone_guard_throw(Object *guard, s16 how) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 vx;
    s16 vy;
    Object *o;
    s16 count;
    s16 i;
    s16 part;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type != TYPE_HOT_ROCK || o->flags & OBJ_ACTIVE)
            continue;
        o->own_6B = ROCK_LIFE;
        if (how != THROW_WHEN_HIT)
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(guard)->flip;
        else
            OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(guard)->flip;
        part = -1;
        if (guard->state == STATE_AT_REST && guard->step == STONE_LET_ROLL) {
            if (guard->frame >= 52 && guard->frame <= 101)
                part = 3;
        } else if (guard->state == STATE_AT_REST && guard->step == STONE_THROW_AIMED) {
            if (guard->frame >= 16 && guard->frame <= 55)
                part = 3;
        }
        if (part == -1)
            return;
        object_part_box(guard, part, &x, &y, &w, &h);
        switch (how) {
        case THROW_WHEN_HIT:
            vy = -2;
            guard->hit_points += player_fist.damage - 1;
            break;
        case THROW_DOWN:
            vy = 1;
            break;
        case THROW_AT_PLAYER:
            /* Target for object_aim_at_saved_position */
            if (player.state == PLAYER_IN_AIR) {
                o->own_3A = player_takeoff_x;
                o->own_38 = player_takeoff_y;
            } else {
                o->own_3A = player.x;
                o->own_38 = player.y;
            }
            break;
        }
        o->x = x - o->offset_x + (w >> 1);
        o->y = y - o->own_5E[0];
        o->start_x = o->x;
        o->start_y = o->y;
        if (how != THROW_AT_PLAYER) {
            if (!(o->flags & OBJ_FLIP))
                vx = OBJECT_STEP(o).speed_left;
            else
                vx = OBJECT_STEP(o).speed_right;
            object_speed_from_step(o);
            object_set_step(o, ROCK_FALLS);
        } else {
            object_set_step(o, ROCK_AIMED);
            object_aim_at_saved_position(o, &vx, &vy, 30, 3);
        }
        o->speed_x = vx;
        o->speed_y = vy;
        object_update_screen_pos(o);
        o->counts[0] = 0;
        o->counts[1] = 7;
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->flags2 &= ~OBJ2_SPLASHED;
        return;
    }
}

void stone_guard_update_standing(Object *o) {
    if (o->state == STATE_AT_REST) {
        if (!(o->step == STONE_LET_ROLL && o->frame > 100) && !(o->step == STONE_THROW_AIMED && o->frame > 54))
            o->own_3E = 0;
        if (o->step == STONE_STAND || o->step == STONE_STAND_SIDEWAYS || o->step == STONE_IDLE) {
            if (o->frame == 0) {
                if (o->noticed > 1)
                    script_go_to_label(o, LABEL_PLAYER_NEAR, 1);
                else
                    script_go_to_label(o, LABEL_GUARD_PLAYER_GONE, 1);
            }
        }
        if (o->step == STONE_LET_ROLL) {
            if (o->own_3E == 0 && o->frame == 101 && frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
                stone_guard_throw(o, THROW_DOWN);
                o->own_3E = 1;
            }
        } else if (o->step == STONE_THROW_AIMED) {
            if (o->own_3E == 0 && o->frame == 55 && frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
                stone_guard_throw(o, THROW_AT_PLAYER);
                o->own_3E = 1;
            }
        }
    } else
        o->own_3E = 0;
}

/* OBJ_FLIP is reversed for this shot. It is set while the shot flies left. */
void walking_thrower_throw(Object *thrower) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *o;
    s16 count;
    s16 i;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_THROWN_SHOT && !(o->flags & OBJ_ACTIVE)) {
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(thrower)->flip;
            o->speed_y = 0;
            if (o->flags & OBJ_FLIP)
                o->speed_x = -3;
            else
                o->speed_x = 3;
            object_part_box(thrower, 3, &x, &y, &w, &h);
            o->x = x + (w >> 1) - o->offset_x;
            o->y = y + (h >> 1) - o->offset_y;
            o->start_x = o->x;
            o->start_y = o->y;
            o->layer = 4;
            o->state = STATE_AT_REST;
            o->step = THROWN_SHOT_FLY;
            script_go_to_label(o, OBJECT_FLAGS(o)->flip, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->flags2 &= ~OBJ2_SPLASHED;
            o->frame = 9;
            return;
        }
    }
}

void walking_thrower_update(Object *o) {
    walking_thrower_walk(o);
    if (o->state == STATE_AT_REST && o->step == THROWER_THROW && o->own_3E == 0) {
        walking_thrower_throw(o);
        o->own_3E = 1;
    }
}
