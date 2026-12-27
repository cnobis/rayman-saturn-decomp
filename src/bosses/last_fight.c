/* The last fight against Mr Dark (TYPE_MR_DARK_FIGHT), and the spells that the same object throws in the levels before
   it.

   He throws fire lines (rows of glowing balls that grow toward the player). The head of a line casts a spell on the
   player when it touches him.

   last_fight_phase tracks the three parts of the fight. In part 1 the player's fist hangs on a rope, which Mr Dark
   pulls up whenever the player comes near. After three pulls the rope vanishes. Part 2 is the scene of the trails in
   last_fight_trails.c, at the end of which the player gets his fist back. In part 3 he fights three bosses that are
   each mixed from others of the game (last_fight_mixed_rounds.c). */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "lib/libc.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"

/* Mr Dark's steps in state 0 */
enum {
    MR_DARK_LEAVES = 6,     /* jumps up and is gone */
    MR_DARK_WAITS_WALK = 7, /* waits until he notices the player, then throws the line of that name */
    MR_DARK_THROWS_WALK = 8,
    MR_DARK_WAITS_SWAP = 9,
    MR_DARK_THROWS_SWAP = 10,
    MR_DARK_WAITS_SHRINK = 11,
    MR_DARK_THROWS_SHRINK = 12,
    MR_DARK_WAITS_DISARM = 13,
    MR_DARK_THROWS_DISARM = 14,
    MR_DARK_THROWS_ECHO = 15,
    MR_DARK_VULNERABLE = 16, /* the fist hurts him only in these two */
    MR_DARK_VULNERABLE_2 = 17,
    MR_DARK_WATCHES_ROUNDS = 21, /* part 3 */
    MR_DARK_THROWS_PAIR_1 = 22,  /* two lines at once */
    MR_DARK_THROWS_PAIR_2 = 23,
    MR_DARK_THROWS_PAIR_3 = 24,
    MR_DARK_HOLDER_LOW = 26, /* part 1 (the names say what the rope is doing) */
    MR_DARK_HOLDER_RISES = 27,
    MR_DARK_HOLDER_HIGH = 28,
    MR_DARK_HOLDER_SINKS = 29,
    MR_DARK_BEGINS_PART = 39,
    MR_DARK_HOLDER_GONE = 40 /* end of part 1 */
};

/* Steps of TYPE_FIRE_LINE. The step picks the spell. */
enum {
    LINE_FORCES_WALK = 0, /* to the right (the pad is ignored) */
    LINE_SWAPS_SIDES = 1, /* left and right on the pad */
    LINE_SHRINKS = 2,     /* or back to full size */
    LINE_TAKES_FIST = 3,
    LINE_MAKES_ECHO = 4,       /* starts a second player that repeats what he did */
    LINE_UNTIL_LEVEL_ENDS = 5, /* never thrown */
    LINE_PAIR_1 = 18,          /* no spell */
    LINE_PAIR_2 = 19,
    LINE_PAIR_3 = 20
};

/* The fist while it hangs on the rope */
#define FIST_HELD_STATE 5
#define FIST_HELD_STEP 64

/* 5 pixels above the end of the rope */
#define FIST_Y_ON_HOLDER(holder, fist) ((holder)->y + (holder)->offset_y - (fist)->offset_y - 5)

/* The rope bobs for this long after it has arrived. */
#define SETTLE_FRAMES 29

/* last_fight_round_case */
enum {
    CASE_STONE_BIRD,
    CASE_VIKINGS,
    CASE_BIRD,
    CASE_ALL_WON
};

extern s16 fist_holder_x;
extern s16 fist_holder_low_y;
extern s16 fist_holder_high_y;
/* bobbing by frame */
extern s16 fist_holder_settle_offsets[30];

extern u8 last_fight_round_number; /* from 0 */
extern u8 last_fight_round_order[3];
extern u8 last_fight_round_case;
extern u8 last_fight_round_hit_points; /* of the current boss in the previous frame */
extern u8 last_fight_flash_tables;     /* mask of the pictures that flash on a hit (BACKDROP_SPRITE_1 and so on) */
extern u8 last_fight_flash_is_over;

/* Offset from the newest ball of a line to the next one */
extern s16 fire_line_dx;
extern s16 fire_line_dy;
extern u8 fire_lines_thrown_at_once; /* never read */

void last_fight_begin_second_part(Object *o);
void last_fight_begin_first_part(Object *o);
void last_fight_end(Object *o);
void fire_line_place(s16 x, s16 y, u8 step, s16 timer);

/* The left edge of his sprite goes to the middle of the last screen. This also happens after a reset. */
void last_fight_place_on_last_screen(Object *o) {
    o->y = o->start_y = object_ground_y(o) - o->offset_y;
    o->x = o->start_x = camera_x_max + 160;
}

void last_fight_next_round(void) {
    last_fight_round_number++;
    if (last_fight_round_number == 3) {
        last_fight_round_case = CASE_ALL_WON;
        return;
    }
    last_fight_round_case = last_fight_round_order[last_fight_round_number];
}

/* Never called. */
void unused_stub_1(void) {
}

/* Never called. */
u8 fist_faces_object(Object *o) {
    u8 facing = 0;
    Object *fist = &level_objects.list[fist_id];
    s32 flip = ((ObjectFlags *)&fist->flags_base)->flip;
    s32 dx = o->x + o->offset_x - (fist->x + fist->offset_x);

    if (dx > 0 ? flip == 1 : flip == 0)
        facing = 1;
    return facing;
}

/* The rope comes back down once the player is away from it and on the ground. own_3C of the holder counts the pulls
   that are left. */
void last_fight_run_fist_holder(Object *o) {
    Object *holder;
    Object *fist;
    s16 dx;
    s16 dy;
    u32 distance_squared;
    s32 near;

    near = 0;
    trail_scene_glow_dying = near;
    if (fist_holder_id != -1 && o->state == 0) {
        holder = &level_objects.list[fist_holder_id];
        if (fist_id != -1) {
            fist = &level_objects.list[fist_id];
            object_set_state_and_step(fist, FIST_HELD_STATE, FIST_HELD_STEP);
            fist->x = holder->x + holder->offset_x - fist->offset_x;
            fist->y = FIST_Y_ON_HOLDER(holder, fist);
            fist->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        }
        switch (o->step) {
        case MR_DARK_HOLDER_GONE:
            if (OBJECT_ANIM_ENDS(o))
                last_fight_begin_second_part(o);
            break;
        case MR_DARK_HOLDER_RISES:
            holder->y -= 8;
            if (holder->y < fist_holder_high_y)
                holder->y = fist_holder_high_y;
            if (fist_id != -1)
                fist->y = FIST_Y_ON_HOLDER(holder, fist);
            if (OBJECT_ANIM_ENDS(o)) {
                if (--holder->own_3C == 0)
                    object_set_state_and_step(o, 0, MR_DARK_HOLDER_GONE);
                else {
                    holder->timer = 0;
                    object_set_state_and_step(o, 0, MR_DARK_HOLDER_HIGH);
                }
            }
            break;
        case MR_DARK_HOLDER_SINKS:
            holder->y += 6;
            if (holder->y > fist_holder_low_y)
                holder->y = fist_holder_low_y;
            if (fist_id != -1)
                fist->y = FIST_Y_ON_HOLDER(holder, fist);
            if (OBJECT_ANIM_ENDS(o)) {
                holder->timer = 0;
                object_set_state_and_step(o, 0, MR_DARK_HOLDER_LOW);
            } else if (player.state == PLAYER_IN_AIR)
                object_set_state_and_step(o, 0, MR_DARK_HOLDER_RISES);
            break;
        case MR_DARK_HOLDER_LOW:
        case MR_DARK_HOLDER_HIGH:
            /* Near means within 39 pixels horizontally or about 54 in all. The distance is measured from the low
               position even while the rope is up. The last test in MR_DARK_HOLDER_LOW never matters, since near is
               already set at that distance. */
            dx = player.x + player.offset_x - (holder->offset_x + fist_holder_x);
            dy = player.y + player.offset_y - (holder->offset_y + fist_holder_low_y);
            distance_squared = dx * dx + dy * dy;
            near = 0;
            if (ABS(dx) <= 39 || distance_squared <= 2999)
                near = 1;
            switch (o->step) {
            case MR_DARK_HOLDER_LOW:
                if (near || (player.state == PLAYER_IN_AIR && player.step == AIR_JUMP)
                    || (OBJECT_STEP(&player).flags & STEP_LOW && ABS(dy) <= 29 && distance_squared <= 2999))
                    object_set_state_and_step(o, 0, MR_DARK_HOLDER_RISES);
                else if (holder->timer < SETTLE_FRAMES) {
                    holder->y = fist_holder_low_y - fist_holder_settle_offsets[holder->timer];
                    if (fist_id != -1)
                        fist->y = FIST_Y_ON_HOLDER(holder, fist);
                    holder->timer++;
                }
                break;
            case MR_DARK_HOLDER_HIGH:
                if (!near && player.state != PLAYER_IN_AIR)
                    object_set_state_and_step(o, 0, MR_DARK_HOLDER_SINKS);
                else if (holder->timer < SETTLE_FRAMES) {
                    holder->y = fist_holder_high_y + fist_holder_settle_offsets[holder->timer];
                    if (fist_id != -1)
                        fist->y = FIST_Y_ON_HOLDER(holder, fist);
                    holder->timer++;
                }
                break;
            }
            break;
        }
    }
    if (fade_frames_left == 31 && fade_to_black == 1)
        trail_scene_fully_visible = 0;
    if (fade_frames_left == 0 && fade_to_black == 0)
        trail_scene_fully_visible = 1;
    if (trail_scene_fully_visible) {
        if (trail_scene_glow_dying)
            backdrop_fade_glow();
        else
            backdrop_flicker_glow();
    } else
        backdrop_reset();
}

/* A boss that is defeated still has to leave the screen before the next round starts. */
#define LEAVE_ROUND_WHEN_OVER(o)                                                                              \
    if ((o)->own_3C == ROUND_OVER && !((o)->flags & OBJ_ACTIVE)) {                                            \
        type_flags[(o)->type].is_boss = 0;                                                                \
        hit_point_bar_on = 0;                                                                                 \
        (o)->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);                                                              \
        last_fight_next_round();                                                                              \
    }

/* The backdrop's sweep speeds up as the boss loses hit points. */
void last_fight_run_rounds(Object *self) {
    Object *o;

    player_abilities[0] |= CAN_THROW_FIST;
    switch (last_fight_round_case) {
    case CASE_STONE_BIRD:
        if (mixed_stone_bird_id == -1)
            break;
        o = &level_objects.list[mixed_stone_bird_id];
        if (o->own_3C == ROUND_NOT_BEGUN) {
            o->own_3C = ROUND_RUNNING;
            last_fight_flash_is_over = 1;
            last_fight_flash_tables = BACKDROP_SPRITE_3 | BACKDROP_SPRITE_5;
            last_fight_round_hit_points = o->start_hit_points;
            backdrop_start_sweep();
            type_flags[o->type].is_boss = 1;
            hit_point_bar_on = 1;
            mixed_stone_bird_begin();
        } else
            LEAVE_ROUND_WHEN_OVER(o)
        break;
    case CASE_VIKINGS:
        if (mixed_viking_id == -1)
            break;
        o = &level_objects.list[mixed_viking_id];
        if (o->own_3C == ROUND_NOT_BEGUN) {
            o->own_3C = ROUND_RUNNING;
            if (mixed_viking_2_id != -1)
                level_objects.list[mixed_viking_2_id].own_3C = ROUND_RUNNING;
            last_fight_flash_tables = BACKDROP_SPRITE_1 | BACKDROP_SPRITE_4;
            last_fight_round_hit_points = o->start_hit_points;
            type_flags[o->type].is_boss = 1;
            hit_point_bar_on = 1;
            mixed_vikings_begin();
        } else
            LEAVE_ROUND_WHEN_OVER(o)
        break;
    case CASE_BIRD:
        if (mixed_bird_id == -1)
            break;
        o = &level_objects.list[mixed_bird_id];
        if (o->own_3C == ROUND_NOT_BEGUN) {
            o->own_3C = ROUND_RUNNING;
            last_fight_flash_tables = BACKDROP_SPRITE_1 | BACKDROP_SPRITE_2 | BACKDROP_SPRITE_4;
            last_fight_round_hit_points = o->start_hit_points;
            type_flags[o->type].is_boss = 1;
            hit_point_bar_on = 1;
            mixed_bird_begin();
        } else
            LEAVE_ROUND_WHEN_OVER(o)
        break;
    case CASE_ALL_WON:
        last_fight_end(self);
        break;
    }
    /* Bug: o is uninitialized here after the last round, or if the level lacks the boss. */
    UNDECLARED(backdrop_sweep)(5 - (o->hit_points >> 1));
    if (last_fight_round_hit_points != o->hit_points) {
        backdrop_start_flash();
        last_fight_flash_is_over = 0;
    }
    if (last_fight_flash_is_over == 0)
        last_fight_flash_is_over = backdrop_flash(last_fight_flash_tables);
    last_fight_round_hit_points = o->hit_points;
}

void last_fight_update(Object *o) {
    s16 x, y, w, h;
    s16 from_x, from_y;

    if (o->state == 0 && o->step == MR_DARK_BEGINS_PART) {
        switch (last_fight_phase) {
        case LAST_FIGHT_NOT_BEGUN:
        case LAST_FIGHT_FIST_HOLDER:
            last_fight_begin_first_part(o);
            break;
        case LAST_FIGHT_TRAILS:
            last_fight_begin_second_part(o);
            break;
        case LAST_FIGHT_ROUNDS:
            last_fight_begin_third_part(o);
            break;
        case LAST_FIGHT_OVER:
            last_fight_end(o);
            break;
        }
    }
    if (o->state == 0 && o->step == MR_DARK_LEAVES) {
        if (o->frame == 4)
            o->speed_y = -4;
        else if (last_fight_phase == LAST_FIGHT_LEAVING) {
            if (OBJECT_ANIM_ENDS(o))
                last_fight_end(o);
        } else {
            if (OBJECT_ANIM_ENDS(o))
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        }
    } else if (o->state == 0
               && (o->step == MR_DARK_THROWS_WALK || o->step == MR_DARK_THROWS_SWAP
                   || o->step == MR_DARK_THROWS_SHRINK || o->step == MR_DARK_THROWS_DISARM
                   || o->step == MR_DARK_THROWS_PAIR_1 || o->step == MR_DARK_THROWS_PAIR_2
                   || o->step == MR_DARK_THROWS_PAIR_3)
               && o->frame == THROWING_FRAME) {
        object_part_box(o, THROWING_PART, &x, &y, &w, &h);
        from_x = x + (w >> 1) - THROWN_LEFT;
        from_y = y + (h >> 1) - THROWN_UP;
        fire_line_dx = -5;
        fire_line_dy = 0;
        switch (o->step) {
        case MR_DARK_THROWS_WALK:
            fire_line_place(from_x, from_y, LINE_FORCES_WALK, 1);
            break;
        case MR_DARK_THROWS_SWAP:
            fire_line_place(from_x, from_y, LINE_SWAPS_SIDES, 1);
            break;
        case MR_DARK_THROWS_SHRINK:
            fire_line_place(from_x, from_y, LINE_SHRINKS, 1);
            break;
        case MR_DARK_THROWS_DISARM:
            fire_line_place(from_x, from_y, LINE_TAKES_FIST, 1);
            break;
        case MR_DARK_THROWS_PAIR_1:
            fire_lines_thrown_at_once = 2;
            fire_line_place(from_x, from_y, LINE_PAIR_1, 3);
            fire_line_place(from_x, from_y, LINE_PAIR_1, 5);
            break;
        case MR_DARK_THROWS_PAIR_2:
            fire_lines_thrown_at_once = 2;
            fire_line_place(from_x, from_y, LINE_PAIR_2, 1);
            fire_line_place(from_x, from_y, LINE_PAIR_2, 4);
            break;
        case MR_DARK_THROWS_PAIR_3:
            fire_lines_thrown_at_once = 2;
            fire_line_place(from_x, from_y, LINE_PAIR_3, 1);
            fire_line_place(from_x, from_y, LINE_PAIR_3, 2);
            break;
        }
    } else if (o->state == 0 && o->step == MR_DARK_THROWS_ECHO) {
        if (o->frame == 0) {
            if (frame_divider[OBJECT_STEP(o).timing >> 4] == 0) {
                sparkle_show_five_on_object(o);
                o->flags |= OBJ_ACTIVE | OBJ_ALIVE | OBJ_FLIP;
            }
        } else if (o->frame == THROWING_FRAME) {
            object_part_box(o, THROWING_PART, &x, &y, &w, &h);
            from_x = x + (w >> 1) - THROWN_LEFT;
            from_y = y + (h >> 1) - THROWN_UP;
            fire_line_dx = -2;
            fire_line_dy = 0;
            fire_line_place(from_x, from_y, LINE_MAKES_ECHO, 1);
        }
    } else if (o->state == 0 && o->step == MR_DARK_WATCHES_ROUNDS) {
        last_fight_run_rounds(o);
    } else if (o->state == 0
               && (o->step == MR_DARK_HOLDER_LOW || o->step == MR_DARK_HOLDER_RISES
                   || o->step == MR_DARK_HOLDER_HIGH || o->step == MR_DARK_HOLDER_SINKS
                   || o->step == MR_DARK_HOLDER_GONE)) {
        last_fight_run_fist_holder(o);
    }
}

void last_fight_take_hit(Object *o) {
    if (o->state == 0 && (o->step == MR_DARK_VULNERABLE || o->step == MR_DARK_VULNERABLE_2) && o->layer != 0) {
        if (--o->hit_points == 0)
            object_set_state_and_step(o, 0, MR_DARK_LEAVES);
    }
}

void last_fight_begin_throw(Object *o) {
    if (o->state == 0) {
        if (o->step == MR_DARK_WAITS_WALK)
            object_set_step(o, MR_DARK_THROWS_WALK);
        if (o->step == MR_DARK_WAITS_SWAP)
            object_set_step(o, MR_DARK_THROWS_SWAP);
        if (o->step == MR_DARK_WAITS_SHRINK)
            object_set_step(o, MR_DARK_THROWS_SHRINK);
        if (o->step == MR_DARK_WAITS_DISARM)
            object_set_step(o, MR_DARK_THROWS_DISARM);
    }
}

/* Only the head of a line has a hit point. Every second frame the head places the next ball and gives the point up.
   The offset between balls turns toward the player by at most one pixel per ball and axis, so the line curves and
   can be dodged. */
void fire_line_grow(Object *o) {
    Object *echo;
    s16 dx;
    s16 dy;
    s16 length;

    if (o->hit_points == 0)
        return;
    if (o->step == LINE_UNTIL_LEVEL_ENDS) {
        /* dx and dy are uninitialized on this path. */
        if (level_ending == 1)
            o->hit_points = 0;
    } else if (o->step == LINE_MAKES_ECHO) {
        /* This line heads for where the player stood when it was thrown. Its first ball (timer 1) starts the echo
           there and restarts the recording that the echo plays back. The line ends once the echo has played 25
           frames. */
        echo = &level_objects.list[player_echo_id];
        if (o->timer == 1) {
            o->timer = 0;
            echo->flags &= (u8)~OBJ_FLIP;
            echo->hit_points = -2;
            object_set_state_and_step(echo, 0, 0);
            echo->x = 0;
            echo->y = 0;
            echo->start_x = player.x;
            echo->start_y = player.y;
            echo->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            echo->layer = 0;
            player_record_full = 0;
            player_record_index = 0;
            player_replay_pos = 0;
        }
        dx = echo->start_x + echo->offset_x - (o->x + o->offset_x);
        dy = echo->start_y + echo->offset_y - (o->y + o->offset_y);
        if (player_record_full == 1 && player_replay_pos == 25)
            o->hit_points = 0;
    } else {
        /* Aims at the middle of his body, or at his feet in the low posture. */
        o->timer = 0;
        dx = player.x + player.offset_x - (o->x + o->offset_x);
        if (OBJECT_STEP(&player).flags & STEP_LOW)
            dy = player.y + player.offset_y - (o->y + o->offset_y);
        else
            dy = player.y + player.own_5E[0] + ((player.offset_y - player.own_5E[0]) >> 1) - (o->y + o->offset_y);
    }
    /* Balls are 16 pixels apart, measured as |dx| + |dy|. */
    length = ABS(dx) + ABS(dy);
    if (length > 0) {
        dx = signed_shift_left(dx, 4) / length;
        dy = signed_shift_left(dy, 4) / length;
    }
    if (frame_divider[2] != 0)
        return;
    fire_line_dx += SIGN(dx - fire_line_dx);
    fire_line_dy += SIGN(dy - fire_line_dy);
    fire_line_place(o->x + fire_line_dx, o->y + fire_line_dy, o->step, o->timer);
    o->hit_points = 0;
}

void fire_line_touch_player(Object *o) {
    if (o->hit_points == 0)
        return;
    if (o->state == 0 && o->step == LINE_MAKES_ECHO)
        return;
    o->hit_points = 0;
    switch (o->step) {
    case LINE_FORCES_WALK:
        player_abilities[1] = (player_abilities[1] & ~FORCED_WALK) | FORCED_WALK_BEGIN;
        break;
    case LINE_SWAPS_SIDES:
        sparkle_show_at_object(&player);
        player_abilities[1] &= ~SIDES_SWAPPED;
        player_toggle_followers();
        break;
    case LINE_SHRINKS:
        sparkle_show_at_object(&player);
        player_toggle_small_form();
        break;
    case LINE_TAKES_FIST:
        sparkle_show_at_object(&player);
        player_abilities[0] &= ~CAN_THROW_FIST;
        break;
    }
}

/* Takes a free ball or, if all are in use, the one furthest into its animation. timer only matters to the echo line,
   where 1 marks the first ball. */
void fire_line_place(s16 x, s16 y, u8 step, s16 timer) {
    Object *o;
    s16 found;
    s16 i;
    s16 count;
    s16 oldest;
    s16 highest_frame;

    o = level_objects.list;
    count = level_objects.count;
    found = 0;
    i = 0;
    do {
        if (o->type == TYPE_FIRE_LINE && !(o->flags & OBJ_ACTIVE))
            found = 1;
        o++;
        i++;
        if (found)
            break;
    } while (i < count);
    if (found) {
        o--;
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->x = x;
        o->y = y;
        o->hit_points = 1;
        o->timer = timer;
        o->own_3C = 0;
        object_set_state_and_step(o, 0, step);
        o->frame = 0;
    } else {
        highest_frame = 0;
        o = level_objects.list;
        i = 0;
        oldest = 0;
        do {
            if (o->type == TYPE_FIRE_LINE && o->frame > highest_frame) {
                oldest = i;
                highest_frame = o->frame;
            }
            i++;
            o++;
        } while (i < count);
        o = &level_objects.list[oldest];
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->x = x;
        o->y = y;
        o->hit_points = 1;
        o->timer = timer;
        o->own_3C = 0;
        object_set_state_and_step(o, 0, step);
        o->frame = 0;
    }
}

void fist_holder_place_low(void) {
    Object *holder;

    if (fist_holder_id == -1)
        return;
    holder = &level_objects.list[fist_holder_id];
    holder->start_x = holder->x = fist_holder_x;
    holder->start_y = holder->y = fist_holder_low_y;
}

void fist_holder_place_high(u8 with_fist) {
    Object *holder;
    Object *fist;

    if (fist_holder_id == -1)
        return;
    holder = &level_objects.list[fist_holder_id];
    holder->x = fist_holder_x;
    holder->y = fist_holder_high_y;
    if (with_fist) {
        fist = &level_objects.list[fist_id];
        object_set_state_and_step(fist, FIST_HELD_STATE, FIST_HELD_STEP);
        fist->x = holder->x + holder->offset_x - fist->offset_x;
        fist->y = FIST_Y_ON_HOLDER(holder, fist);
        fist->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    }
}

/* Low is level with Mr Dark. High leaves the end of the rope 148 pixels above his feet. */
void fist_holder_set_places(Object *o) {
    Object *holder;

    fist_holder_x = 0;
    fist_holder_low_y = o->y;
    fist_holder_high_y = camera_y - 184;
    if (fist_holder_id != -1) {
        holder = &level_objects.list[fist_holder_id];
        fist_holder_high_y = o->y + o->offset_y - (holder->offset_y + 184) + 36;
    }
}

/* Every part first puts Mr Dark on the ground of the last screen, even if he is moved away right after, because the
   rope's positions are derived from his. */
void last_fight_begin_first_part(Object *o) {
    Object *holder;

    last_fight_phase = LAST_FIGHT_FIST_HOLDER;
    arena_x_min = arena_x_max = 0;
    arena_y_min = arena_y_max = camera_y;
    type_flags[o->type].is_boss = 0;
    hit_point_bar_on = 0;
    o->own_3C = 0;
    player_abilities[0] &= ~CAN_THROW_FIST;
    last_fight_place_on_last_screen(o);
    fist_holder_set_places(o);
    if (fist_holder_id != -1) {
        holder = &level_objects.list[fist_holder_id];
        holder->own_3C = 3;
        holder->timer = SETTLE_FRAMES;
    }
    fist_holder_place_low();
    object_set_state_and_step(o, 0, MR_DARK_HOLDER_LOW);
}

/* The rope is already up here, and trail_scene_begin swaps Mr Dark for an object of TYPE_MR_DARK. */
void last_fight_begin_second_part(Object *o) {
    last_fight_phase = LAST_FIGHT_TRAILS;
    arena_x_min = arena_x_max = 0;
    arena_y_min = arena_y_max = camera_y;
    type_flags[o->type].is_boss = 0;
    hit_point_bar_on = 0;
    last_fight_place_on_last_screen(o);
    fist_holder_set_places(o);
    fist_holder_place_high(1);
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->own_3C = 0;
    trail_scene_begin(o);
}

/* Mr Dark waits above the screen and runs the rounds from there. */
void last_fight_begin_third_part(Object *o) {
    last_fight_phase = LAST_FIGHT_ROUNDS;
    arena_x_min = arena_x_max = 0;
    arena_y_min = arena_y_max = camera_y;
    type_flags[o->type].is_boss = 0;
    hit_point_bar_on = 0;
    last_fight_place_on_last_screen(o);
    fist_holder_set_places(o);
    fist_holder_place_high(0);
    o->start_x = o->x = 0;
    o->start_y = o->y = camera_y - o->offset_y - 20;
    o->speed_x = 0;
    o->speed_y = 0;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->own_3C = 0;
    object_set_state_and_step(o, 0, MR_DARK_WATCHES_ROUNDS);
    last_fight_round_number = 0;
    last_fight_round_case = last_fight_round_order[0];
}

void last_fight_end(Object *o) {
    last_fight_phase = LAST_FIGHT_OVER;
    arena_x_min = arena_x_max = 0;
    arena_y_min = arena_y_max = camera_y;
    type_flags[o->type].is_boss = 0;
    hit_point_bar_on = 0;
    last_fight_place_on_last_screen(o);
    fist_holder_set_places(o);
    fist_holder_place_high(0);
    if (player_abilities[1] & IS_SMALL) {
        sparkle_show_at_object(&player);
        player_toggle_small_form();
    }
    o->start_x = o->x = 0;
    o->start_y = o->y = camera_y - o->offset_y - 20;
    o->own_3C = 0;
    o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    level_ending = 1;
    progress_flags[0] |= MR_DARK_DEFEATED;
    backdrop_start_flash();
    memcpy((void *)EXPLOSION_PICTURE_MEMORY, explosion_picture, sizeof(explosion_picture));
}

void never_drawn_hide(Object *o) {
    o->layer = 0;
}
