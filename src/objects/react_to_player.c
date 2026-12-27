/* Reactions of the types that notice the player. They run once per frame after the type's own update. Most of them jump
   to a script label if the object is in the step in which it waits for the player. */
#include "common.h"
#include "boss.h"
#include "enemies.h"
#include "friends.h"
#include "last_fight.h"
#include "mr_sax.h"
#include "mr_skops.h"
#include "mr_stone.h"
#include "object.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"
#include "script.h"

void object_react_to_player(Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s32 dx;

    if (object_player_in_zone(o)) {
        switch (o->type) {
        case TYPE_MUSICIAN:
            if (o->step == 1)
                object_set_step(o, 5);
            break;
        case TYPE_ORANGE_FRUIT:
            /* It drops when the player walks below it, and bounces once. */
            if (o->state != STATE_IN_AIR && o->step != 1) {
                o->own_3C = 1;
                script_go_to_label(o, 0, 1);
                o->counts[1] = 4;
            }
            break;
        case TYPE_FAIRY:
            /* The fairy stops a player in the air. One on the ground is walked to her, and the target gets the same
               parity as his x. */
            if (o->step == 0) {
                if (player.state == PLAYER_IN_AIR) {
                    player.speed_x = 0;
                    player.own_3E = 0;
                    player_step_speed_off = 1;
                    player_fine_speed_x = 0;
                    break;
                }
                if (player.state > PLAYER_WALKING && (player.state != PLAYER_SPECIAL || player.step != MOVE_WAIT))
                    break;
                player_target_x = o->x - (player.offset_x + 2);
                if (player.x & 1)
                    player_target_x |= 1;
                else
                    player_target_x &= ~1;
                player_step_speed_off = 0;
            } else
                player_step_speed_off = 0;
            break;
        case TYPE_MR_SAX_PASSING:
            mr_sax_passing_start(o);
            break;
        /* Invisible markers. Their hit_points are a parameter for the object they control. */
        case TYPE_MR_SAX_FEET:
            mr_sax_chasing_set_walk_speed(o->hit_points);
            break;
        case TYPE_MR_STONE_FEET:
            mr_stone_walking_set_pace(o->hit_points);
            break;
        case TYPE_RIDDEN_MOSKITO:
            ridden_moskito_set_screen_position(o->hit_points);
            break;
        case TYPE_DARK_CREATURE:
            /* Variants 2 to 4 jump, 3 and 4 only at a player above them. own_3C is the height they aim for. */
            switch (o->own_5E[1]) {
            case 7:
                if (o->state == STATE_WALKING && o->step == 1 && player.state != PLAYER_IN_AIR)
                    script_go_to_label(o, 5, 1);
                break;
            case 4:
                if (player.state == PLAYER_IN_AIR)
                    break;
                /* The zone of object_notice_player once more. */
                object_frame_box(o, &x, &y, &w, &h);
                y -= o->notice_range + h;
                x -= w >> 1;
                w += w;
                h += o->notice_range;
                if (o->state != STATE_WALKING || o->step != 0)
                    break;
                if (!boxes_meet(x, y, w, h, player_box_x, player_box_y, player_box_w, player_box_h))
                    break;
                o->own_3C = player_box_y - o->own_5E[0];
                if (o->own_3C < o->y - 16) {
                    object_face_player(o);
                    script_go_to_label(o, 4, 1);
                    o->y--;
                    o->counts[0] = 0;
                    o->counts[1] = 6;
                }
                break;
            case 3:
                if (o->state == STATE_AT_REST && o->step == 0 && player.state != PLAYER_IN_AIR) {
                    object_face_player(o);
                    o->own_3C = player.y + player.own_5E[0] - o->own_5E[0];
                    if (o->own_3C < o->y - 16) {
                        script_go_to_label(o, 4, 1);
                        o->y--;
                        o->counts[1] = 6;
                        o->counts[0] = 0;
                        o->own_6B = 255;
                    }
                }
                break;
            case 2:
                if (o->state == STATE_AT_REST && o->step == 0 && player.state != PLAYER_IN_AIR) {
                    object_face_player(o);
                    script_go_to_label(o, 4, 1);
                    o->y--;
                    o->counts[0] = 0;
                    o->counts[1] = 6;
                }
                break;
            }
            break;
        case TYPE_STALK_CREATURE:
            o->own_3E = 1;
            break;
        case TYPE_SPIKE_WITH_EYES:
            if (o->step == 4)
                script_go_to_label(o, 99, 1);
            break;
        case TYPE_WALKER:
            /* Walkers have this bit in the steps in which they look out for the player. */
            if (OBJECT_STEP(o).flags & STEP_CAN_JUMP)
                script_go_to_label(o, 0, 1);
            break;
        case TYPE_SMALL_HUNTER:
        case TYPE_WARY_HUNTER:
            if (o->state == STATE_WALKING && o->step == 11)
                object_set_step(o, 14);
            else if (o->state <= STATE_WALKING && o->step == 0) {
                object_set_state_and_step(o, STATE_WALKING, 11);
                o->flags &= ~OBJ_SCRIPT_ON;
                script_go_to_label(o, o->flags & OBJ_FLIP ? LABEL_GO_RIGHT : LABEL_GO_LEFT, 1);
            }
            break;
        case TYPE_HUNTER:
            /* The grimace stops a hunter if the two are face to face. */
            if ((player.flags & OBJ_FLIP) != (o->flags & OBJ_FLIP) && o->state <= STATE_WALKING && o->step == 0
                && player.state == PLAYER_STANDING && player.step == STAND_GRIMACE) {
                o->speed_x = 0;
                o->speed_y = 0;
                object_set_state_and_step(o, STATE_AT_REST, 2);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, 8, 1);
                else
                    script_go_to_label(o, 7, 1);
            }
            break;
        case TYPE_TRUMPET:
            if (o->own_6B == 0 && o->state <= STATE_WALKING && o->step == 0)
                script_go_to_label(o, 5, 1);
            break;
        case TYPE_HAMMER_CLOWN:
        case TYPE_WATER_CLOWN:
            if (o->state <= STATE_WALKING && o->step == 0)
                script_go_to_label(o, 5, 1);
            break;
        case TYPE_BOMB_FLYER_HOVERING:
            if (o->own_3E == 0) {
                script_go_to_label(o, 7, 1);
                o->own_6B = 0;
                o->own_3E = 1;
            }
            break;
        case TYPE_STONE_CAP_SENT:
            if (o->state <= STATE_WALKING && o->step == 0) {
                script_go_to_label(o, 2, 1);
                o->counts[1] = 7;
                o->counts[0] = 0;
            }
            break;
        case TYPE_STONE_MAN:
        case TYPE_STONE_MAN_SPARKING:
            /* It is busy in steps 1 to 7. */
            if (o->state != STATE_AT_REST || (o->step != 1 && o->step != 2 && o->step != 5 && o->step != 6
                                   && o->step != 3 && o->step != 7 && o->step != 4))
                script_go_to_label(o, 7, 1);
            break;
        case TYPE_TUSKED_FISH:
            if (o->state != STATE_IN_AIR || (o->step != 16 && o->step != 17 && o->step != 18)) {
                dx = player.x + player.offset_x - o->x - o->offset_x;
                if ((dx >= 0 && (o->flags & OBJ_FLIP)) || (dx < 0 && !(o->flags & OBJ_FLIP))) {
                    if (o->flags & OBJ_FLIP)
                        o->speed_x = 3;
                    else
                        o->speed_x = -3;
                    o->speed_y = -5;
                    object_set_state(o, STATE_IN_AIR);
                    object_set_step(o, 16);
                    script_go_to_label(o, 11, 1);
                }
            }
            break;
        case TYPE_WALKING_THROWER:
            if (o->state == STATE_WALKING && o->step == 0 && o->own_3E == 0) {
                o->frame = 0;
                if (!(o->flags & OBJ_FLIP)) {
                    o->flags |= OBJ_FLIP;
                    script_go_to_label(o, 3, 1);
                } else {
                    o->flags &= ~OBJ_FLIP;
                    script_go_to_label(o, 1, 1);
                }
                script_call_label(o, 5, 1);
            }
            break;
        case TYPE_BANDIT:
        case TYPE_BANDIT_LOBBING:
            if (o->state == STATE_AT_REST && (o->step == 0 || o->step == 2)) {
                o->speed_x = 0;
                o->speed_y = 0;
                object_set_state_and_step(o, STATE_AT_REST, 2);
                o->flags &= ~OBJ_SCRIPT_ON;
                object_face_player(o);
                if (o->flags & OBJ_FLIP)
                    o->command = COMMAND_GO_RIGHT;
                else
                    o->command = COMMAND_GO_LEFT;
            }
            break;
        case TYPE_PIRATE:
            pirate_notice_player(o);
            break;
        case TYPE_CANNON_HELMET_RIDING:
        case TYPE_CANNON_HELMET:
            cannon_helmet_notice_player(o);
            break;
        case TYPE_WALKING_DRUM:
            if (o->state == STATE_AT_REST && o->step == 0) {
                object_set_state_and_step(o, STATE_WALKING, 0);
                if (o->flags & OBJ_FLIP)
                    script_go_to_label(o, LABEL_GO_RIGHT, 1);
                else
                    script_go_to_label(o, LABEL_GO_LEFT, 1);
            }
            break;
        case TYPE_MR_SKOPS:
            mr_skops_notice_player(o);
            break;
        case TYPE_SPIKED_BALL_JUGGLER:
            spiked_ball_juggler_notice_player(o);
            break;
        case TYPE_PAN_FLYER:
        case TYPE_PAN_FLYER_RIGHT:
        case TYPE_PAN_FLYER_FAST:
        case TYPE_PAN_FLYER_FAST_RIGHT:
            pan_flyer_notice_player(o);
            break;
        case TYPE_BEETLE:
            beetle_notice_player(o);
            break;
        case TYPE_MR_DARK_FIGHT:
            last_fight_begin_throw(o);
            break;
        case TYPE_JOE:
            if (o->state == STATE_AT_REST && o->step == 1 && joe_triggered == 0) {
                joe_armed = 0;
                script_go_to_label(o, 2, 1);
                joe_triggered = 1;
            }
            if (o->state == STATE_AT_REST && o->step == 2)
                script_go_to_label(o, 4, 1);
            break;
        }
    } else if (o->noticed == 0 && (o->type == TYPE_BANDIT || o->type == TYPE_BANDIT_LOBBING) 
               && o->state == STATE_AT_REST && o->step == 21 && o->frame >= o->anims[o->anim].frame_count - 1) {
        /* The player has left, so the bandit goes back to waiting. */
        object_set_state_and_step(o, STATE_AT_REST, 0);
    }
}
