/* The continue screen. The player trudges in from the right, stops, and waits while countdown_seconds runs down.
   Pressing a button uses a continue, and he flips back to the right. With none left he plays one of two animations (a
   frame counter picks it). */
#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "loading.h"
#include "menus.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "text.h"
#include "world_map.h"

/* The first object of the map is free during this screen. Here it shows that a continue is used up. */
#define TAKEN_SIGN map_place_objects

/* own_6B. Would make the continue free, but nothing sets it. */
#define TAKEN_SIGN_OFF 128

enum {
    CODE_UP = 1,
    CODE_DOWN,
    CODE_RIGHT,
    CODE_LEFT
};

void countdown_screen_read_code(void);
void countdown_screen_update_ended(void);

void countdown_screen_init(void) {
    second_frame_count = 0;
    countdown_seconds = 10;
    continue_screen_over = 0;
    direction_held_frames = 0;
    direction_inputs = 0;
    screen_step_number = 0;
    player.y = 135 - player.offset_y;
    player.frame = 0;
    if (continues_left) {
        object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_CONTINUE_START);
        player.x = 225 - player.offset_x;
    } else {
        player.x = 80 - player.offset_x;
        object_set_state(&player, PLAYER_SPECIAL);
        countdown_seconds = COUNTDOWN_NONE;
        if (frame_divider[20] > 10)
            object_set_step(&player, MOVE_NO_CONTINUE_2);
        else
            object_set_step(&player, MOVE_NO_CONTINUE);
    }
    player.flags &= ~OBJ_FLIP;
    player.speed_x = 0;
    player.speed_y = 0;
    scale_length_switch(0);
    continue_screen_object.x = 80;
    continue_screen_object.y = 130;
    object_set_state_and_step(&continue_screen_object, 0, 0);
    TAKEN_SIGN->screen_x = 120;
    TAKEN_SIGN->screen_y = 110;
    TAKEN_SIGN->offset_x = 80;
    TAKEN_SIGN->offset_y = 64;
    TAKEN_SIGN->flags &= ~OBJ_ALIVE;
    TAKEN_SIGN->own_6B = 0;
    object_set_state_and_step(TAKEN_SIGN, 5, 20);
    level_camera_saved_x = camera_x;
    level_camera_saved_y = camera_y;
    camera_x = 0;
    camera_y = 0;
    screen_finished = 0;
}

#define CODE_STEP(IS_RIGHT) \
    if (IS_RIGHT) { \
        screen_step_number++; \
        direction_inputs = 0; \
    } else if (direction_inputs) { \
        screen_step_number = 0; \
    }

/* Cheat: up, down, right, left gives ten continues, if there were three or fewer.

   The pad is polled every sixth frame, or every frame while direction_inputs is set. After the last step
   direction_inputs keeps CODE_LEFT, so continues_left goes back to 10 every frame until another direction is pressed.
   A continue used in between costs nothing. */
void countdown_screen_read_code(void) {
    if (!direction_inputs) {
        direction_held_frames++;
        if (direction_held_frames > 5)
            direction_held_frames = 0;
    }
    if (direction_held_frames == 0) {
        if (pad_up(0))
            direction_inputs = CODE_UP;
        else if (pad_down(0))
            direction_inputs = CODE_DOWN;
        else if (pad_right(0))
            direction_inputs = CODE_RIGHT;
        else if (pad_left(0))
            direction_inputs = CODE_LEFT;
    }
    switch (screen_step_number) {
    case 0:
        CODE_STEP(direction_inputs == CODE_UP && continues_left <= 3)
        break;
    case 1:
        CODE_STEP(direction_inputs == CODE_DOWN)
        break;
    case 2:
        CODE_STEP(direction_inputs == CODE_RIGHT)
        break;
    case 3:
        if (direction_inputs == CODE_LEFT) {
            continues_left = 10;
        } else if (direction_inputs) {
            screen_step_number = 0;
        }
        break;
    }
}

void countdown_screen_update(void) {
    frame_dividers_advance();
    if ((pad_a_or_c() || UNDECLARED(pad_start_flag)() || UNDECLARED(pad_b_live)())
        && (player.step == MOVE_CONTINUE_TRUDGE || player.step == MOVE_CONTINUE_STOP
            || player.step == MOVE_CONTINUE_WAIT)) {
        if (TAKEN_SIGN->own_6B != TAKEN_SIGN_OFF)
            TAKEN_SIGN->flags |= OBJ_ALIVE;
        music_play_countdown_end();
        sound_play(SOUND_COUNTDOWN_TAKEN);
        if (player.step != MOVE_CONTINUE_WAIT)
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_CONTINUE_JOLT);
        else {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_CONTINUE_FLIP);
            player.flags |= OBJ_FLIP;
        }
        player.frame = 0;
        object_set_state_and_step(&continue_screen_object, 0, 1);
    }
    object_speed_from_step(&player);
    player.speed_x = speed_to_frame_pixels(player.speed_x);
    switch (player.step) {
    case MOVE_CONTINUE_TRUDGE:
        if (player.x + player.offset_x <= 69) {
            object_set_state_and_step(&player, PLAYER_SPECIAL, MOVE_CONTINUE_STOP);
            player.frame = 0;
        }
        break;
    case MOVE_CONTINUE_STOP:
        if (player.frame > 6)
            player.speed_x = 0;
        break;
    case MOVE_CONTINUE_WAIT:
        if (++second_frame_count == 60) {
            countdown_seconds--;
            second_frame_count = 0;
        }
        break;
    case MOVE_CONTINUE_JOLT:
        if (OBJECT_ANIM_ENDS(&player) && frame_divider[2])
            player.flags |= OBJ_FLIP;
        break;
    case MOVE_CONTINUE_FLIP:
        player.flags |= OBJ_FLIP;
        if (player.x + player.offset_x > 180 && OBJECT_ANIM_ENDS(&player)) {
            object_set_step(&player, MOVE_CONTINUE_LAND);
            player.frame = 0;
        } else if (player.frame <= 63)
            player.speed_x = 0;
        break;
    case MOVE_CONTINUE_CARTWHEEL:
        if (player.x + player.offset_x > 175 && OBJECT_ANIM_ENDS(&player)) {
            object_set_step(&player, MOVE_CONTINUE_LAND);
            player.frame = 0;
        }
        break;
    case MOVE_CONTINUE_LAND:
        if (player.frame > 40)
            continue_screen_over = 1;
        if (player.frame > 16)
            player.speed_x = 0;
        break;
    }
    if (!frame_divider[2]) {
        player.x += player.speed_x;
        object_update_screen_pos(&player);
        object_animate(&player);
    }
    object_update_screen_pos(&continue_screen_object);
    object_animate(&continue_screen_object);
    if (TAKEN_SIGN->flags & OBJ_ALIVE) {
        object_animate(TAKEN_SIGN);
        if (OBJECT_ANIM_ENDS(TAKEN_SIGN)) {
            if (TAKEN_SIGN->own_6B != TAKEN_SIGN_OFF)
                continues_left--;
            TAKEN_SIGN->flags &= ~OBJ_ALIVE;
        }
    }
    if (countdown_seconds != COUNTDOWN_NONE)
        countdown_screen_read_code();
    else
        countdown_screen_update_ended();
}

/* countdown_seconds is -1 if the time ran out, and game_over stays set. */
void countdown_screen_finish(void) {
    if (countdown_seconds == COUNTDOWN_NONE) {
        game_over = 1;
        D_060A4B5F = 0;
    } else if (countdown_seconds != -1) {
        player_counters.lives = 3;
        player.hit_points = 2;
        player_counters.max_hit_points = 2;
        game_over = 0;
        UNDECLARED(level_load_own_picture)();
    } else
        D_060A4B5F = 0;
    camera_x = level_camera_saved_x;
    camera_y = level_camera_saved_y;
}

void countdown_screen_update_ended(void) {
    screen_finished = UNDECLARED(pad_b_live)() != 0;
    if (OBJECT_ANIM_ENDS(&player)) {
        screen_finished = 1;
    }
    if (screen_finished) {
        continue_screen_over = 1;
    }
}
