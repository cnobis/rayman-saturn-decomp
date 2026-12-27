/* Part 3 of the last fight: three bosses that are each put together from others.

   The stone bird is a bird on Mr Stone's body with Mr Skops's claw, which it sends out at the player. The two small
   vikings stand at either side of the screen and shoot across while the player is in between. He can hit them with the
   fist, or dodge and let one hit the other. The last is a bird with the Moskito's beak that leaps at the player, who is
   shrunk for that round.

   last_fight_run_rounds calls the begin functions and ends a round when own_3C of the boss is ROUND_OVER and it has
   left the screen. For the two birds that value is set in fist_check_hits. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "last_fight.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "script.h"

#define BODY_TOP(o) ((o)->y + (o)->own_5E[0])
#define FEET_Y(o) ((o)->y + (o)->offset_y)

/* Steps of the stone bird in state 0. fist_check_hits starts both hit steps and STONE_BIRD_DEFEATED. */
enum {
    STONE_BIRD_WAITS = 0,
    STONE_BIRD_SENDS_CLAW = 1,
    STONE_BIRD_CLAW_OUT = 2,
    STONE_BIRD_CLAW_BACK = 3,
    STONE_BIRD_HIT_CLAW_OUT = 4,
    STONE_BIRD_WARY_START = 5, /* the player has thrown his fist or jumped */
    STONE_BIRD_WARY = 6,       /* until the fist is back and he has landed */
    STONE_BIRD_WARY_END = 7,
    STONE_BIRD_DEFEATED = 8,           /* rises out of the screen */
    STONE_BIRD_STEP_9 = 9,             /* never started from the code */
    STONE_BIRD_INTERRUPTED_START = 10, /* the fist was thrown while it was sending the claw */
    STONE_BIRD_INTERRUPTED = 11,       /* until the fist is back */
    STONE_BIRD_INTERRUPTED_END = 12,
    STONE_BIRD_HIT = 13,
    STONE_BIRD_ENTERS = 1 << 8 /* state 1, step 0 */
};

enum {
    MIXED_VIKING_WAITS = 0,
    MIXED_VIKING_HIT = 1,
    MIXED_VIKING_DEFEATED = 2,
    MIXED_VIKING_SHOOTS = 3,
    MIXED_VIKING_AIMS_AFTER_SHOT = 4,
    MIXED_VIKING_AIM_START = 5,
    MIXED_VIKING_AIMS = 6,
    MIXED_VIKING_AIM_END = 7
};

/* below the viking's y */
#define MIXED_VIKING_LINE_OF_FIRE 150

#define MIXED_VIKING_DODGE_FRAMES 100

#define MIXED_VIKING_SHOT_PART 8
#define PLAYER_AIMED_AT_PART 5

/* The right viking is TYPE_MIXED_VIKING, the left one TYPE_MIXED_VIKING_2. */
extern s16 mixed_viking_ground_y;
extern s16 right_viking_target_y;
extern s16 left_viking_target_y;
extern u8 right_viking_dodge_frames; /* frames left to stay clear of the other one's shot */
extern u8 left_viking_dodge_frames;
extern Object *right_viking_last_shot;
extern Object *left_viking_last_shot;

/* Without a shot to dodge, both vikings aim at the player's body height. The nearer viking is raised and the other one
   lowered. Both move half a pixel for each pixel he stands off center. */
#define RIGHT_VIKING_Y_BY_PLAYER                                  \
    (mixed_viking_ground_y - (player.offset_y - player.own_5E[0]) \
     - (s16)(((player.x + player.offset_x - camera_x) >> 1) - 90))
#define LEFT_VIKING_Y_BY_PLAYER                                   \
    (mixed_viking_ground_y - (player.offset_y - player.own_5E[0]) \
     + (s16)(((player.x + player.offset_x - camera_x) >> 1) - 70))

void mixed_viking_fire(Object *o);
s16 objects_first_zones_touch(Object *a, Object *b);

/* The bird walks in from the right and stops near that edge of the screen. */
void mixed_stone_bird_begin(void) {
    Object *o = &level_objects.list[mixed_stone_bird_id];

    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    /* x 160 only serves the ground search. */
    o->x = 160;
    o->y = camera_y - 50;
    o->y = o->start_y = object_ground_y(o) - o->offset_y;
    o->x = camera_x_max + 320;
    o->start_x = camera_x - (s16)(o->offset_x - 320) - 60;
    ((ObjectFlags *)&o->flags_base)->flip = 0;
    o->own_6B = 50;
    player_abilities[0] |= CAN_THROW_FIST;
    level_objects.list[fist_id].start_step = FIST_STRONG_1;
}

void mixed_vikings_begin(void) {
    Object *o;

    /* mixed_viking_ground_y is not set yet, so this value is wrong. mixed_viking_update replaces it. */
    right_viking_target_y = RIGHT_VIKING_Y_BY_PLAYER;
    o = &level_objects.list[mixed_viking_id];
    o->flags &= ~OBJ_FLIP;
    /* again only for the ground search */
    o->start_x = o->x = 160;
    o->start_y = o->y = camera_y;
    mixed_viking_ground_y = object_ground_y(o);
    o->start_x = o->x = 280 - o->offset_x;
    o->start_y = o->y = camera_y - 200;
    o->speed_x = 0;
    o->speed_y = 0;
    right_viking_dodge_frames = 0;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    left_viking_target_y = LEFT_VIKING_Y_BY_PLAYER;
    o = &level_objects.list[mixed_viking_2_id];
    o->flags |= OBJ_FLIP;
    o->start_x = o->x = 40 - o->offset_x;
    o->start_y = o->y = camera_y - 200;
    o->speed_x = 0;
    o->speed_y = 0;
    left_viking_dodge_frames = 0;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    player_abilities[0] |= CAN_THROW_FIST;
    level_objects.list[fist_id].start_step = FIST_STRONG_1;
}

void mixed_bird_begin(void) {
    Object *o = &level_objects.list[mixed_bird_id];

    if (!(player_abilities[1] & IS_SMALL)) {
        sparkle_show_at_object(&player);
        player_toggle_small_form();
    }
    ((AbilityBits *)player_abilities)->can_run = 1;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->start_x = o->x = camera_x - (o->offset_x - 160);
    o->start_y = o->y = camera_y - o->offset_y;
    ((AbilityBits *)player_abilities)->can_throw_fist = 1;
    level_objects.list[fist_id].start_step = FIST_STRONG_1;
}

void mixed_bird_update(Object *o) {
    hit_point_bar_on = 1;
    switch (o->command) {
    case COMMAND_GO_LEFT:
    case COMMAND_GO_RIGHT:
        /* defeated, rises out of the screen */
        o->speed_x = 0;
        o->speed_y = -8;
        hit_point_bar_on = 0;
        break;
    case COMMAND_WAIT:
        if (o->state != 0 || o->step != 2)
            object_face_player(o);
        steer_target_x = NO_TARGET;
        steer_target_y = NO_TARGET;
        o->speed_x = o->speed_y = 0;
        break;
    case COMMAND_SPEEDS:
        /* Leaps at where the player is now. The y speed comes from the script and only x is steered (weight 0 for y).
           The speed covers the distance in about 55 frames. */
        object_face_player(o);
        steer_target_x = player.x + player.offset_x - o->offset_x;
        steer_target_y = object_ground_y(&player) - o->offset_y + 16;
        o->speed_x = o->timer;
        o->speed_y = o->link;
        steer_speed_scale = (steer_target_x - o->x) * 262144 / 55 / OBJECT_STEP(o).speed_right;
        steer_speed_scale = ABS(steer_speed_scale);
        steer_weight_x = 255;
        steer_weight_y = 0;
        steer_frame_divider = 1;
        o->counts[0] = 0;
        o->counts[1] = 0;
        break;
    case COMMAND_NONE:
        object_steer_to_target(o, steer_frame_divider, steer_weight_x, steer_weight_y);
        break;
    }
}

/* own_3E of the bird becomes the claw's id, or -1 if none is free. */
void mixed_stone_bird_send_claw(Object *sender) {
    Object *sent;
    s16 count;
    s16 i;

    i = 0;
    sender->own_3E = -1;
    sent = level_objects.list;
    count = level_objects.count;
    while (i < count) {
        if (sent->type == TYPE_MIXED_CLAW && !(sent->flags & OBJ_ACTIVE)) {
            sent->x = sender->x;
            sent->y = sender->y;
            sent->speed_x = 0;
            object_update_screen_pos(sent);
            sent->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            sent->script_pos = -1; /* restarts its script */
            sent->script_arg = 0;
            sender->own_3E = i;
            return;
        }
        sent++;
        i++;
    }
}

/* own_6B counts down to the next claw. */
void mixed_stone_bird_update(Object *o) {
    Object *claw;
    s16 dy;

    hit_point_bar_on = 1;
    switch ((o->state << 8) + o->step) {
    case STONE_BIRD_ENTERS:
        /* The player is walked to the left edge meanwhile and made to face the bird. */
        if (o->x <= o->start_x) {
            object_set_state_and_step(o, 0, STONE_BIRD_WAITS);
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
            player_target_x = NO_TARGET;
        } else {
            player_target_x = arena_x_min;
            if (player.state == PLAYER_SPECIAL && player.step == MOVE_WAIT)
                player.flags |= OBJ_FLIP;
        }
        object_speed_from_step(o);
        break;
    case STONE_BIRD_DEFEATED:
        o->speed_x = 0;
        o->speed_y = -8;
        break;
    case STONE_BIRD_WAITS:
        if (player_fist.flying || player.state == PLAYER_IN_AIR)
            object_set_step(o, STONE_BIRD_WARY_START);
        else if (o->own_6B)
            o->own_6B--;
        else
            object_set_step(o, STONE_BIRD_SENDS_CLAW);
        break;
    case STONE_BIRD_SENDS_CLAW:
        if (player_fist.flying) {
            dy = player.y + player.offset_y - o->y - o->offset_y;
            if (ABS(dy) <= 47 || o->frame > 9) {
                object_set_step(o, STONE_BIRD_INTERRUPTED_START);
                /* so that the new animation shows in this frame */
                o->anim = o->states[0][STONE_BIRD_INTERRUPTED_START].anim;
            } else
                object_set_step(o, STONE_BIRD_WARY_START);
        } else if (OBJECT_ANIM_ENDS(o))
            mixed_stone_bird_send_claw(o);
        break;
    case STONE_BIRD_HIT_CLAW_OUT:
        o->own_6B = 50;
    case STONE_BIRD_CLAW_OUT:
        /* The claw turns around by its script and is removed when it is back at the bird. */
        claw = &level_objects.list[o->own_3E];
        if (claw->speed_x > 0 && claw->x >= o->x) {
            o->own_3E = -1;
            claw->flags &= ~OBJ_ALIVE;
            object_set_step(o, STONE_BIRD_CLAW_BACK);
        }
        break;
    case STONE_BIRD_CLAW_BACK:
        o->own_6B = 50;
        break;
    case STONE_BIRD_WARY_END:
        o->own_6B = 50;
        break;
    case STONE_BIRD_INTERRUPTED_END:
        o->own_6B = 50;
        break;
    case STONE_BIRD_HIT:
        o->own_6B = 50;
        break;
    case STONE_BIRD_WARY_START:
    case STONE_BIRD_STEP_9:
        break;
    case STONE_BIRD_INTERRUPTED:
        if (!player_fist.flying)
            object_set_step(o, STONE_BIRD_INTERRUPTED_END);
        break;
    case STONE_BIRD_WARY:
        if (player.state != PLAYER_IN_AIR && !player_fist.flying)
            object_set_step(o, STONE_BIRD_WARY_END);
        break;
    }
}

/* They shoot when the player's body is level with their line of fire. */
void mixed_viking_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 player_y;
    s16 dy;
    s16 line_y;

    if (o->state != 0 || o->step != MIXED_VIKING_DEFEATED) {
        if (o->type == TYPE_MIXED_VIKING) {
            if (right_viking_dodge_frames == 0) {
                right_viking_target_y = RIGHT_VIKING_Y_BY_PLAYER;
            } else {
                /* A new shot: move away from the half of the body it is going to hit. */
                if (right_viking_dodge_frames == MIXED_VIKING_DODGE_FRAMES) {
                    s16 middle_y = o->y + ((o->offset_y + o->own_5E[0]) >> 1);
                    object_part_box(left_viking_last_shot, MIXED_VIKING_SHOT_PART, &x, &y, &w, &h);
                    if (y + h < middle_y && y + h > BODY_TOP(o) - 10)
                        right_viking_target_y += 50;
                    else if (y > middle_y && y < FEET_Y(o) + 10)
                        right_viking_target_y -= 50;
                    else if (y > BODY_TOP(o) - 10 && y + h < FEET_Y(o) + 10)
                        right_viking_target_y -= 80;
                    else
                        right_viking_target_y = RIGHT_VIKING_Y_BY_PLAYER;
                }
                right_viking_dodge_frames--;
            }
            dy = right_viking_target_y - (o->y + MIXED_VIKING_LINE_OF_FIRE);
        } else if (o->type == TYPE_MIXED_VIKING_2) {
            if (left_viking_dodge_frames == 0) {
                left_viking_target_y = LEFT_VIKING_Y_BY_PLAYER;
            } else {
                if (left_viking_dodge_frames == MIXED_VIKING_DODGE_FRAMES) {
                    s16 middle_y = o->y + ((o->offset_y + o->own_5E[0]) >> 1);
                    object_part_box(right_viking_last_shot, MIXED_VIKING_SHOT_PART, &x, &y, &w, &h);
                    if (y + h < middle_y && y + h > BODY_TOP(o) - 10)
                        left_viking_target_y += 50;
                    else if (y > middle_y && y < FEET_Y(o) + 10)
                        left_viking_target_y -= 50;
                    else if (y > BODY_TOP(o) - 10 && y + h < FEET_Y(o) + 10)
                        left_viking_target_y -= 80;
                    else
                        left_viking_target_y = LEFT_VIKING_Y_BY_PLAYER;
                }
                left_viking_dodge_frames--;
            }
            dy = left_viking_target_y - (o->y + MIXED_VIKING_LINE_OF_FIRE);
        }
        if ((o->y > camera_y + 74 && dy > 0) || (o->y < camera_y - 150 && dy < 0)) {
            dy = 0;
            o->speed_y = 0;
        }
        /* at most 3 pixels per frame (in 1/16 pixel) */
        if (dy != 0)
            o->speed_y = MAX(-48, MIN(48, o->speed_y + SIGN(dy - o->speed_y)));
    }
    object_part_box(&player, PLAYER_AIMED_AT_PART, &x, &player_y, &w, &h);
    player_y += 15;
    line_y = o->y + MIXED_VIKING_LINE_OF_FIRE;
    if (o->step == MIXED_VIKING_WAITS && player_y > line_y - 15 && player_y < line_y + 15)
        object_set_step(o, MIXED_VIKING_AIM_START);
    else if ((o->step == MIXED_VIKING_AIMS || o->step == MIXED_VIKING_AIMS_AFTER_SHOT)
             && (player_y < line_y - 20 || player_y > line_y + 20))
        object_set_step(o, MIXED_VIKING_AIM_END);
    else if (o->step >= MIXED_VIKING_AIM_START && o->step <= MIXED_VIKING_AIMS && player_y > line_y - 7
             && player_y < line_y + 7)
        object_set_step(o, MIXED_VIKING_SHOOTS);
    else if (o->step == MIXED_VIKING_SHOOTS && o->frame == 3) {
        mixed_viking_fire(o);
        if (o->type == TYPE_MIXED_VIKING)
            left_viking_dodge_frames = MIXED_VIKING_DODGE_FRAMES;
        else
            right_viking_dodge_frames = MIXED_VIKING_DODGE_FRAMES;
    }
}

/* The two share their hit points and fall together. own_3E of each is the id of the other. */
void mixed_viking_take_hit(Object *o) {
    if (o->step == MIXED_VIKING_DEFEATED)
        return;
    if (o->step == MIXED_VIKING_HIT)
        return;
    if (level_objects.list[o->own_3E].step == MIXED_VIKING_HIT)
        return;
    o->hit_points--;
    level_objects.list[o->own_3E].hit_points = o->hit_points;
    if (o->hit_points != 0) {
        object_set_state_and_step(o, 0, MIXED_VIKING_HIT);
        return;
    }
    object_set_state_and_step(o, 0, MIXED_VIKING_DEFEATED);
    o->speed_y = -128;
    o->speed_x = 0;
    o->flags &= ~OBJ_SCRIPT_ON;
    o->own_3C = ROUND_OVER;
    object_set_state_and_step(&level_objects.list[o->own_3E], 0, MIXED_VIKING_DEFEATED);
    level_objects.list[o->own_3E].speed_y = -128;
    level_objects.list[o->own_3E].speed_x = 0;
    level_objects.list[o->own_3E].flags &= ~OBJ_SCRIPT_ON;
    level_objects.list[o->own_3E].own_3C = ROUND_OVER;
}

/* own_3E of the shot is the viking it can hit. */
void mixed_viking_fire(Object *o) {
    s16 i;
    s16 count;
    Object *fired;

    i = 0;
    fired = level_objects.list;
    count = level_objects.count;
    for (; i < count; i++) {
        if (fired->type == TYPE_MIXED_VIKING_SHOT && !(fired->flags & OBJ_ACTIVE)) {
            fired->layer = 4;
            fired->start_x = fired->x = o->x;
            fired->start_y = fired->y = o->y;
            if (o->type == TYPE_MIXED_VIKING) {
                fired->speed_x = -5;
                fired->flags &= ~OBJ_FLIP;
                right_viking_last_shot = fired;
            } else {
                fired->speed_x = 5;
                fired->flags |= OBJ_FLIP;
                left_viking_last_shot = fired;
            }
            fired->speed_y = 0;
            fired->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            fired->own_3E = o->own_3E;
            return;
        }
        fired++;
    }
}

/* A shot that reaches the other viking hurts her and leaves a flash at its tip. Two shots that meet stop and fall.
   own_3E of each is then the other shot, and neither can hurt a viking any more. */
void mixed_viking_shot_update(Object *o) {
    s16 shot_x;
    s16 shot_y;
    s16 shot_w;
    s16 shot_h;
    s16 flash_x;
    s16 flash_y;
    s16 flash_w;
    s16 flash_h;
    Object *other;
    Object *flash;
    s16 i;
    s16 j;
    s16 count;

    if (level_objects.list[o->own_3E].type == TYPE_MIXED_VIKING
        || level_objects.list[o->own_3E].type == TYPE_MIXED_VIKING_2) {
        other = &level_objects.list[o->own_3E];
        if (objects_first_zones_touch(o, other)) {
            flash = level_objects.list;
            count = level_objects.count;
            for (i = 0; i < count; flash++, i++) {
                if (flash->type == TYPE_HIT_FLASH && !(flash->flags & OBJ_ACTIVE)) {
                    object_frame_box(o, &shot_x, &shot_y, &shot_w, &shot_h);
                    object_frame_box(flash, &flash_x, &flash_y, &flash_w, &flash_h);
                    flash->frame = 0;
                    flash->x = shot_x - flash->offset_x;
                    if (o->speed_x > 0)
                        flash->x = shot_w + flash->x;
                    flash->y = shot_y + (shot_h >> 1) - ((flash->offset_y + flash->own_5E[0]) >> 1);
                    object_update_screen_pos(flash);
                    flash->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                    break;
                }
            }
            mixed_viking_take_hit(other);
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        }
    }
    if (o->speed_y == 0) {
        for (j = 0, other = &level_objects.list[active_ids[0]]; j < active_count;
             j++, other = &level_objects.list[active_ids[j]]) {
            if (other->type == TYPE_MIXED_VIKING_SHOT && other->id != o->id && objects_first_zones_touch(o, other)) {
                other->speed_x = 0;
                o->speed_x = 0;
                other->speed_y = 3;
                o->speed_y = 3;
                o->own_3E = other->id;
                other->own_3E = o->id;
                return;
            }
        }
    }
}

/* A zone's x counts from the right edge of its part when the object is flipped. */
s16 objects_first_zones_touch(Object *a, Object *b) {
    s16 ax;
    s16 ay;
    s16 aw;
    s16 h;
    s16 bx;
    s16 by;
    s16 bw;
    Zone *zone_a;
    Zone *zone_b;

    zone_a = object_hit_zone(a, 0);
    zone_b = object_hit_zone(b, 0);
    object_part_box(a, zone_a->part, &ax, &ay, &aw, &h);
    object_part_box(b, zone_b->part, &bx, &by, &bw, &h);
    if (!(a->flags & OBJ_FLIP))
        ax += zone_a->x;
    else
        ax = ax + aw - (zone_a->w + zone_a->x);
    if (!(b->flags & OBJ_FLIP))
        bx += zone_b->x;
    else
        bx = bx + bw - (zone_b->w + zone_b->x);
    ay += zone_a->y;
    by += zone_b->y;
    return boxes_meet(ax, ay, zone_a->w, zone_a->h, bx, by, zone_b->w, zone_b->h);
}
