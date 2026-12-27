/* Betilla the fairy waits for the player, speaks, gives him the ability of the level, speaks again and leaves. Her
   steps come from her script, and most of them put the player into a matching step of PLAYER_SPECIAL.

   At most two lines of text_lines are on the screen. A new line appears behind an object that runs across it
   (runner). */
#include "common.h"
#include "camera.h"
#include "friends.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "progress.h"
#include "script.h"
#include "sound.h"
#include "text.h"

enum {
    FAIRY_WAITS = 0,
    FAIRY_SPEAKS = 1,
    FAIRY_GIVES = 2,
    FAIRY_GIVES_2 = 3,
    FAIRY_HAS_GIVEN = 4,
    FAIRY_LEAVES = 6
};

/* own_69 */
enum {
    TEXT_NONE = 0,
    TEXT_GREETING = 1, /* lines 0 to 4 */
    TEXT_GIFT = 2,     /* lines 5 and 6 */
    TEXT_PAUSE = 3,
    TEXT_PARTING = 4   /* from line 7 on, while she rises */
};

#define GIFT_FIRST_LINE 5
#define PARTING_FIRST_LINE 7

/* level_text_first_index while no line shows */
#define NO_LINE 255

#define RUNNER_Y 204

/* The camera clicks in frame 10 of animation 4. */
void photographer_update(Object *o) {
    u8 period;

    object_follow_command(o);
    period = OBJECT_STEP(o).timing >> 4;
    if (o->anim == 4 && o->frame == 10 && !frame_divider[period])
        object_play_sound(SOUND_PHOTOGRAPH, o->id);
}

/* Changing the player's size costs the insect a hit point. The others then count down once per frame, and at 0 they are
   all back. Until then it cannot change him again. */
void small_form_insect_heal(Object *o) {
    if (o->hit_points < o->start_hit_points) {
        o->hit_points--;
        if (o->hit_points == 0)
            o->hit_points = o->start_hit_points;
    }
}

void fairy_count_text_line(Object *o, s16 frames) {
    if (o->own_6B < frames) {
        o->own_6B++;
        return;
    }
    o->own_6B = 0;
    level_text_first_index++;
}

/* The greeting ends at line 5 or at the first empty line, and her script goes on with the gift. */
void fairy_show_text(Object *o) {
    switch (o->own_69) {
    case TEXT_GREETING:
        fairy_count_text_line(o, 100);
        if (level_text_first_index == GIFT_FIRST_LINE || text_lines[level_text_first_index].text[0] == 0) {
            script_go_to_label(o, 1, 0);
            o->own_69 = TEXT_NONE;
            level_text_first_index = NO_LINE;
            o->own_6B = 0;
        }
        break;
    case TEXT_GIFT:
        fairy_count_text_line(o, 100);
        if (level_text_first_index == PARTING_FIRST_LINE) {
            level_text_first_index = NO_LINE;
            o->own_69 = TEXT_PAUSE;
            o->own_6B = 0;
        }
        break;
    case TEXT_PAUSE:
        if (++o->own_6B > 50) {
            o->own_69 = TEXT_PARTING;
            level_text_first_index = PARTING_FIRST_LINE;
            o->own_6B = 0;
        }
        break;
    case TEXT_PARTING:
        /* one pixel every other frame */
        if (frame_divider[2])
            o->speed_y = -1;
        else
            o->speed_y = 0;
        if (level_text_first_index <= 8 && text_lines[level_text_first_index + 1].text[0] != 0)
            fairy_count_text_line(o, 120);
        break;
    case TEXT_NONE:
    default:
        level_text_first_index = NO_LINE;
        break;
    }
}

void player_gain_level_ability(void) {
    switch (current_world) {
    case WORLD_DREAM_FOREST:
        if (current_level == 3)
            player_abilities[0] |= CAN_THROW_FIST;
        if (current_level == 8)
            player_abilities[0] |= CAN_HANG;
        if (current_level == 17)
            player_abilities[0] |= CAN_SWING;
        break;
    case WORLD_BAND_LAND:
        if (current_level == 11)
            player_abilities[0] |= CAN_HELICOPTER;
        break;
    case WORLD_BLUE_MOUNTAINS:
        if (current_level == 11)
            player_abilities[1] |= CAN_RUN;
        break;
    }
}

void fairy_update(Object *o) {
    Object *runner;
    u8 prev;

    runner = &level_objects.list[text_runner_id];
    prev = level_text_first_index;
    switch (o->step) {
    case FAIRY_WAITS:
        if (o->noticed != 0) {
            /* He has reached the target that object_react_to_player set for him. */
            if (ABS(player.x + player.offset_x - o->x + 2) <= 2
                && (player.state <= PLAYER_WALKING || (player.state == PLAYER_SPECIAL && player.step == MOVE_WAIT)
                    || (player.state == PLAYER_SPECIAL && player.step == MOVE_WALK_TO))) {
                object_set_step(o, FAIRY_SPEAKS);
                script_go_to_label(o, 0, 1);
                object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_LISTEN);
                player_target_x = NO_TARGET;
                player.flags |= OBJ_FLIP;
            }
        } else {
            player_step_speed_off = 0;
        }
        o->own_69 = TEXT_NONE;
        break;
    case FAIRY_SPEAKS:
        if (level_text_first_index == NO_LINE) {
            o->own_69 = TEXT_GREETING;
            level_text_first_index = 0;
            o->own_6B = 0;
        }
        break;
    case FAIRY_GIVES:
    case FAIRY_GIVES_2:
        if (player.state <= PLAYER_WALKING || (player.state == PLAYER_SPECIAL && player.step == MOVE_LISTEN))
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_GIFT_START);
        /* 255 wraps to 0. The gift stays at its first frame while she performs hers. */
        if (player.state == PLAYER_SPECIAL && player.step == MOVE_GIFT)
            player.frame = 255;
        break;
    case FAIRY_HAS_GIVEN:
        if (OBJECT_ANIM_ENDS(o)) {
            player_gain_level_ability();
            o->own_69 = TEXT_GIFT;
            level_text_first_index = GIFT_FIRST_LINE;
            o->own_6B = 0;
        } else {
            o->own_69 = TEXT_NONE;
        }
        break;
    case 5:
        break;
    case FAIRY_LEAVES:
        if (player.state == PLAYER_SPECIAL && player.step == MOVE_GIFT)
            object_set_step(&player, MOVE_GIFT_END);
        /* A target at his own position keeps him in MOVE_WAIT until her last lines begin. */
        if (player.state == PLAYER_SPECIAL && player.step == MOVE_WAIT) {
            player_target_x = player.x;
            if (o->own_69 == TEXT_PARTING) {
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
                player_target_x = NO_TARGET;
            }
        }
        break;
    }
    fairy_show_text(o);
    if (level_text_first_index != prev) {
        first_text_line = 1;
        if (level_text_first_index != NO_LINE) {
            runner->flags |= OBJ_ALIVE | OBJ_FLIP;
            runner->x = camera_x - runner->offset_x;
            runner->y = camera_y - (runner->offset_y - RUNNER_Y);
            runner->screen_x = -runner->offset_x;
            runner->screen_y = RUNNER_Y - runner->offset_y;
            runner->start_x = runner->x;
            runner->start_y = runner->y;
            runner->wake_delay = 0;
            runner->frame = 0;
            level_text_second_index = prev;
        }
    }
    /* From here on first_text_line only means that the old line is still sliding off the bottom of the screen. */
    if (first_text_line != 0) {
        if (text_lines[level_text_second_index].text_y <= 243)
            text_lines[level_text_second_index].text_y++;
        else
            first_text_line = 0;
    }
    if (runner->flags & OBJ_ALIVE) {
        runner->x += 4;
        runner->screen_x += 4;
        if (runner->screen_x > 310) {
            runner->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            runner->frame = 0;
        }
    }
}
