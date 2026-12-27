/* The mimic insect mirrors the player. It stands, walks and jumps when he does, moving in the opposite direction, and
   strikes when he is close. link counts the frames he has been near. At RUSH_AT it rushes at him through the air and
   comes back.

   The jumping insect patrols the ground and jumps at turn marks. Its link is nonzero while a jump is due or in
   progress. */
#include "common.h"
#include "camera.h"
#include "enemies.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "script.h"

#define INSECT_KNOCKED_BACK 2 /* in STATE_WALKING */

/* Steps in STATE_IN_AIR */
enum {
    INSECT_FLY = 0,
    INSECT_TAKE_OFF = 1,
    INSECT_HIT_IN_AIR = 2,
    INSECT_RUSH_BEGINS = 3,
    INSECT_RUSH = 4
};

/* Script labels */
enum {
    LABEL_JUMP = 1,
    LABEL_TURN = 3,
    LABEL_STOPPED = 7
};

#define RUSH_AT 500          /* in link, higher values while the rush is in progress */
#define JUMP_AT_MARK 502     /* in link of the jumping insect */
#define FULL_RANGE 140       /* in own_69 (pixels) */
#define TOP_SPEED 4

u8 insect_jump(Object *o);
u8 insect_dx_is_behind(Object *o, s16 dx);

/* Dodges vertically. It is 2 pixels per frame faster within 30 pixels of the fist's height and 1 faster within 48. It
   moves away from a fist that approaches or flies level, and in behind one that is moving off. *dx is the horizontal
   distance to the fist. */
void mimic_insect_avoid_fist(Object *o, s16 *dx) {
    Object *fist;
    s16 x;
    s16 y;
    s16 dy;

    fist = &level_objects.list[fist_id];
    if (!(fist->flags & OBJ_ACTIVE)) {
        x = player.x + player.offset_x;
        y = player.y + ((player.offset_y + player.own_5E[0]) >> 1) - 10;
        fist->speed_x = 0;
        fist->speed_y = 0;
    } else {
        x = fist->x + fist->offset_x;
        y = fist->y + ((fist->offset_y + fist->own_5E[0]) >> 1) - 3;
    }
    dy = o->y + ((o->own_5E[0] + o->offset_y) >> 1) - y;
    *dx = x - o->x - o->offset_x;
    if (dy < 0) {
        if (fist->speed_y > 0) {
            if (dy > -30)
                o->speed_y += 2;
            else if (dy > -48)
                o->speed_y += 1;
        } else if (dy > -30)
            o->speed_y -= 2;
        else if (dy > -48)
            o->speed_y -= 1;
    } else if (fist->speed_y >= 0) {
        if (dy < 30)
            o->speed_y += 2;
        else if (dy < 48)
            o->speed_y += 1;
    } else if (dy < 30)
        o->speed_y -= 2;
    else if (dy < 48)
        o->speed_y -= 1;
}

/* Takes several frames. Returns 1 once the insect is airborne. */
u8 insect_jump(Object *o) {
    u8 in_air = 0;

    if (o->state != STATE_IN_AIR) {
        if (OBJECT_STEP(o).flags & MAY_JUMP)
            script_go_to_label(o, LABEL_JUMP, 1);
    } else if (o->step == INSECT_TAKE_OFF && o->frame == 0) {
        o->speed_y = -5;
        o->counts[0] = 0;
        o->counts[1] = 0;
        o->y -= 14;
    } else
        in_air = 1;
    return in_air;
}

u8 insect_dx_is_behind(Object *o, s16 dx) {
    s32 behind = 0;
    u8 flip = o->flags & OBJ_FLIP;

    if ((!flip && dx > 0) || (flip && dx < 0))
        behind = 1;
    return behind;
}

/* dx is the distance to the player. If he is behind the insect, it leaps backward to his side. Otherwise it mirrors
   his speed. While it faces start_x that speed is doubled, and it never retreats from there. */
void mimic_insect_copy_speed(Object *o, s16 dx) {
    if (o->state == STATE_WALKING || o->state == STATE_IN_AIR) {
        if (insect_dx_is_behind(o, dx)) {
            if (o->state == STATE_IN_AIR && o->speed_y < -2 && o->step != INSECT_FLY)
                o->speed_y++;
            else
                insect_jump(o);
            o->speed_x = !(o->flags & OBJ_FLIP) ? TOP_SPEED : -TOP_SPEED;
        } else {
            o->speed_x = -player.speed_x;
            if (o->x < o->start_x && o->flags & OBJ_FLIP) {
                if (o->speed_x < 0)
                    o->speed_x = 0;
                else
                    o->speed_x *= 2;
            } else if (o->x > o->start_x && !(o->flags & OBJ_FLIP)) {
                if (o->speed_x > 0)
                    o->speed_x = 0;
                else
                    o->speed_x *= 2;
            }
        }
        /* Walking backward reverses the animation. This changes the step table. */
        if (o->state == STATE_WALKING)
            OBJECT_STEP_BITS(o)->backward
                = (!(o->flags & OBJ_FLIP) && o->speed_x > 0) || (o->flags & OBJ_FLIP && o->speed_x < 0);
        if (o->speed_x > TOP_SPEED)
            o->speed_x = TOP_SPEED;
        else if (o->speed_x < -TOP_SPEED)
            o->speed_x = -TOP_SPEED;
    } else
        object_speed_from_step(o);
}

/* A jump, a pause in the air (INSECT_RUSH_BEGINS), a flight at the player's height, and the return to the x saved in
   own_3A. own_69 is the range, cut to the player's distance if he is closer. An insect that is lying low puts the rush
   off by 50 frames. */
void mimic_insect_rush(Object *o) {
    s16 out;        /* distance from own_3A */
    s16 player_out; /* the player's distance from own_3A */
    s16 below;      /* how far its feet are below his */

    if (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW) {
        if (o->link > 50)
            o->link -= 50;
        return;
    }
    if (!insect_jump(o))
        return;
    if (o->step != INSECT_TAKE_OFF && o->link == RUSH_AT) {
        o->own_69 = FULL_RANGE;
        o->own_3A = o->x;
        o->link++;
        o->speed_y = 0;
        object_set_step(o, INSECT_RUSH_BEGINS);
        return;
    }
    if (o->step == INSECT_RUSH_BEGINS) {
        if (o->counts[1] == 0)
            return;
        if (o->speed_y >= 0)
            o->speed_y--;
        return;
    }
    if (o->step != INSECT_RUSH)
        return;
    out = ABS(o->x - o->own_3A);
    player_out = ABS(player.x + player.offset_x - o->own_3A - o->offset_x - 10);
    if (out > o->own_69 || (out > player_out && o->own_69 == FULL_RANGE)) {
        /* Turning around, by 1 per frame at most, while it rises */
        if (o->own_69 == FULL_RANGE && player_out <= FULL_RANGE - 1)
            o->own_69 = player_out;
        if (o->counts[1] == 1) {
            if (!(o->flags & OBJ_FLIP))
                o->speed_x++;
            else
                o->speed_x--;
        }
        if (o->counts[0] == 1 && o->speed_y > -2)
            o->speed_y--;
    } else {
        below = o->y + o->offset_y - player.y - player.offset_y;
        if ((o->speed_x <= 0 && !(o->flags & OBJ_FLIP)) || (o->speed_x >= 0 && o->flags & OBJ_FLIP)) {
            /* Flies out and matches the player's height */
            if (!(o->flags & OBJ_FLIP))
                o->speed_x = -TOP_SPEED;
            else
                o->speed_x = TOP_SPEED;
            if (below > 10)
                o->speed_y = -1;
            else if (below < -20)
                o->speed_y = 2;
            else if (below < -10)
                o->speed_y = 1;
            else
                o->speed_y = 0;
        } else {
            /* Flies back and brakes close to own_3A. The two directions treat a distance of 8 differently. */
            if (below > -10 && player.state == PLAYER_STANDING)
                o->speed_y = 0;
            else
                o->speed_y = 1;
            if ((out <= 7 && !(o->flags & OBJ_FLIP)) || (out > 8 && o->flags & OBJ_FLIP)) {
                if (--o->speed_x < -TOP_SPEED)
                    o->speed_x = -TOP_SPEED;
            } else {
                if (++o->speed_x > TOP_SPEED)
                    o->speed_x = TOP_SPEED;
            }
            if (o->speed_x == 0 && out <= 7) {
                o->link = 0;
                object_set_step(o, INSECT_FLY);
            }
        }
    }
    if (tile_flags[object_find_wall(o, 0)].is_wall)
        o->speed_x = o->speed_x > 0 ? -1 : 1;
}

/* Returns 1 while the insect is dying, hit or recovering. If it was hit during a rush, it drifts back toward own_3A. */
u8 mimic_insect_finish_step(Object *o) {
    u8 busy = 0;
    s16 out;

    if (o->state == STATE_AT_REST && o->step == INSECT_DIE) {
        o->speed_y = -4;
        o->speed_x = 0;
        o->flags &= ~OBJ_SCRIPT_ON;
        busy = 1;
    } else if ((o->state == STATE_WALKING && o->step == INSECT_KNOCKED_BACK)
               || (o->state == STATE_AT_REST && (o->step == INSECT_HIT || o->step == INSECT_RECOVER))
               || (o->state == STATE_IN_AIR && o->step == INSECT_HIT_IN_AIR)) {
        busy = 1;
        if (OBJECT_ANIM_ENDS(o))
            o->link = 0;
        else if (o->state != STATE_IN_AIR)
            object_speed_from_step(o);
        else {
            o->speed_y = 0;
            if (o->link > RUSH_AT - 1) {
                out = ABS(o->x - o->own_3A);
                if (out <= 7) {
                    if (!(o->flags & OBJ_FLIP))
                        o->speed_x--;
                    else
                        o->speed_x++;
                } else
                    o->speed_x = !(o->flags & OBJ_FLIP) ? TOP_SPEED : -TOP_SPEED;
            }
        }
    }
    return busy;
}

void mimic_insect_update(Object *o) {
    s16 fist_dx;
    Step *step;
    Object *fist;
    s16 dx;
    s16 half_dx;
    s16 dy;
    s16 flip;

    step = &OBJECT_STEP(o);
    if (mimic_insect_finish_step(o))
        return;
    if (o->link > RUSH_AT - 1) {
        mimic_insect_rush(o);
        return;
    }
    if (o->state == STATE_AT_REST && o->step == INSECT_TURN)
        return;
    if (o->command == COMMAND_GO_LEFT)
        o->flags &= ~OBJ_FLIP;
    else if (o->command == COMMAND_GO_RIGHT)
        o->flags |= OBJ_FLIP;
    if (o->noticed) {
        dx = player.x + player.offset_x - o->x - o->offset_x;
        half_dx = ABS(dx) >> 1;
        dy = o->y + o->offset_y - player.y - player.offset_y;
        o->link++;
        if (insect_dx_is_behind(o, dx)) {
            if (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW)
                object_set_step(o, INSECT_RISE);
            else
                insect_jump(o);
        } else if (player_fist.flying || player_fist.charging) {
            fist = &level_objects.list[fist_id];
            mimic_insect_avoid_fist(o, &fist_dx);
            /* Jump over or duck under a fist that approaches or has covered half the distance. */
            if ((!(o->flags & OBJ_FLIP) && dx < -10 && (fist_dx > -half_dx || fist->speed_x >= 0))
                || (o->flags & OBJ_FLIP && dx > 10 && (fist_dx < half_dx || fist->speed_x <= 0))) {
                if (o->speed_y < 0)
                    insect_jump(o);
                else if (step->flags & MAY_DUCK)
                    object_set_state_and_step(o, STATE_AT_REST, INSECT_DUCK);
            } else if (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW)
                object_set_step(o, INSECT_RISE);
            if (o->speed_y < -3)
                o->speed_y = -3;
            if (o->speed_y > 3)
                o->speed_y = 3;
        } else {
            switch (player.state) {
            case PLAYER_STANDING:
            case PLAYER_SPECIAL:
                if (o->state == STATE_WALKING || (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW))
                    object_set_state_and_step(o, STATE_AT_REST, INSECT_STAND);
                o->speed_x = 0;
                break;
            case PLAYER_WALKING:
                if (!(o->state == STATE_IN_AIR || (o->state == STATE_AT_REST && o->step == INSECT_DUCK)
                      || (o->state == STATE_AT_REST && o->step == INSECT_STAY_LOW)
                      || (o->state == STATE_AT_REST && o->step == INSECT_STRIKE)))
                    object_set_state_and_step(o, STATE_WALKING, 0);
                break;
            case PLAYER_IN_AIR:
                if (insect_jump(o)) {
                    if (dy > 0) {
                        if (o->counts[0] == 1) {
                            if (--o->speed_y < -3)
                                o->speed_y = -3;
                        }
                    } else if (o->speed_y > 1)
                        o->speed_y = 1;
                }
                break;
            }
        }
        /* Strikes within 80 pixels every 41 frames (own_6B counts while own_3E is 1) */
        if (half_dx <= 39 && dy <= 9 && o->own_3E == 0 && step->flags & MAY_STRIKE) {
            if (o->state == STATE_WALKING)
                object_set_state(o, STATE_AT_REST);
            object_set_step(o, INSECT_STRIKE);
            o->own_3E = 1;
            o->own_6B = 0;
        }
        if (o->own_3E == 1) {
            if (++o->own_6B > 40)
                o->own_3E = 0;
        }
        /* Push it back down from 50 pixels above the screen. */
        if (o->y + o->own_5E[0] < camera_y - 50)
            o->speed_y += 2;
        mimic_insect_copy_speed(o, dx);
    } else {
        o->speed_x = 0;
        if (o->state != STATE_IN_AIR) {
            if (o->state == STATE_WALKING) {
                object_set_state_and_step(o, STATE_AT_REST, INSECT_STAND);
                script_go_to_label(o, LABEL_STOPPED, 1);
            }
            flip = OBJECT_FLAGS(o)->flip;
            object_face_player(o);
            if (OBJECT_FLAGS(o)->flip != flip)
                script_go_to_label(o, LABEL_TURN, 1);
        }
    }
    if (tile_flags[o->tile_above].is_wall)
        o->speed_y = 0;
    if (tile_flags[object_find_wall(o, 0)].is_wall)
        o->speed_x = 0;
    if (o->state != STATE_IN_AIR)
        object_follow_ground(o);
}

/* A turn mark 16 pixels above its feet starts a jump, and so does jumping_insect_avoid_fist. It moves at 2 pixels per
   frame until it lands. */
void jumping_insect_update(Object *o) {
    s16 wall;

    if (o->state == STATE_AT_REST && o->step == INSECT_DIE) {
        o->speed_x = 0;
        o->speed_y = -8;
        o->flags &= ~OBJ_SCRIPT_ON;
        return;
    }
    jumping_insect_avoid_fist(o);
    if (o->link != 0 && insect_jump(o)) {
        if (o->flags & OBJ_FLIP)
            o->speed_x = 2;
        else
            o->speed_x = -2;
    }
    if (o->state != STATE_IN_AIR) {
        if (object_probe_turn_mark(o, o->offset_x, o->offset_y - 16)) {
            o->link = JUMP_AT_MARK;
            o->speed_x = 0;
        }
        object_speed_from_step(o);
        object_follow_ground(o);
    }
    wall = object_find_wall(o, 0);
    if (o->state == STATE_IN_AIR) {
        if (tile_flags[CALLED_AS(s16 (*)(s16, s16), tile_at)(o->x + o->offset_x, o->y + o->own_5E[0])].is_wall
            && o->speed_y < 0)
            o->speed_y = 1;
    } else if (!tile_flags[o->tile_below].is_ground) {
        object_set_state_and_step(o, STATE_IN_AIR, INSECT_FLY);
        script_go_to_label(o, LABEL_STOPPED, 1);
    }
    if (tile_flags[wall].is_wall) {
        if (o->state == STATE_WALKING)
            object_turn_at_edge(o);
        else {
            OBJECT_FLAGS(o)->flip ^= 1;
            o->speed_x = -o->speed_x;
        }
    }
}
