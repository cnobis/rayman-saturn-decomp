/* Part 2 of the last fight. trail_scene_update runs it on an object of TYPE_MR_DARK that stands in for the Mr Dark of
   the other parts.

   He sends out pairs of trails. A trail is a row of glowing balls that grows at the head like the fire lines in
   last_fight.c. Most weave across the screen to the left edge. One pair lands at the two sides and lights a flame on
   each. From then on the flames cross the ground by their scripts and take turns with more trails. After a text has
   scrolled by, two small flying creatures bring the player his fist, and touching them starts part 3. */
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
#include "menus.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "script.h"
#include "text.h"

/* trail_scene_phase */
enum {
    SCENE_FIRST_TRAILS,
    SCENE_LANDING_TRAILS, /* this pair lights the flames */
    SCENE_FLAMES_MOVE,
    SCENE_SECOND_TRAILS,
    SCENE_FLAMES_MOVE_AGAIN, /* resumes the scripts at another label */
    SCENE_THIRD_TRAILS,
    SCENE_FOURTH_TRAILS, /* trails and flames at the same time */
    SCENE_TEXT,
    SCENE_LEFT_FLAME_MOVES,
    SCENE_FIST_COMES_BACK, /* waits for the player to take the fist */
    SCENE_FLAMES_GO_OUT,
    SCENE_MR_DARK_LEAVES,
    SCENE_OVER
};

/* Mr Dark's steps in state 0 */
enum {
    MR_DARK_SENDS_WEAVING = 30,
    MR_DARK_SENDS_LANDING = 31,
    MR_DARK_AFTER_TEXT = 32,
    MR_DARK_SHOWS_TEXT = 33,
    MR_DARK_LEAVES = 34,
    MR_DARK_BEGINS = 38
};

/* Steps of a ball */
enum {
    PIECE_WEAVES = 35,
    PIECE_WEAVES_2 = 36,
    PIECE_LANDS = 37
};

/* timer of a ball is the trail it belongs to. In the landing pair the first trail goes right. */
enum {
    SECOND_TRAIL,
    FIRST_TRAIL
};

/* trail_round_state */
enum {
    TRAILS_DUE,
    TRAILS_UNDER_WAY,
    TRAILS_GONE /* one of the two has left the screen */
};

/* trail_flames_state */
enum {
    FLAMES_DUE,
    FLAMES_ON_THEIR_WAY,
    FLAMES_BURN /* at least one is lit */
};

/* Steps of a flame */
enum {
    FLAME_GOES_OUT = 4,
    FLAME_OUT = 5
};

/* Both scripts have run out. */
#define FLAMES_REST                                                  \
    (level_objects.list[trail_left_flame_id].command == COMMAND_NONE \
     && level_objects.list[trail_right_flame_id].command == COMMAND_NONE)

/* 1/16 pixel per frame */
#define WEAVE_SPEED 76

/* own_3C is 1 once a carrier has reached the fist. */
#define OTHER_CARRIER(o) level_objects.list[(o)->own_3E]

extern s16 trail_scene_phase;
extern Object *trail_scene_replaced_object; /* the Mr Dark of parts 1 and 3 */
extern u8 trail_scene_fist_returned;        /* 1 when the player has the fist, 2 when he cheers */

extern u8 trail_round_state;
extern s16 first_trail_head_x; /* weaving trails only */
extern s16 first_trail_head_y;
extern s16 second_trail_head_x;
extern s16 second_trail_head_y;
/* 1/16 pixel per frame for a weaving trail. For a landing trail, the offset between two balls in pixels. */
extern s16 first_trail_speed_x;
extern s16 first_trail_speed_y;
extern s16 second_trail_speed_x;
extern s16 second_trail_speed_y;
extern u8 first_trail_speed_rising;
extern u8 second_trail_speed_rising;

extern u8 trail_flames_state;
extern s16 trail_left_flame_id;  /* TYPE_TRAIL_FLAME */
extern s16 trail_right_flame_id; /* TYPE_TRAIL_FLAME_2 */

extern u8 trail_scene_text[28];
extern u8 trail_scene_text_buffer[100];
extern u8 trail_scene_text_passes; /* 0 before, 1 while it scrolls, 2 after */
extern s16 trail_scene_text_x;
extern s16 trail_scene_text_y;
extern s16 trail_scene_text_speed_y; /* 1/16 pixel per frame */
extern u16 trail_scene_text_wave;    /* phase of the wave through the letters */

extern s16 first_carrier_target_x;
extern s16 first_carrier_target_y;
extern s16 second_carrier_target_x;
extern s16 second_carrier_target_y;

void trail_piece_add(s16 x, s16 y, u8 step, s16 trail);
void trail_scene_light_flame(s16 trail);
void fist_carriers_bring_in(void);

void trail_scene_begin(Object *o) {
    Object *stand_in;
    s16 count;
    s16 i;

    i = 0;
    stand_in = level_objects.list;
    count = level_objects.count;
    for (; i < count; stand_in++, i++) {
        if (stand_in->type == TYPE_MR_DARK && !(stand_in->flags & OBJ_ACTIVE)) {
            stand_in->start_x = stand_in->x = o->x;
            stand_in->start_y = stand_in->y = o->y;
            stand_in->speed_y = stand_in->speed_x = 0;
            stand_in->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_set_state_and_step(stand_in, 0, MR_DARK_BEGINS);
            trail_scene_replaced_object = o;
            o->flags &= ~OBJ_ALIVE;
            trail_scene_replaced_object->flags &= ~OBJ_ACTIVE;
            trail_scene_phase = SCENE_FIRST_TRAILS;
            break;
        }
    }
}

/* Called by the status display. It returns nothing. */
s32 trail_scene_draw_text(void) {
    if (trail_scene_text_shown != 0) {
        D_0608FB2C = 1;
        /* text_draw_wave has no sixth parameter. */
        UNDECLARED(text_draw_wave)(trail_scene_text_buffer, trail_scene_text_x, trail_scene_text_y,
                                             trail_scene_text_wave, 2, 10);
        if (game_paused == 0)
            trail_scene_text_wave += 3;
    }
}

INCLUDE_ASM(main, trail_scene_text);

void trail_scene_update(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 from_x;
    s16 from_y;

    if (o->state == 0 && o->step == MR_DARK_BEGINS) {
        trail_round_state = TRAILS_DUE;
        trail_flames_state = FLAMES_DUE;
        trail_scene_phase = SCENE_FIRST_TRAILS;
        player_abilities[0] &= ~CAN_THROW_FIST;
        trail_scene_text_shown = 0;
        arena_x_min = arena_x_max = 0;
        player_abilities[1] &= ~IS_UNHURT;
        trail_scene_replaced_object->flags &= ~OBJ_ALIVE;
        trail_scene_replaced_object->flags &= ~OBJ_ACTIVE;
        trail_scene_fist_returned = 0;
    }
    switch (trail_scene_phase) {
    case SCENE_FIRST_TRAILS:
        if (trail_round_state == TRAILS_DUE) {
            backdrop_reset();
            trail_round_state = TRAILS_UNDER_WAY;
            object_set_step(o, MR_DARK_SENDS_WEAVING);
        } else if (trail_round_state == TRAILS_GONE) {
            trail_scene_phase = SCENE_LANDING_TRAILS;
        }
        break;
    case SCENE_LANDING_TRAILS:
        if (trail_flames_state == FLAMES_DUE) {
            trail_flames_state = FLAMES_ON_THEIR_WAY;
            object_set_step(o, MR_DARK_SENDS_LANDING);
        } else if (trail_flames_state == FLAMES_BURN) {
            if (FLAMES_REST) {
                script_go_to_label(&level_objects.list[trail_right_flame_id], 2, 1);
                script_go_to_label(&level_objects.list[trail_left_flame_id], 2, 1);
                trail_scene_phase = SCENE_FLAMES_MOVE;
            }
        }
        break;
    case SCENE_FLAMES_MOVE:
        if (FLAMES_REST) {
            trail_scene_phase = SCENE_SECOND_TRAILS;
            trail_round_state = TRAILS_DUE;
        }
        break;
    case SCENE_SECOND_TRAILS:
        if (trail_round_state == TRAILS_DUE) {
            trail_round_state = TRAILS_UNDER_WAY;
            object_set_step(o, MR_DARK_SENDS_WEAVING);
        } else if (trail_round_state == TRAILS_GONE) {
            trail_scene_phase = SCENE_FLAMES_MOVE_AGAIN;
        }
        break;
    case SCENE_FLAMES_MOVE_AGAIN:
        script_go_to_label(&level_objects.list[trail_right_flame_id], 3, 1);
        script_go_to_label(&level_objects.list[trail_left_flame_id], 3, 1);
        trail_scene_phase = SCENE_THIRD_TRAILS;
        break;
    case SCENE_THIRD_TRAILS:
        if (FLAMES_REST) {
            if (trail_round_state == TRAILS_DUE) {
                trail_round_state = TRAILS_UNDER_WAY;
                object_set_step(o, MR_DARK_SENDS_WEAVING);
            } else if (trail_round_state == TRAILS_GONE) {
                trail_scene_phase = SCENE_FOURTH_TRAILS;
                trail_round_state = TRAILS_DUE;
            }
        } else {
            trail_round_state = TRAILS_DUE;
        }
        break;
    case SCENE_FOURTH_TRAILS:
        if (trail_round_state == TRAILS_DUE) {
            script_go_to_label(&level_objects.list[trail_right_flame_id], 2, 1);
            script_go_to_label(&level_objects.list[trail_left_flame_id], 2, 1);
            trail_round_state = TRAILS_UNDER_WAY;
            object_set_step(o, MR_DARK_SENDS_WEAVING);
        } else if (trail_round_state == TRAILS_GONE) {
            if (FLAMES_REST) {
                trail_scene_phase = SCENE_TEXT;
                trail_round_state = TRAILS_DUE;
            }
        }
        break;
    case SCENE_TEXT:
        if (o->step != MR_DARK_SHOWS_TEXT) {
            object_set_step(o, MR_DARK_SHOWS_TEXT);
            trail_scene_text_passes = 0;
            trail_scene_text_shown = 1;
        } else if (trail_scene_text_passes == 2) {
            object_set_step(o, MR_DARK_AFTER_TEXT);
            trail_scene_phase = SCENE_LEFT_FLAME_MOVES;
            trail_scene_text_shown = 0;
        }
        break;
    case SCENE_LEFT_FLAME_MOVES:
        script_go_to_label(&level_objects.list[trail_left_flame_id], 4, 1);
        trail_scene_phase = SCENE_FIST_COMES_BACK;
        first_carrier_target_x = -1; /* the carriers have not come yet */
        break;
    case SCENE_FIST_COMES_BACK:
        if (player_abilities[0] & CAN_THROW_FIST) {
            trail_scene_phase = SCENE_FLAMES_GO_OUT;
        } else if (first_carrier_target_x == -1 && level_objects.list[trail_left_flame_id].speed_x == 4) {
            /* The left flame moving right at 4 is the cue in its script. */
            fist_carriers_bring_in();
            first_carrier_target_x = level_objects.list[fist_id].x + 64;
            first_carrier_target_y = level_objects.list[fist_id].y + 50;
            second_carrier_target_x = level_objects.list[fist_id].x + 48;
            second_carrier_target_y = level_objects.list[fist_id].y + 50;
        }
        break;
    case SCENE_FLAMES_GO_OUT:
        object_set_state_and_step(&level_objects.list[trail_left_flame_id], 0, FLAME_GOES_OUT);
        object_set_state_and_step(&level_objects.list[trail_right_flame_id], 0, FLAME_GOES_OUT);
        trail_scene_phase = SCENE_MR_DARK_LEAVES;
        break;
    case SCENE_MR_DARK_LEAVES:
        /* The player cheers as soon as he stands on ground. own_40 is the map cell at his feet. */
        if (trail_scene_fist_returned == 1 && tile_flags[level_map.map[player.own_40 * 4 + 2]].is_ground
            && !(player.state == PLAYER_SPECIAL && player.step == MOVE_LEVEL_DONE)) {
            trail_scene_fist_returned = 2;
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LEVEL_DONE);
            player.speed_x = 0;
            player.speed_y = 0;
        }
        if (!(level_objects.list[trail_left_flame_id].flags & OBJ_ACTIVE)
            && !(o->state == 0 && o->step == MR_DARK_LEAVES) && !(o->state == 2 && o->step == 1)
            && !(player.state == PLAYER_SPECIAL && player.step == MOVE_LEVEL_DONE) && trail_scene_fist_returned == 2) {
            trail_scene_fist_returned = 0;
            trail_scene_glow_dying = 1;
            object_set_state_and_step(o, 0, MR_DARK_LEAVES);
        } else if (o->frame == 4) {
            if (o->state == 0) {
                if (o->step == MR_DARK_LEAVES) {
                    o->speed_y = -4;
                    trail_scene_phase = SCENE_OVER;
                    last_fight_begin_third_part(trail_scene_replaced_object);
                }
            }
        }
        break;
    }
    if (o->state == 0) {
        switch (o->step) {
        case MR_DARK_SENDS_LANDING:
            if (o->frame == THROWING_FRAME) {
                object_part_box(o, THROWING_PART, &x, &y, &w, &h);
                from_x = x + (w >> 1) - THROWN_LEFT;
                from_y = y + (h >> 1) - THROWN_UP;
                first_trail_speed_x = second_trail_speed_x = 0;
                first_trail_speed_y = second_trail_speed_y = -15;
                trail_piece_add(from_x, from_y, PIECE_LANDS, FIRST_TRAIL);
                trail_piece_add(from_x, from_y, PIECE_LANDS, SECOND_TRAIL);
            }
            break;
        case MR_DARK_SENDS_WEAVING:
            if (o->frame == THROWING_FRAME) {
                object_part_box(o, THROWING_PART, &x, &y, &w, &h);
                first_trail_head_x = second_trail_head_x = x + (w >> 1) - THROWN_LEFT;
                first_trail_head_y = second_trail_head_y = y + (h >> 1) - THROWN_UP;
                first_trail_speed_x = second_trail_speed_x = -16;
                first_trail_speed_y = WEAVE_SPEED;
                second_trail_speed_y = -WEAVE_SPEED;
                first_trail_speed_rising = 0;
                second_trail_speed_rising = 1;
                trail_piece_add(second_trail_head_x, second_trail_head_y, PIECE_WEAVES, FIRST_TRAIL);
                trail_piece_add(second_trail_head_x, second_trail_head_y, PIECE_WEAVES, SECOND_TRAIL);
            }
            break;
        case MR_DARK_SHOWS_TEXT:
            /* The text drops in from above the screen, slows down, turns and rises out again. */
            if (trail_scene_text_passes == 0) {
                memcpy(trail_scene_text_buffer, trail_scene_text, 27);
                trail_scene_text_x = 160;
                trail_scene_text_y = -10;
                trail_scene_text_speed_y = 40;
                trail_scene_text_wave = 0;
                trail_scene_text_passes = 1;
            } else if (trail_scene_text_y < -20) {
                trail_scene_text_passes++;
                trail_scene_text_wave = 0;
                trail_scene_text_shown = 0;
                trail_scene_text_x = 160;
                trail_scene_text_y = -10;
                trail_scene_text_speed_y = 40;
            } else {
                trail_scene_text_y += signed_shift_right(trail_scene_text_speed_y, 4);
                /* slower around the turn */
                if (trail_scene_text_speed_y != 0) {
                    if (frame_divider[4] == 0)
                        trail_scene_text_speed_y--;
                } else if (frame_divider[6] == 0)
                    trail_scene_text_speed_y--;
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
    } else {
        backdrop_reset();
    }
}

/* Only the head has a hit point. On frame 1 it places the next ball and hands the point over. */
void trail_piece_update(Object *o) {
    s16 dx;
    s16 dy;
    s16 distance;
    s16 ground_y;
    s32 shift;

    if (o->hit_points == 0)
        return;
    if (o->step == PIECE_WEAVES || o->step == PIECE_WEAVES_2) {
        if (o->x < -o->offset_x) {
            trail_round_state = TRAILS_GONE;
            o->hit_points = 0;
            return;
        }
        if (o->timer != SECOND_TRAIL) {
            if (first_trail_speed_rising) {
                if ((first_trail_speed_y += 3) > WEAVE_SPEED)
                    first_trail_speed_rising = 0;
            } else {
                if ((first_trail_speed_y -= 3) < -WEAVE_SPEED)
                    first_trail_speed_rising = 1;
            }
            first_trail_head_x = signed_shift_right(first_trail_speed_x, 4) + first_trail_head_x;
            first_trail_head_y = signed_shift_right(first_trail_speed_y, 4) + first_trail_head_y;
            if (o->frame != 1)
                return;
            trail_piece_add(first_trail_head_x, first_trail_head_y, o->step, o->timer);
        } else {
            if (second_trail_speed_rising) {
                if ((second_trail_speed_y += 3) > WEAVE_SPEED)
                    second_trail_speed_rising = 0;
            } else {
                if ((second_trail_speed_y -= 3) < -WEAVE_SPEED)
                    second_trail_speed_rising = 1;
            }
            second_trail_head_x = signed_shift_right(second_trail_speed_x, 4) + second_trail_head_x;
            second_trail_head_y = signed_shift_right(second_trail_speed_y, 4) + second_trail_head_y;
            if (o->frame != 1)
                return;
            trail_piece_add(second_trail_head_x, second_trail_head_y, o->step, o->timer);
        }
    } else {
        if (o->step != PIECE_LANDS)
            return;
        /* Heads for the ground at x 240 or 5. */
        if (o->timer != SECOND_TRAIL)
            dx = 240 - (o->x + o->offset_x);
        else
            dx = 5 - (o->x + o->offset_x);
        ground_y = object_ground_y(o);
        dy = ground_y - (o->y + o->offset_y);
        distance = ABS(dx) + ABS(dy);
        if (distance <= 9) {
            o->hit_points = 0;
            trail_scene_light_flame(o->timer);
            return;
        }
        if (distance > 0) {
            dx = signed_shift_left(dx, 4) / distance;
            shift = 4; /* the constant alone compiles differently */
            dy = signed_shift_left(dy, shift) / distance;
        }
        if (o->frame != 1)
            return;
        if (o->timer != SECOND_TRAIL) {
            first_trail_speed_x += SIGN(dx - first_trail_speed_x);
            first_trail_speed_y += SIGN(dy - first_trail_speed_y);
            trail_piece_add(o->x + first_trail_speed_x, o->y + first_trail_speed_y, o->step, o->timer);
        } else {
            second_trail_speed_x += SIGN(dx - second_trail_speed_x);
            second_trail_speed_y += SIGN(dy - second_trail_speed_y);
            trail_piece_add(o->x + second_trail_speed_x, o->y + second_trail_speed_y, o->step, o->timer);
        }
    }
    o->hit_points = 0;
}

/* Picks a ball round robin: the first free one behind one that is in use, else the first free one. If none is free
   the trail ends here, because the caller gives up its hit point anyway. */
void trail_piece_add(s16 x, s16 y, u8 step, s16 trail) {
    Object *o;
    Object *first;
    s16 found;
    s16 i;
    s16 count;

    o = level_objects.list;
    count = level_objects.count;
    found = 0;
    i = 0;
    do {
        if (o->type == TYPE_TRAIL_PIECE && !(o->flags & OBJ_ACTIVE))
            found = 1;
        o++;
        i++;
        if (found)
            break;
    } while (i < count);
    o--;
    if (found) {
        first = o;
        found = 0;
        do {
            if (o->type == TYPE_TRAIL_PIECE && (o->flags & OBJ_ACTIVE))
                found = 1;
            o++;
            i++;
            if (found)
                break;
        } while (i < count);
        o--;
        if (found) {
            found = 0;
            do {
                if (o->type == TYPE_TRAIL_PIECE && !(o->flags & OBJ_ACTIVE))
                    found = 1;
                o++;
                i++;
                if (found)
                    break;
            } while (i < count);
            o--;
            if (!found) {
                found = 1;
                o = first;
            }
        } else {
            found = 1;
            o = first;
        }
    }
    if (found) {
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->x = x;
        o->y = y;
        o->hit_points = 1;
        o->timer = trail;
        o->own_3C = 0;
        object_set_state_and_step(o, 0, step);
    }
}

void trail_flame_update(Object *o) {
    if (o->state == 0 && o->step == FLAME_OUT)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    else
        object_follow_command(o);
}

/* The ground is searched from y 100 down. */
void trail_scene_light_flame(s16 trail) {
    Object *o;
    s16 count;
    s16 i;

    i = 0;
    o = level_objects.list;
    count = level_objects.count;
    for (; i < count; o++, i++) {
        if (trail == SECOND_TRAIL && o->type == TYPE_TRAIL_FLAME && !(o->flags & OBJ_ACTIVE)) {
            o->layer = 4;
            o->x = 5 - o->offset_x;
            o->start_x = o->x;
            o->start_y = o->y = 100;
            o->start_y = o->y = object_ground_y(o) - o->offset_y;
            o->speed_x = 0;
            o->speed_y = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            trail_left_flame_id = o->id;
            trail_flames_state = FLAMES_BURN;
            return;
        }
        if (trail == FIRST_TRAIL && o->type == TYPE_TRAIL_FLAME_2 && !(o->flags & OBJ_ACTIVE)) {
            o->layer = 4;
            o->x = 240 - o->offset_x;
            o->start_x = o->x;
            o->start_y = o->y = 100;
            o->start_y = o->y = object_ground_y(o) - o->offset_y;
            o->speed_x = 0;
            o->speed_y = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            trail_right_flame_id = o->id;
            trail_flames_state = FLAMES_BURN;
            return;
        }
    }
}

/* The first carrier comes from the right with 0 hit points, the second from the left with 1. Nothing hurts them, the
   number only tells them apart. */
void fist_carriers_bring_in(void) {
    Object *o;
    s16 count;
    s16 first;
    s16 first_found;
    s16 i;

    first = -1;
    first_found = 0;
    i = 0;
    o = level_objects.list;
    count = level_objects.count;
    for (; i < count; o++, i++) {
        if (!first_found && o->type == TYPE_FIST_CARRIER && !(o->flags & OBJ_ACTIVE)) {
            o->layer = 4;
            o->x = 320;
            o->start_x = 320;
            o->start_y = o->y = camera_y + 100;
            o->speed_x = 0;
            o->speed_y = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->hit_points = 0;
            o->own_3C = 0;
            first = i;
            first_found = 1;
        } else if (first_found && o->type == TYPE_FIST_CARRIER && !(o->flags & OBJ_ACTIVE)) {
            o->layer = 4;
            o->x = -20;
            o->start_x = -20;
            o->start_y = o->y = camera_y + 100;
            o->speed_x = 0;
            o->speed_y = 0;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->hit_points = 1;
            o->own_3C = 0;
            o->own_3E = first;
            level_objects.list[first].own_3E = i;
            return;
        }
    }
}

/* Both fly to the fist first. Once both have it they carry it to the player and hover around him until he touches
   one of them, then leave through the top. */
void fist_carrier_update(Object *o) {
    Object *fist;
    s16 dx, dy, distance;

    fist = &level_objects.list[fist_id];
    if (o->hit_points == 0) {
        dx = first_carrier_target_x - (o->x + o->offset_x);
        dy = first_carrier_target_y - (o->y + o->offset_y);
    } else {
        dx = second_carrier_target_x - (o->x + o->offset_x);
        dy = second_carrier_target_y - (o->y + o->offset_y);
    }
    if (o->own_3C != 0 && OTHER_CARRIER(o).own_3C != 0) {
        /* The fist hangs halfway between them, or at the only one left. */
        if ((o->flags & OBJ_ACTIVE) && (OTHER_CARRIER(o).flags & OBJ_ACTIVE)) {
            fist->x = ((o->x + o->offset_x + OTHER_CARRIER(o).x + OTHER_CARRIER(o).offset_x) >> 1) - fist->offset_x;
            fist->y = ((o->y + o->offset_y + OTHER_CARRIER(o).y + OTHER_CARRIER(o).offset_y) >> 1) - fist->offset_y;
        } else if (o->flags & OBJ_ACTIVE) {
            fist->x = o->x + o->offset_x - fist->offset_x;
            fist->y = o->y + o->offset_y - fist->offset_y;
        } else if (OTHER_CARRIER(o).flags & OBJ_ACTIVE) {
            fist->x = OTHER_CARRIER(o).x + OTHER_CARRIER(o).offset_x - fist->offset_x;
            fist->y = OTHER_CARRIER(o).y + OTHER_CARRIER(o).offset_y - fist->offset_y;
        }
        first_carrier_target_x = player.x + player.offset_x + (o->offset_x >> 1);
        first_carrier_target_y = player.y + (player.offset_y >> 1);
        second_carrier_target_x = player.x + player.offset_x - (o->offset_x >> 1);
        second_carrier_target_y = player.y + (player.offset_y >> 1);
    } else if (!(player_abilities[0] & CAN_THROW_FIST)) {
        first_carrier_target_x = level_objects.list[fist_id].x + 64;
        first_carrier_target_y = level_objects.list[fist_id].y + 50;
        second_carrier_target_x = level_objects.list[fist_id].x + 48;
        second_carrier_target_y = level_objects.list[fist_id].y + 50;
    }
    distance = ABS(dx) + ABS(dy);
    /* Don't wait for a carrier that is gone. */
    if (distance <= 1 && o->own_3C == 0) {
        o->own_3C = 1;
        if (!(OTHER_CARRIER(o).flags & OBJ_ACTIVE))
            OTHER_CARRIER(o).own_3C = 1;
    }
    if (distance > 0) {
        dx = signed_shift_left(dx, 5) / distance;
        dy = signed_shift_left(dy, 5) / distance;
    }
    /* 1/16 pixel per frame. The limit of 40 is never reached, dx and dy are at most 32 here. */
    o->speed_y = MAX(-40, MIN(40, o->speed_y + SIGN(dy - o->speed_y)));
    o->speed_x = MAX(-40, MIN(40, o->speed_x + SIGN(dx - o->speed_x)));
    if (o->speed_x > 0 && !(o->flags & OBJ_FLIP))
        ((ObjectFlags *)&o->flags_base)->flip = 1;
    else if (o->speed_x < 0 && (o->flags & OBJ_FLIP))
        ((ObjectFlags *)&o->flags_base)->flip = 0;
    if (o->y < camera_y - 200)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
}

void fist_carrier_give_fist(Object *o) {
    Object *fist;

    if (!o->own_3C)
        return;
    if (!OTHER_CARRIER(o).own_3C)
        return;
    fist = &level_objects.list[fist_id];
    player_abilities[0] |= CAN_THROW_FIST;
    o->own_3C = 0;
    OTHER_CARRIER(o).own_3C = 0;
    first_carrier_target_x = 10;
    first_carrier_target_y = camera_y - 200;
    second_carrier_target_x = 300;
    second_carrier_target_y = first_carrier_target_y;
    sparkle_show_at_object(fist);
    ((ObjectFlags *)&fist->flags_base)->active = 0;
    ((ObjectFlags *)&fist->flags_base)->alive = 0;
    trail_scene_fist_returned = 1;
    fist->start_step = FIST_STRONG_1;
}
