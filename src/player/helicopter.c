/* A second press in the air starts the helicopter, which carries the player for 50 frames or until the next press. The
   super helicopter from the potion replaces it and has no time limit. Each further press lifts him a little, and a
   double press throws him forward. */
#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "pad.h"
#include "player.h"
#include "progress.h"

#define GLIDE_FALL_PERIOD 20  /* frames until he falls one pixel per frame faster */
#define QUICK_PRESS_FRAMES 20 /* longest gap of a double press */

extern u8 super_helicopter_press_count;
extern s16 D_060A5106;                  /* never read */

#define STEP(states) (states)[player.state][player.step]

/* jump_button_phase is 1 once the button was released after the jump, 2 during the second press, 3 after that and 4
   when the helicopter is over. player_update_air makes the step from even to odd. */
void player_update_air_move(void) {
    Step **states;

    states = player.states;
    if (STEP(states).flags & STEP_CAN_ACT_IN_AIR && jump_button_phase == 1 && JUMP_HELD()) {
        if (player_abilities[0] & CAN_SUPER_HELICOPTER && !(player_abilities[1] & FORCED_WALK)) {
            jump_button_phase = 2;
            object_set_step(&player, AIR_SUPER_HELICOPTER_START);
            STEP_GRAVITY(STEP(states)) = GRAVITY_TOWARD_1;
            STEP_GRAVITY(states[PLAYER_IN_AIR][AIR_SUPER_HELICOPTER]) = GRAVITY_BY_SECOND_COUNT;
            super_helicopter_was_lifted = 0;
            air_move_timer = -1;
            player.own_3E = -1;
            player.own_6B = 0;
            super_helicopter_press_count = 0;
            D_060A5106 = 0;
        } else if (player_abilities[0] & CAN_HELICOPTER && !(player_abilities[1] & FORCED_WALK)) {
            jump_button_phase = 2;
            object_set_step(&player, AIR_HELICOPTER_START);
            player.frame = 0;
            air_move_timer = 50;
            player.own_3E = -1;
        }
    }
    /* GRAVITY_BY_SECOND_COUNT marks the first frame of AIR_SUPER_HELICOPTER. */
    if (player.step == AIR_SUPER_HELICOPTER && STEP_GRAVITY(STEP(states)) == GRAVITY_BY_SECOND_COUNT) {
        STEP_GRAVITY(STEP(states)) = GRAVITY_BY_PERIOD;
        player.counts[0] = 0;
        player.counts[1] = GLIDE_FALL_PERIOD;
    }
    if ((jump_button_phase == 3 && JUMP_HELD()) || air_move_timer == 0) {
        if (player_abilities[0] & CAN_SUPER_HELICOPTER && !(player_abilities[1] & FORCED_WALK)) {
            if (player.step == AIR_SUPER_HELICOPTER && air_move_timer != 0) {
                player.counts[0] = 0;
                jump_button_phase = 2;
                super_helicopter_was_lifted = 1;
                STEP_GRAVITY(STEP(states)) = GRAVITY_BY_PERIOD;
                player.counts[1] = GLIDE_FALL_PERIOD;
                player.speed_y = -1;
                if (++super_helicopter_press_count > 1) {
                    if (quick_press_frames_left >= 0) {
                        if (!(player.flags & OBJ_FLIP) && player.speed_x <= -2 && pad_left(0))
                            player.speed_x = -48;
                        else if (player.flags & OBJ_FLIP && player.speed_x > 1 && pad_right(0))
                            player.speed_x = 48;
                        else if (player.speed_x == 0)
                            player.speed_y = -2;
                        air_move_timer = 70; /* has no effect when it runs out */
                        super_helicopter_press_count = 0;
                        player_accelerate_x(255, 0, signed_shift_left(player.speed_x, 4), push_x);
                    } else {
                        super_helicopter_press_count = 1;
                        quick_press_frames_left = QUICK_PRESS_FRAMES;
                    }
                } else {
                    quick_press_frames_left = QUICK_PRESS_FRAMES;
                }
            }
        } else {
            jump_button_phase = 4;
            object_set_step(&player, AIR_HELICOPTER_END);
            air_move_timer = -1;
            player.own_3E = 0;
        }
    }
}
