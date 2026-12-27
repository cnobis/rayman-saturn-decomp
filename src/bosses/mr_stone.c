/* The fight against Mr Stone.

   Only the stone pendulum can hurt him, and the player has to set it swinging with his fist. Mr Stone works through a
   row of actions, most of which send boulders, stone caps, sparks or a rain cloud at the player. Every hit moves him to
   the next row of mr_stone_action_rows.

   Between actions he paces from wall to wall. Striking the boulder in his arms makes him drop it and walk after it. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "mr_stone.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

enum {
    ACTION_DROP_BOULDER,   /* on the player */
    ACTION_HOLD_AND_THROW, /* into his arms. He holds it for a while, throws it and jumps */
    ACTION_SEND_CAPS,
    ACTION_FIRE_SPARKS,
    ACTION_SEND_CLOUD, /* then he walks */
    ACTION_DROP_ROW,   /* up to three side by side */
    ACTION_JUMP,
    ACTION_CATCH_AND_THROW, /* ACTION_HOLD_AND_THROW in one step */
    ACTION_NONE = 255       /* ends a row with fewer than seven actions */
};

/* fight_phase */
enum {
    PHASE_OPENING, /* the first boulder comes in from the left */
    PHASE_DROP_BOULDER,
    PHASE_HOLD_AND_THROW,
    PHASE_SEND_CAPS,
    PHASE_FIRE_SPARKS,
    PHASE_SEND_CLOUD,
    PHASE_REST,          /* between two actions */
    PHASE_FETCH_BOULDER, /* walks to the boulder at mr_stone_walk_target_x */
    PHASE_TURN,          /* at a wall */
    PHASE_STRIKE,        /* breaks the boulder he walked to */
    PHASE_WALK_ON,
    PHASE_JUMP,
    PHASE_DROP_ROW,
    PHASE_CATCH_AND_THROW
};

/* Script labels */
enum {
    LABEL_STAND = 0,
    LABEL_WALK_LEFT = 4,
    LABEL_WALK_RIGHT = 5,
    LABEL_TURN = 6
};

/* frames he rises minus one */
#define JUMP_FRAMES 35

/* Frames from the last hit to the end of the level. saved_command is free by then. */
#define END_COUNTDOWN fight_record.fight.saved_command

typedef struct {
    s16 action;
    s16 count; /* goes into fight_action_count: rests, or repeats of the action */
} FightAction;

extern FightAction mr_stone_action_rows[6][7];
extern s16 mr_stone_action;
extern s16 stone_cap_send_delay; /* frames until the next one */

void mr_stone_start_action(Object *o) {
    switch (mr_stone_action) {
    case ACTION_DROP_BOULDER:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_SHAKE);
        fight_phase = PHASE_DROP_BOULDER;
        break;
    case ACTION_HOLD_AND_THROW:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_SHAKE_AND_CATCH);
        fight_phase = PHASE_HOLD_AND_THROW;
        break;
    case ACTION_SEND_CAPS:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_SEND_CAPS);
        fight_phase = PHASE_SEND_CAPS;
        break;
    case ACTION_FIRE_SPARKS:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_FIRE);
        fight_phase = PHASE_FIRE_SPARKS;
        break;
    case ACTION_SEND_CLOUD:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STRIKE);
        fight_phase = PHASE_SEND_CLOUD;
        break;
    case ACTION_DROP_ROW:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_SHAKE);
        fight_phase = PHASE_DROP_ROW;
        break;
    case ACTION_JUMP:
        object_set_state_and_step(o, MR_STONE_IN_AIR, MR_STONE_RISE);
        o->timer = JUMP_FRAMES;
        fight_phase = PHASE_JUMP;
        fight_record.fight.next_slot = 1;
        break;
    case ACTION_CATCH_AND_THROW:
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_CATCH_AND_THROW);
        fight_phase = PHASE_CATCH_AND_THROW;
        break;
    }
}

void mr_stone_next_action(Object *o) {
    mr_stone_action_index++;
    if (mr_stone_action_index <= 6)
        mr_stone_action = mr_stone_action_rows[mr_stone_action_row][mr_stone_action_index].action;
    else
        mr_stone_action = ACTION_NONE;
    if (mr_stone_action == ACTION_NONE) {
        mr_stone_action_index = 0;
        mr_stone_action = mr_stone_action_rows[mr_stone_action_row][0].action;
    }
    fight_action_count = mr_stone_action_rows[mr_stone_action_row][mr_stone_action_index].count;
    mr_stone_start_action(o);
}

/* Any remaining count is spent resting. */
void mr_stone_end_action(Object *o) {
    if (fight_action_count) {
        object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_REST);
        script_go_to_label(o, LABEL_STAND, 1);
        fight_phase = PHASE_REST;
    } else {
        mr_stone_next_action(o);
    }
}

void mr_stone_land(Object *o) {
    o->speed_y = 0;
    o->speed_x = 0;
    object_put_on_ground(o);
    object_set_step(o, MR_STONE_LAND_HARD);
    dust_show_pair(o);
    camera_shake_y_step = 1;
}

/* He walks while the script runs a walking command. During a wait, fight_phase selects the action. */
void mr_stone_update(Object *o) {
    s16 w;
    s16 h;

    hit_point_bar_on = 1;
    if (stone_caps_left_to_send && --stone_cap_send_delay < 0) {
        stone_cap_send_delay = 50;
        stone_cap_send(o);
        stone_caps_left_to_send--;
    }
    /* His head (for stone_pendulum_update). The two assignments after it are dead in the original too. */
    object_part_box(o, 6, &fight_record.fight.body_x, &fight_record.fight.body_y, &w, &h);
    w = o->x;
    h = o->y;
    if (LEAVES_FRAME(o, o->anims[o->anim].frame_count - 1))
        anim_ends_now = 1;
    else
        anim_ends_now = 0;
    /* After the hit animation he resumes what he was doing. The first hit sends him to the boulder at the left wall. */
    if (fight_record.fight.hit_phase == BLOW_SHOWN) {
        if (anim_ends_now) {
            if (o->hit_points == o->start_hit_points - 1) {
                script_go_to_label(o, LABEL_WALK_LEFT, 1);
                fight_phase = PHASE_FETCH_BOULDER;
            }
            object_set_state_and_step(o, fight_record.fight.saved_state, fight_record.fight.saved_step);
            fight_action_count = 1;
            o->command = fight_record.fight.saved_command;
        }
    }
    /* Another hit during the hit animation is ignored. */
    if (fight_record.fight.hit_phase == BLOW_LANDED) {
        if (o->state != MR_STONE_STANDING || o->step != MR_STONE_HIT) {
            fight_record.fight.saved_state = o->state;
            fight_record.fight.saved_step = o->step;
            object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_HIT);
            fight_record.fight.hit_phase = BLOW_SHOWN;
            anim_ends_now = 0;
            o->speed_x = 0;
            o->hit_points--;
            fight_record.fight.saved_command = o->command;
            if (o->hit_points == 0) {
                fight_record.fight.hit_phase = BLOW_WAS_LAST;
                object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_IS_DEFEATED);
                o->speed_x = 0;
                END_COUNTDOWN = 420;
                boss_defeated = 1;
            }
        } else {
            fight_record.fight.hit_phase = BLOW_NONE;
        }
    }
    if (fight_record.fight.hit_phase == BLOW_WAS_LAST) {
        if (--END_COUNTDOWN <= 0) {
            level_ending = 1;
            progress_flags[0] |= MR_STONE_DEFEATED;
            END_COUNTDOWN = 999; /* only once */
        }
        return;
    }
    switch (o->command) {
    case COMMAND_GO_LEFT:
        o->flags &= ~OBJ_FLIP;
        /* falls through */
    case COMMAND_GO_RIGHT:
        if (o->command == COMMAND_GO_RIGHT)
            o->flags |= OBJ_FLIP;
        object_speed_from_step(o);
        if (tile_flags[object_find_wall(o, 0)].is_block) {
            ((ObjectFlagsAt *)o)->flip = !((ObjectFlagsAt *)o)->flip;
            script_go_to_label(o, LABEL_TURN, 1);
            if (mr_stone_action_row > 3)
                fight_action_count = 2;
            fight_phase = PHASE_TURN;
        }
        /* close enough to strike */
        if (fight_phase == PHASE_FETCH_BOULDER) {
            if (o->x < mr_stone_walk_target_x + (o->flags & OBJ_FLIP ? 14 : -6)) {
                if (o->x > mr_stone_walk_target_x + (o->flags & OBJ_FLIP ? 6 : -14)) {
                    object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STRIKE);
                    script_go_to_label(o, LABEL_STAND, 1);
                    fight_phase = PHASE_STRIKE;
                }
            }
        }
        object_follow_ground(o);
        break;
    case COMMAND_WAIT:
        switch (fight_phase) {
        case PHASE_OPENING:
            if (fight_record.fight.next_slot) {
                boulder_send_from_left();
                fight_started = 1;
                fight_record.fight.next_slot = 0;
            }
            if (!anim_ends_now)
                break;
            if (!fight_started)
                break;
            o->frame = 0;
            mr_stone_action_row = 0;
            mr_stone_action_index = 0;
            fight_action_count = mr_stone_action_rows[0][0].count;
            mr_stone_action = mr_stone_action_rows[0][0].action;
            mr_stone_start_action(o);
            break;
        case PHASE_DROP_BOULDER:
            if (o->step == MR_STONE_SHAKE && LEAVES_FRAME(o, 14) && !camera_shake_x_step) {
                camera_shake_x_step = 1;
                boulder_send(o, BOULDER_ON_PLAYER);
            }
            if (!anim_ends_now)
                break;
            mr_stone_end_action(o);
            break;
        case PHASE_HOLD_AND_THROW:
            if (o->step == MR_STONE_THROW && LEAVES_FRAME(o, 23))
                boulder_send(o, BOULDER_THROWN);
            if (o->step == MR_STONE_SHAKE_AND_CATCH && LEAVES_FRAME(o, 14) && !camera_shake_x_step) {
                camera_shake_x_step = 1;
                boulder_send(o, BOULDER_TO_MR_STONE);
                fight_action_count += !mr_stone_is_harder ? 3 : 1;
            }
            if (o->step == MR_STONE_HOLD && anim_ends_now && --fight_action_count) {
                o->frame = 0;
                object_set_step(o, MR_STONE_HOLD);
            }
            if (o->step == MR_STONE_THROW && anim_ends_now) {
                fight_phase = PHASE_JUMP;
                o->timer = JUMP_FRAMES;
            }
            break;
        case PHASE_SEND_CAPS:
            if (o->step == MR_STONE_SEND_CAPS && LEAVES_FRAME(o, 64)) {
                stone_caps_left_to_send = !mr_stone_is_harder ? 3 : 4;
                stone_cap_send_delay = 0;
            }
            if (!anim_ends_now)
                break;
            mr_stone_end_action(o);
            break;
        case PHASE_FIRE_SPARKS:
            if (o->step == MR_STONE_FIRE && LEAVES_FRAME(o, 44)) {
                spark_shot_send_pair(o);
                object_play_sound(SOUND_MR_STONE_FIRES, o->id);
            }
            if (!anim_ends_now)
                break;
            mr_stone_end_action(o);
            break;
        case PHASE_SEND_CLOUD:
            if (o->step == MR_STONE_STRIKE && LEAVES_FRAME(o, 21)) {
                cloud_shot_send(o);
                object_play_sound(SOUND_MR_STONE_FIRES, o->id);
            }
            if (!anim_ends_now)
                break;
            o->frame = 0;
            object_set_step(o, MR_STONE_STAND);
            fight_phase = PHASE_WALK_ON;
            break;
        case PHASE_REST:
            if (!anim_ends_now)
                break;
            if (--fight_action_count)
                break;
            mr_stone_next_action(o);
            break;
        case PHASE_FETCH_BOULDER:
            if (o->step == MR_STONE_LOSE_BOULDER && LEAVES_FRAME(o, 14)) {
                boulder_send(o, BOULDER_LOBBED);
                break;
            }
            if (!anim_ends_now)
                break;
            if (--fight_action_count == 0) {
                object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_FASTEST);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, LABEL_WALK_RIGHT, 1);
                else
                    script_go_to_label(o, LABEL_WALK_LEFT, 1);
            } else {
                object_set_step(o, MR_STONE_STAND);
            }
            break;
        case PHASE_TURN:
            if (!anim_ends_now)
                break;
            if (o->step == MR_STONE_HIT)
                break;
            if (fight_action_count == 2) {
                object_set_state_and_step(o, MR_STONE_STANDING, MR_STONE_STAND);
                fight_action_count--;
            } else if (!fight_record.fight.next_slot) {
                fight_action_count = mr_stone_action_rows[mr_stone_action_row][0].count;
                mr_stone_action = mr_stone_action_rows[mr_stone_action_row][0].action;
                mr_stone_action_index = 0;
                mr_stone_start_action(o);
            } else {
                mr_stone_next_action(o);
                fight_record.fight.next_slot = 0;
            }
            break;
        case PHASE_STRIKE:
            if (LEAVES_FRAME(o, 20) && o->step != MR_STONE_HIT)
                mr_stone_strike_lands = 1;
            if (!anim_ends_now)
                break;
            if (fight_record.fight.hit_phase == BLOW_SHOWN)
                break;
            object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_SLOW);
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, LABEL_WALK_RIGHT, 1);
            else
                script_go_to_label(o, LABEL_WALK_LEFT, 1);
            mr_stone_strike_lands = 0;
            break;
        case PHASE_WALK_ON:
            if (!anim_ends_now)
                break;
            o->frame = 0;
            object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_FASTER);
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, LABEL_WALK_RIGHT, 1);
            else
                script_go_to_label(o, LABEL_WALK_LEFT, 1);
            break;
        case PHASE_JUMP:
            /* mr_stone_land moves him from the fall to MR_STONE_LAND_HARD. */
            switch (o->step) {
            case MR_STONE_KEEP_RISING:
            case MR_STONE_RISE:
                if (--o->timer > 1) {
                    o->speed_y = -8;
                    o->counts[0] = 0;
                    o->speed_x = o->flags & OBJ_FLIP ? 4 : -4;
                } else {
                    object_set_step(o, MR_STONE_FALL);
                    o->speed_x = o->flags & OBJ_FLIP ? 2 : -2;
                }
                break;
            case MR_STONE_LAND_HARD:
                if (!anim_ends_now)
                    break;
                object_set_state_and_step(o, MR_STONE_WALKING, MR_STONE_WALK_SLOW);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, LABEL_WALK_RIGHT, 1);
                else
                    script_go_to_label(o, LABEL_WALK_LEFT, 1);
                break;
            }
            break;
        case PHASE_DROP_ROW:
            if (o->step == MR_STONE_SHAKE && LEAVES_FRAME(o, 14) && !camera_shake_x_step) {
                camera_shake_x_step = 1;
                boulder_send(o, fight_record.fight.next_slot + BOULDER_IN_ROW);
                fight_record.fight.next_slot++;
            }
            if (!anim_ends_now)
                break;
            if (fight_record.fight.next_slot != 3)
                break;
            fight_record.fight.next_slot = 0;
            mr_stone_end_action(o);
            break;
        case PHASE_CATCH_AND_THROW:
            if (o->step != MR_STONE_CATCH_AND_THROW)
                break;
            if (LEAVES_FRAME(o, 63))
                boulder_send(o, BOULDER_THROWN);
            if (LEAVES_FRAME(o, 14) && !camera_shake_x_step) {
                camera_shake_x_step = 1;
                boulder_send(o, BOULDER_TO_MR_STONE);
            }
            if (!anim_ends_now)
                break;
            fight_phase = PHASE_JUMP;
            o->timer = JUMP_FRAMES;
            fight_record.fight.next_slot = 1;
            break;
        }
        break;
    }
    if (anim_ends_now && fight_record.fight.hit_phase == BLOW_SHOWN)
        fight_record.fight.hit_phase = BLOW_NONE;
}

void mr_stone_lose_boulder(Object *o) {
    object_set_step(o, MR_STONE_LOSE_BOULDER);
    o->frame = 0;
    fight_phase = PHASE_FETCH_BOULDER;
    fight_action_count = 2;
}
