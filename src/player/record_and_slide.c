#include "common.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"

/* STAND_SLIDE */
enum {
    ANIM_SLIDE_FORWARD = 79,
    ANIM_SLIDE_BACKWARD = 80
};

void player_record_frame(void) {
    PlayerFrame *record = &player_record[player_record_index];

    record->x = player.x;
    record->y = player.y;
    record->state = player.state;
    record->step = player.step;
    record->anim = player.anim;
    record->frame = player.frame;
    record->flip = PLAYER_FLAGS->flip;
    record->scale = player.scale;
    if ((record->fist_flying = player_fist.flying) != 0) {
        Object *fist = &level_objects.list[fist_id];
        record->fist_x = fist->x;
        record->fist_y = fist->y;
        record->fist_anim = fist->anim;
        record->fist_frame = fist->frame;
        record->fist_flip = ((ObjectFlags *)&fist->flags_base)->flip;
    }
    player_record_index++;
    if (player_record_index >= 101) {
        player_record_index = 0;
        player_record_full = 1;
    }
}

void player_update_slide_step(void) {
    if (player.link != -1
        && (level_objects.list[player.link].type == TYPE_MONK_WITH_SIX_BALLS
            || level_objects.list[player.link].type == TYPE_MONK_WITH_DRUMS))
        return;
    if (player.state != PLAYER_STANDING)
        return;
    if (player.step == FIST_THROW || player.step == FIST_WIND_UP || player.step == FIST_WOUND_UP)
        return;
    if (ABS(player.speed_x) > 3 && player.step != STAND_SLIDE) {
        if (!(OBJECT_STEP(&player).flags & STEP_LOW) && player.step != STAND_LAND && player.step != STAND_LAND_SLIDE
            && player.step != STAND_LAND_SLIDE_END)
            object_set_state_and_step(&player, PLAYER_STANDING, STAND_SLIDE_START);
    } else if (ABS(player.speed_x) <= 2 && player.step == STAND_SLIDE && !(OBJECT_STEP(&player).flags & STEP_LOW))
        object_set_state_and_step(&player, PLAYER_STANDING, STAND_SLIDE_END);
}

/* Runs after object_animate, which has set the animation of the step. */
void player_update_slide_anim(void) {
    s16 facing;

    if (player.state == PLAYER_STANDING && player.step == STAND_SLIDE) {
        facing = (player.flags & OBJ_FLIP) ? 1 : -1;
        if (SIGN(player.speed_x) == facing)
            player.anim = ANIM_SLIDE_FORWARD;
        else
            player.anim = ANIM_SLIDE_BACKWARD;
    }
}

/* bud_update_stub is the update of TYPE_BUD. The others are never called. */
void player_stub_1(void) {
}

void bud_update_stub(void) {
}

void player_stub_2(void) {
}

void player_stub_3(void) {
}

/* He falls and slides on while the directions of the pad are ignored. In MODE_DYING nothing ends the fall. The life is
   lost with the last frame of the knockback, or at once in any other step. */
void player_update_dying(void) {
    player.timer = -1;
    scroll_dy = 0;
    scroll_dx = 0;
    object_update_screen_pos(&player);
    object_read_ground(&player);
    player_update_air();
    player_ground_physics();
    player_check_wall();
    if (player.speed_y > 0)
        player_move_down();
    else if (player.speed_y < 0)
        player_move_up();
    if (player.speed_x < 0)
        player_move_left();
    else if (player.speed_x > 0)
        player_move_right();
    fist_drop_carried(&level_objects.list[fist_id], 0);
    if (player_rides_pan == 1) {
        player_abilities_restore();
        player_rides_pan = 0;
    }
    if (OBJECT_ANIM_ENDS(&player) || !(player.state == PLAYER_IN_AIR && player.step == AIR_HIT)) {
        player_lose_life(&player);
        player.flags &= ~OBJ_ALIVE;
        death_countdown = 128;
        player_life_lost = 1;
        if (player_counters.lives >= 0) {
            player.hit_points = 2;
            player_counters.max_hit_points = 2;
        } else {
            player.hit_points = 0;
            player_counters.lives = 0;
            game_over = 1;
        }
    }
    object_animate(&player);
    player_record_frame();
}
