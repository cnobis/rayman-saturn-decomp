/* Mr Sax in his three levels.

   His notes are in mr_sax_notes.c. The two files share mr_sax_state: this one sets the point where a note comes out and
   the box where a blue note hurts him, and a note that hits sets hit_status for the next frame. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "mr_sax.h"
#include "mr_stone.h"
#include "player.h"
#include "script.h"

/* the last game frame of an animation frame */
#define ANIM_MOVES_ON(o) (frame_divider[OBJECT_STEP(o).timing >> 4] == 0)

/* The middle of the sprite has left the level on the side he faces. */
#define IS_OUTSIDE(o) \
    ((!((o)->flags & OBJ_FLIP) && (o)->x + (o)->offset_x < 0) \
     || (((o)->flags & OBJ_FLIP) && (o)->x + (o)->offset_x > camera_x_max + SCREEN_WIDTH))

/* The same for a point 64 pixels ahead of the middle. He turns around there. */
#define IS_AT_EDGE(o) \
    ((!((o)->flags & OBJ_FLIP) && (o)->x + 64 < 0) \
     || (((o)->flags & OBJ_FLIP) && (o)->x + 192 > camera_x_max + SCREEN_WIDTH))

/* Notes leave near the opening of the bell. w and h are scratch. */
#define NOTE_POSITIONS(o, w, h) \
    object_part_box(o, 2, &mr_sax_state.launch_x, &mr_sax_state.launch_y, &w, &h); \
    if ((o)->flags & OBJ_FLIP) \
        mr_sax_state.launch_x += w - 32; \
    mr_sax_state.launch_x += 12; \
    mr_sax_state.launch_y += 12; \
    mr_sax_state.x = (o)->x; \
    mr_sax_state.y = (o)->y; \
    mr_sax_note_hit_box(o)

/* fight_phase of TYPE_MR_SAX */
enum {
    FIGHT_WAITS = 0,
    FIGHT_BLOWS = 1,      /* works through the launch plan */
    FIGHT_THREE_HOPS = 2, /* three ways to cross the level */
    FIGHT_TWO_HOPS = 3,
    FIGHT_HOPS_TO_PLAYER = 4,
    FIGHT_OVER = 100
};

/* fight_phase of TYPE_MR_SAX_CHASING */
enum {
    CHASE_WAITS = 0,
    CHASE_BLOWS = 1,
    CHASE_HOPS_BACK = 2, /* leftward, until he has passed the player */
    CHASE_FOLLOWS = 3    /* walks right, behind the player */
};

/* fight_phase of TYPE_MR_SAX_PASSING */
enum {
    PASSING_WAITS = 0,
    PASSING_BLOWS = 1, /* a single note */
    PASSING_LEAVES = 2
};

/* Steps in state 0. State 1 is walking, state 2 the air. */
enum {
    MR_SAX_TURNS = 0,
    MR_SAX_BLOWS = 1,
    MR_SAX_RESTS = 2,
    MR_SAX_IS_HIT = 3,
    MR_SAX_SITS_DOWN = 4, /* defeated */
    MR_SAX_HOPS = 10,     /* crouches, and jumps when the step ends */
    MR_SAX_LANDS = 11
};

/* Frames of MR_SAX_BLOWS that launch a note */
enum {
    BLOW_FIRST = 24,
    BLOW_SECOND = 28,
    BLOW_THIRD = 32
};

/* The more notes he has launched in the chase, the more he launches per blow. Never read in the last fight. */
extern u8 mr_sax_chasing_launch_count;

/* In the air the hit counts but isn't shown. The plan advances either way. */
void mr_sax_take_hit(Object *o) {
    if (fight_phase == FIGHT_OVER)
        return;
    if (--o->hit_points != 0) {
        if (o->state != 2) {
            mr_sax_state.return_state = o->state;
            mr_sax_state.return_step = o->step;
            object_set_state_and_step(o, 0, MR_SAX_IS_HIT);
            mr_sax_state.hit_status = HIT_ANSWERED;
        } else {
            mr_sax_state.hit_status = HIT_NONE;
        }
        if (++launch_plan_row >= LAUNCH_PLAN_ROWS)
            launch_plan_row = LAUNCH_PLAN_ROWS - 1;
        else
            launch_plan_index = 0;
        launch_type = mr_sax_next_plan_entry();
    } else {
        mr_sax_state.hit_status = HIT_NONE;
    }
}

/* The third hit makes him give up his place and hop past the player. */
void mr_sax_chasing_take_hit(Object *o) {
    switch (fight_phase) {
    case CHASE_BLOWS:
        o->hit_points--;
        if (o->start_hit_points - o->hit_points > 2)
            fight_phase = CHASE_HOPS_BACK;
        anim_ends_now = 0;
        object_set_step(o, MR_SAX_IS_HIT);
        mr_sax_state.hit_status = HIT_ANSWERED;
        break;
    case CHASE_HOPS_BACK:
        o->hit_points--;
        mr_sax_state.hit_status = HIT_NONE;
        break;
    case CHASE_FOLLOWS:
        object_set_state_and_step(o, 0, MR_SAX_IS_HIT);
        o->hit_points--;
        anim_ends_now = 0;
        o->speed_x = 0;
        mr_sax_state.hit_status = HIT_ANSWERED;
        break;
    }
}

/* The box is 20 pixels wide and 140 high (see note_update). */
void mr_sax_note_hit_box(Object *o) {
    s16 bell_x, bell_y, bell_w, bell_h;
    s16 x, y, w, h;

    object_part_box(o, 2, &bell_x, &bell_y, &bell_w, &bell_h);
    object_part_box(o, 5, &x, &y, &w, &h);
    mr_sax_state.hit_y = y + 20;
    mr_sax_state.hit_x = bell_x + ((bell_w - 20) >> 1);
}

static __inline__ void mr_sax_go_on_after_hit(Object *o) {
    if (anim_ends_now && o->state == 0 && o->step == MR_SAX_IS_HIT) {
        object_set_state_and_step(o, mr_sax_state.return_state, mr_sax_state.return_step);
        mr_sax_state.hit_status = HIT_NONE;
        anim_ends_now = 0;
    }
}

static __inline__ void mr_sax_turn_back(Object *o) {
    OBJECT_FLAGS(o)->flip ^= 1;
    object_set_state_and_step(o, 0, MR_SAX_TURNS);
    o->speed_x = 0;
    fight_phase = FIGHT_BLOWS;
}

/* Move entries of the launch plan send him across the level until he turns around at the edge. When he is out of hit
   points he sits down as soon as he is on the ground, and the level ends 420 frames later. */
void mr_sax_update(Object *o) {
    s16 w;
    s16 h;
    s16 x;
    s16 tile;
    s16 distance;
    u8 flip;

    hit_point_bar_on = 1;
    NOTE_POSITIONS(o, w, h);
    if (o->hit_points == 0 && fight_phase != FIGHT_OVER) {
        mr_sax_state.hit_status = HIT_NONE;
        tile = ((o->x + o->offset_x) >> 4) + level_map.w * ((o->y + o->offset_y) >> 4);
        if (tile_flags[level_map.map[tile * 4 + 2]].is_ground) {
            o->frame = 255;
            object_set_state_and_step(o, 0, MR_SAX_SITS_DOWN);
            script_go_to_label(o, 0, 1);
            boss_defeated = 1;
            fight_phase = FIGHT_OVER;
            mr_sax_state.countdown = 420;
            o->speed_x = 0;
            o->speed_y = 0;
        }
    }
    if (mr_sax_state.hit_status == HIT_LANDED) {
        mr_sax_take_hit(o);
        anim_ends_now = 0;
    } else if (o->frame == o->anims[o->anim].frame_count - 1 && ANIM_MOVES_ON(o)) {
        anim_ends_now = 1;
        fight_started = 0;
    } else {
        anim_ends_now = 0;
    }
    x = o->x;
    switch (fight_phase) {
    case FIGHT_WAITS:
        if (o->state == 0 && o->step == MR_SAX_TURNS)
            break;
        if (player.x < x + 220 && player.x + 110 > x)
            fight_started = 1;
        else
            object_set_state_and_step(o, 0, MR_SAX_RESTS);
        if (!fight_started)
            break;
        if (!anim_ends_now)
            break;
        fight_phase = FIGHT_BLOWS;
        mr_sax_chasing_launch_count = 1;
        launch_plan_index = 0;
        launch_plan_row = 0;
        launch_type = mr_sax_next_plan_entry();
        object_set_state_and_step(o, 0, MR_SAX_BLOWS);
        break;

    case FIGHT_BLOWS:
        flip = OBJECT_FLAGS(o)->flip;
        object_face_player(o);
        if (OBJECT_FLAGS(o)->flip != flip) {
            object_set_state_and_step(o, 0, MR_SAX_TURNS);
            o->speed_x = 0;
            anim_ends_now = 0;
        }
        switch (o->step) {
        case MR_SAX_BLOWS:
            if (!ANIM_MOVES_ON(o))
                break;
            /* fight_action_count is 0 after a pause of 255 */
            if (o->frame == BLOW_FIRST || (o->frame == BLOW_SECOND && !fight_action_count)
                || (o->frame == BLOW_THIRD && !fight_action_count))
                mr_sax_launch(o);
            break;
        case MR_SAX_IS_HIT:
            if (anim_ends_now)
                mr_sax_state.hit_status = HIT_NONE;
            break;
        case MR_SAX_RESTS:
            if (!anim_ends_now)
                break;
            if (fight_action_count <= 1) {
                switch (launch_plan_entry.launch_type) {
                case 0 ... LAUNCH_THREE_HOPS - 1:
                    object_set_step(o, MR_SAX_BLOWS);
                    break;
                case LAUNCH_THREE_HOPS:
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                    fight_phase = FIGHT_THREE_HOPS;
                    mr_sax_state.countdown = 3;
                    break;
                case LAUNCH_TWO_HOPS:
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                    fight_phase = FIGHT_TWO_HOPS;
                    mr_sax_state.countdown = 2;
                    break;
                case LAUNCH_HOPS_AT_PLAYER:
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                    fight_phase = FIGHT_HOPS_TO_PLAYER;
                    break;
                }
            } else {
                fight_action_count--;
            }
            break;
        case MR_SAX_TURNS:
            if (!anim_ends_now)
                break;
            object_set_step(o, MR_SAX_BLOWS);
            launch_type = mr_sax_next_plan_entry();
            break;
        }
        break;

    /* three hops in a row, then he walks to the edge */
    case FIGHT_THREE_HOPS:
        mr_sax_go_on_after_hit(o);
        if (o->state == 0) {
            if (IS_OUTSIDE(o))
                o->speed_x = 0;
            if (!anim_ends_now)
                break;
            switch (o->step) {
            case MR_SAX_HOPS:
                o->counts[1] = 5;
                o->counts[0] = 0;
                o->y -= 6;
                o->speed_y = -6;
                o->speed_x = o->flags & OBJ_FLIP ? 1 : -1;
                break;
            case MR_SAX_LANDS:
                if (--mr_sax_state.countdown > 0) {
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                    o->speed_x = 0;
                } else {
                    object_set_state_and_step(o, 1, 0);
                    o->speed_x = o->flags & OBJ_FLIP ? 2 : -2;
                }
                break;
            }
        } else if (o->state == 1) {
            if (IS_AT_EDGE(o))
                mr_sax_turn_back(o);
        }
        break;

    /* a hop, 30 frames of walking, another hop, then he walks to the edge */
    case FIGHT_TWO_HOPS:
        mr_sax_go_on_after_hit(o);
        if (o->state == 0) {
            if (IS_OUTSIDE(o))
                o->speed_x = 0;
            if (!anim_ends_now)
                break;
            if (o->step == MR_SAX_HOPS) {
                o->counts[1] = 5;
                o->counts[0] = 0;
                o->y -= 6;
                o->speed_y = -6;
                o->speed_x = o->flags & OBJ_FLIP ? 1 : -1;
            } else if (o->step == MR_SAX_LANDS) {
                mr_sax_state.countdown--;
                object_set_state_and_step(o, 1, 0);
                o->speed_x = o->flags & OBJ_FLIP ? 2 : -2;
                o->timer = 30;
            }
        } else if (o->state == 1) {
            if (mr_sax_state.countdown == 1) {
                if (--o->timer <= 0) {
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                    o->speed_x = 0;
                }
            } else if (IS_AT_EDGE(o)) {
                mr_sax_turn_back(o);
            }
        }
        break;

    /* Hops until he is past the player. The farther away he is, the higher he hops. Beyond 100 pixels the hops are
       twice as fast and half as high for the distance. */
    case FIGHT_HOPS_TO_PLAYER:
        mr_sax_go_on_after_hit(o);
        if (o->state == 0) {
            if (IS_OUTSIDE(o))
                o->speed_x = 0;
            if (!anim_ends_now)
                break;
            switch (o->step) {
            case MR_SAX_HOPS:
                o->counts[1] = 5;
                o->counts[0] = 0;
                /* ABS compiles differently. */
                distance = o->x + 48 - player.x;
                if (distance < 0)
                    distance = -distance;
                if (distance > 100) {
                    o->speed_y = distance / 20;
                    if (o->speed_y > 9)
                        o->speed_y = 9;
                    else if (o->speed_y < 4)
                        o->speed_y = 4;
                    o->speed_x = o->flags & OBJ_FLIP ? 2 : -2;
                } else {
                    o->speed_y = distance / 10;
                    if (o->speed_y > 9)
                        o->speed_y = 9;
                    else if (o->speed_y < 4)
                        o->speed_y = 4;
                    o->speed_x = o->flags & OBJ_FLIP ? 1 : -1;
                }
                o->y -= o->speed_y;
                o->speed_y = -o->speed_y;
                break;
            case MR_SAX_LANDS:
                if ((o->flags & OBJ_FLIP && player.x > o->x + 48)
                    || (!(o->flags & OBJ_FLIP) && player.x < o->x + 48)) {
                    object_set_state_and_step(o, 0, MR_SAX_HOPS);
                } else if (IS_AT_EDGE(o)) {
                    mr_sax_turn_back(o);
                } else {
                    object_set_state_and_step(o, 1, 0);
                    o->speed_x = o->flags & OBJ_FLIP ? 2 : -2;
                }
                break;
            }
        } else if (o->state == 1) {
            if (IS_AT_EDGE(o))
                mr_sax_turn_back(o);
        }
        break;

    case FIGHT_OVER:
        if (--mr_sax_state.countdown <= 0) {
            mr_sax_state.countdown = 999;
            level_ending = 1;
            progress_flags[0] |= MR_SAX_DEFEATED;
        }
        break;
    }
    if (o->x + o->offset_x + o->speed_x < 0 || o->x + o->offset_x + o->speed_x > camera_x_max + SCREEN_WIDTH - 1)
        o->speed_x = 0;
}

void mr_sax_land(Object *o) {
    if (o->speed_y > 0) {
        object_follow_ground(o);
        camera_shake_step = 1;
        object_set_state_and_step(o, 0, MR_SAX_LANDS);
        o->speed_x = 0;
        o->speed_y = 0;
        dust_show_pair(o);
    }
}

/* He blocks the player's way and blows until three notes have hit him, then hops over to the left, turns around and
   drives the player to the right. He jumps over gaps in the ground. The hit points he still has near the lower right
   corner of the level are the ones he starts the last fight with. */
void mr_sax_chasing_update(Object *o) {
    s16 w;
    s16 h;
    s16 x;
    s16 tile;
    u8 frame;

    hit_point_bar_on = 1;
    NOTE_POSITIONS(o, w, h);
    if (mr_sax_state.hit_status == HIT_LANDED)
        mr_sax_chasing_take_hit(o);
    if (o->frame == o->anims[o->anim].frame_count - 1 && ANIM_MOVES_ON(o)) {
        anim_ends_now = 1;
        fight_started = 0;
    } else {
        anim_ends_now = 0;
    }
    x = o->x;
    if (player.x + 150 > camera_x_max && player.y > (level_map.h << 4) - 110)
        mr_sax_state.saved_hit_points = o->hit_points;
    switch (fight_phase) {
    case CHASE_WAITS:
        object_follow_ground(o);
        if (player.x < x + 220 && player.x + 220 > x)
            fight_started = 1;
        if (!fight_started)
            break;
        if (!anim_ends_now)
            break;
        fight_phase = CHASE_BLOWS;
        fight_action_count = 2;
        mr_sax_chasing_launch_count = 0;
        object_set_state_and_step(o, 0, MR_SAX_BLOWS);
        break;

    case CHASE_BLOWS:
        switch (o->step) {
        case MR_SAX_BLOWS:
            if (!ANIM_MOVES_ON(o))
                break;
            frame = o->frame;
            if (frame == BLOW_FIRST || (frame == BLOW_SECOND && mr_sax_chasing_launch_count > 1)
                || (frame == BLOW_THIRD && mr_sax_chasing_launch_count > 3)) {
                mr_sax_launch(o);
                mr_sax_chasing_launch_count++;
            }
            break;
        case MR_SAX_RESTS:
            if (!anim_ends_now)
                break;
            if (fight_action_count <= 1)
                object_set_step(o, MR_SAX_BLOWS);
            else
                fight_action_count--;
            break;
        case MR_SAX_IS_HIT:
            if (!anim_ends_now)
                break;
            mr_sax_state.hit_status = HIT_NONE;
            break;
        }
        break;

    case CHASE_HOPS_BACK:
        switch (o->step) {
        case MR_SAX_IS_HIT:
            if (!anim_ends_now)
                break;
            mr_sax_state.hit_status = HIT_NONE;
            object_set_state_and_step(o, 0, MR_SAX_HOPS);
            break;
        case MR_SAX_HOPS:
            if (!anim_ends_now)
                break;
            o->counts[1] = 5;
            o->counts[0] = 0;
            o->y -= 6;
            o->speed_y = -6;
            o->speed_x = -1;
            mr_sax_state.countdown = 2;
            break;
        case MR_SAX_LANDS:
            if (!anim_ends_now)
                break;
            if (o->x < player.x - 50) {
                OBJECT_FLAGS(o)->flip ^= 1;
                object_set_step(o, MR_SAX_TURNS);
                fight_phase = CHASE_FOLLOWS;
            } else {
                object_set_state_and_step(o, 0, MR_SAX_HOPS);
            }
            break;
        }
        break;

    case CHASE_FOLLOWS:
        switch (o->state) {
        case 0:
            if (!anim_ends_now)
                break;
            switch (o->step) {
            case MR_SAX_TURNS:
            case MR_SAX_RESTS:
            case MR_SAX_IS_HIT:
            case MR_SAX_LANDS:
                object_set_state_and_step(o, 1, 0);
                o->speed_x = mr_sax_state.countdown;
                mr_sax_state.hit_status = HIT_NONE;
                break;
            case MR_SAX_HOPS:
                object_set_state_and_step(o, 2, 1);
                o->frame = o->counts[1];
                o->counts[1] = 5;
                o->counts[0] = 0;
                o->y -= 7;
                o->speed_y = -7;
                o->speed_x = 2;
                break;
            }
            break;
        /* More than 150 pixels behind the screen he walks at 2 pixels per frame to catch up. On the screen it is 1.5
           on average, or 1 if countdown is 1, and the animation is held back to match. */
        case 1:
            tile = ((o->x + 50 + o->offset_x) >> 4) + level_map.w * ((o->y + o->offset_y + 8) >> 4);
            if (!tile_flags[level_map.map[tile * 4 + 2]].is_ground) {
                object_set_state_and_step(o, 0, MR_SAX_HOPS);
                o->speed_x = 0;
            } else if (o->x + 150 > camera_x) {
                if (mr_sax_state.countdown == 2) {
                    if (frame_divider[2] == 0) {
                        o->speed_x = 2;
                    } else {
                        o->speed_x = 1;
                        if (frame_divider[4] < 2)
                            o->frame--;
                    }
                } else {
                    o->speed_x = 1;
                    if (frame_divider[2] != 0)
                        o->frame--;
                }
            } else {
                o->speed_x = 2;
            }
            break;
        case 2:
            break;
        }
        break;
    }
    if (o->x + o->offset_x + o->speed_x < 0 || o->x + o->offset_x + o->speed_x > camera_x_max + SCREEN_WIDTH - 1)
        o->speed_x = 0;
}

void mr_sax_chasing_land(Object *o) {
    switch (fight_phase) {
    case CHASE_HOPS_BACK:
    case CHASE_FOLLOWS:
        if (o->speed_y > 0) {
            object_follow_ground(o);
            camera_shake_y_step = 1;
            object_set_state_and_step(o, 0, MR_SAX_LANDS);
            o->speed_x = 0;
            o->speed_y = 0;
            dust_show_pair(o);
        }
    }
}

/* Called with the hit points of the TYPE_MR_SAX_FEET objects along the way, when the player comes near one. */
void mr_sax_chasing_set_walk_speed(s16 count) {
    mr_sax_state.countdown = count + 1;
}

void mr_sax_passing_update(Object *o) {
    s16 w;
    s16 h;

    NOTE_POSITIONS(o, w, h);
    if (fight_phase == PASSING_LEAVES && o->state == 0 && o->step != MR_SAX_TURNS)
        fight_phase = PASSING_WAITS;
    if (o->frame == o->anims[o->anim].frame_count - 1 && ANIM_MOVES_ON(o)) {
        anim_ends_now = 1;
        fight_started = 0;
    } else {
        anim_ends_now = 0;
    }
    switch (fight_phase) {
    case PASSING_WAITS:
        break;
    case PASSING_BLOWS:
        switch (o->step) {
        case MR_SAX_BLOWS:
            if (o->frame == BLOW_FIRST && ANIM_MOVES_ON(o))
                mr_sax_launch(o);
            if (anim_ends_now) {
                OBJECT_FLAGS(o)->flip = 1 - OBJECT_FLAGS(o)->flip;
                object_set_step(o, MR_SAX_TURNS);
                fight_phase++;
            }
            break;
        case MR_SAX_IS_HIT:
            if (anim_ends_now)
                mr_sax_state.hit_status = HIT_NONE;
            break;
        }
        break;
    case PASSING_LEAVES:
        if (anim_ends_now && o->step == MR_SAX_TURNS) {
            o->speed_x = 2;
            object_set_state_and_step(o, 1, 0);
        }
        break;
    }
}

/* Called when he notices the player. */
void mr_sax_passing_start(Object *o) {
    if (fight_phase == PASSING_WAITS) {
        fight_phase = PASSING_BLOWS;
        fight_action_count = 1;
        object_set_state_and_step(o, 0, MR_SAX_BLOWS);
    }
}

/* The side to which a touch throws the player: left while he blocks the way, right during the chase. */
s32 mr_sax_chasing_hit_direction(void) {
    if (fight_phase <= CHASE_BLOWS)
        return -1;
    return 1;
}
