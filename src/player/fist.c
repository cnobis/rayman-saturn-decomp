/* How long the button is held sets the power and the range, and the power sets the speed. The fist brakes, turns and
   flies back to the hand. It can bring back an object, whose id is in its link. */
#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"

enum {
    CHARGE_FIRST = 5,   /* when the button goes down */
    CHARGE_IN_AIR = 32, /* there is no charging in the air */
    CHARGE_MAX = 63
};

/* From the center of the player's box to the hand (in pixels) */
#define HAND_DISTANCE 11

/* y that centers the object on the player's box */
#define Y_AT_PLAYER(o) (player_box_y + (player_box_h >> 1) - (((o)->offset_y + (o)->own_5E[0]) >> 1))

#define PLAYER_STEP_BITS(state, step) ((StepBits **)player.states)[state][step]

/* The step after each power is the way back. After a hit its animation starts at frame 7. */
void fist_turn_round(Object *o, u8 at_frame_7) {
    switch (o->step) {
    case FIST_POWER_1:
        object_set_step(o, FIST_POWER_1 + 1);
        break;
    case FIST_POWER_2:
        object_set_step(o, FIST_POWER_2 + 1);
        break;
    case FIST_POWER_3:
        object_set_step(o, FIST_POWER_3 + 1);
        break;
    case FIST_STRONG_1:
        object_set_step(o, FIST_STRONG_1 + 1);
        break;
    case FIST_STRONG_2:
        object_set_step(o, FIST_STRONG_2 + 1);
        break;
    case FIST_STRONG_3:
        object_set_step(o, FIST_STRONG_3 + 1);
        break;
    }
    if (at_frame_7)
        o->frame = 7;
}

void fist_update_screen_pos(void) {
    Object *fist = &level_objects.list[fist_id];

    fist->screen_y = (player_fist.y_fine >> 4) - camera_y;
    fist->screen_x = fist->x - camera_x;
}

void fist_launch(void) {
    Object *o;

    o = &level_objects.list[fist_id];
    if (player.state == PLAYER_IN_AIR && (player.step == AIR_SLIDE_JUMP_START || player.step == AIR_SLIDE_JUMP))
        object_set_step(&player, AIR_SLIDE_THROW);
    else if (player.state == PLAYER_IN_AIR && (player.step == AIR_PAN_JUMP_START || player.step == AIR_PAN_JUMP))
        object_set_step(&player, AIR_PAN_THROW);
    else if (!(player.state == PLAYER_IN_AIR
               && (player.step == AIR_RUN_JUMP || player.step == AIR_RUN_JUMP_2 || player.step == AIR_ROLL)))
        object_set_step(&player, FIST_THROW);
    if (player.state == PLAYER_STANDING) {
        if (player.flags & OBJ_FLIP)
            player_fine_speed_x -= player_fist.charge * 16;
        else
            player_fine_speed_x += player_fist.charge * 16;
    }
    player_fist.charging = 0;
    player_fist.flying = 1;
    player_fist.hit_something = 0;
    player_fist.returning = 0;
    ((ObjectFlagsAt *)o)->flip = ((ObjectFlagsAt *)&player)->flip;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    o->speed_y = 0;
    o->frame = 0;
    o->link = -1;
    object_set_state_and_step(o, o->start_state, o->start_step);
    o->anim = OBJECT_STEP(o).anim;
    o->x = player_box_x + (player_box_w >> 1) - o->offset_x;
    o->x += player.flags & OBJ_FLIP ? -5 : 5;
    player_fist.damage = signed_shift_right(player_fist.charge, 4) + 1;
    switch (o->start_step) {
    case FIST_STRONG_3:
        player_fist.damage += 2;
    case FIST_POWER_3:
        player_fist.speed = 11;
        break;
    case FIST_STRONG_2:
        player_fist.damage += 2;
    case FIST_POWER_2:
        player_fist.speed = 8;
        break;
    case FIST_STRONG_1:
        player_fist.damage += 2;
    case FIST_POWER_1:
        player_fist.speed = 5;
        break;
    }
    /* If he moves forward faster than 5, the excess is added to the fist. */
    if (player.flags & OBJ_FLIP && player_fine_speed_x > 0 || !(player.flags & OBJ_FLIP) && player_fine_speed_x < 0)
        player_fist.speed += MAX(ABS(player.speed_x) - 5, 0);
    player_fist.speed = MIN(player_fist.speed, 16);
    if (o->flags & OBJ_FLIP) {
        o->x += HAND_DISTANCE;
        o->speed_x = player_fist.speed;
    } else {
        o->x -= HAND_DISTANCE;
        o->speed_x = -player_fist.speed;
    }
    /* From here on charge is the remaining range. range_step first holds the distance in pixels that the fist should
       cover, then the amount per frame that uses up the range over that distance. */
    player_fist.range_step = player_fist.charge * 130 / 64 - (s16)(player_fist.speed * 3 - 40);
    player_fist.charge = signed_shift_left(player_fist.charge, 8);
    player_fist.launch_range = player_fist.charge;
    player_fist.range_step = player_fist.charge * player_fist.speed / player_fist.range_step;
    o->y = Y_AT_PLAYER(o);
    player_fist.y_fine = signed_shift_left(o->y, 4);
    fist_update_screen_pos();
}

/* On the ground he winds up first. In the air the fist leaves at once, and the gravity rule of the jump or the fall is
   patched into FIST_THROW. */
void fist_begin_charge(void) {
    if (!(OBJECT_STEP(&player).flags & STEP_CAN_ATTACK))
        return;
    if (player.state == PLAYER_IN_AIR) {
        if (player.speed_y > 0)
            PLAYER_STEP_BITS(PLAYER_IN_AIR, FIST_THROW).gravity = PLAYER_STEP_BITS(PLAYER_IN_AIR, AIR_FALL).gravity;
        else
            PLAYER_STEP_BITS(PLAYER_IN_AIR, FIST_THROW).gravity = PLAYER_STEP_BITS(PLAYER_IN_AIR, AIR_JUMP).gravity;
        player_fist.charge = CHARGE_IN_AIR;
        fist_launch();
        air_move_timer = -1;
        if (player_abilities[0] & CAN_SUPER_HELICOPTER)
            jump_button_phase = 0;
    } else {
        player_stop_moving();
        object_set_step(&player, FIST_WIND_UP);
        player_fist.charging = 1;
        player_fist.charge = CHARGE_FIRST;
    }
}

void fist_charge_more(void) {
    player_fist.charge++;
    if (player_fist.charge > CHARGE_MAX)
        player_fist.charge = CHARGE_MAX;
}

/* With to_player, or when the fist is no longer alive, the object ends up at the player. Otherwise it goes back to
   where the level put it. */
void fist_drop_carried(Object *o, u8 to_player) {
    Object *carried;

    if (o->link == -1)
        return;
    carried = &level_objects.list[o->link];
    carried->speed_x = 0;
    carried->speed_y = 0;
    o->link = -1;
    if (to_player || !(o->flags & OBJ_ALIVE)) {
        carried->x = player.x + player.offset_x - carried->offset_x;
        carried->y = player_box_y + (player_box_h >> 1) - (s16)(((carried->offset_y + carried->own_5E[0]) >> 1) + 5);
    } else {
        carried->x = carried->start_x;
        carried->y = carried->start_y;
    }
}

/* A hit on the player makes the fist drop its load. */
void fist_move_carried(Object *o) {
    Object *carried = &level_objects.list[o->link];

    carried->speed_x = o->speed_x;
    carried->speed_y = o->speed_y;
    if (player.timer != -1 || !(carried->flags & OBJ_ACTIVE))
        fist_drop_carried(o, 0);
}

/* Pulls the fist toward the player, which brakes it on the way out and accelerates it on the way back. */
void fist_change_speed(Object *o) {
    u8 change;

    if (ABS(o->speed_x) > 10)
        change = 2;
    else if (ABS(o->speed_x) > 7)
        change = 1;
    else
        change = frame_divider[2] != 0;
    if (o->flags & OBJ_FLIP)
        o->speed_x -= change;
    else
        o->speed_x += change;
}

void fist_take_back(Object *o) {
    player_fist.flying = 0;
    player_fist.hit_something = 0;
    player_fist.charge = CHARGE_FIRST;
    player_fist.returning = 0;
    o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    o->step = o->start_step;
    fist_drop_carried(o, 0);
}

/* The fist flies out while charge lasts and then brakes. returning is set in the single frame in which the speed is 0,
   or by fist_turn_back when the fist hits something. On the way back it is caught as soon as it has passed the
   hand. */
void fist_update_flight(Object *o) {
    s32 target_y; /* 1/16 pixel */
    s32 y_change;
    s32 target_x;
    s16 dx;
    s16 fine_speed_y;

    if (player_fist.flying != 0) {
        if (o->speed_x != 0) {
            if (player_fist.hit_something == 0)
                fist_check_hits();
            fist_update_screen_pos();
            o->y = player_fist.y_fine >> 4;
            if (player_fist.charge > 0) {
                if (player_fist.charge < player_fist.range_step)
                    player_fist.charge = 0;
                else
                    player_fist.charge -= player_fist.range_step;
                if (player_fist.charge == 0)
                    fist_turn_round(o, 0);
            } else if (player_fist.returning == 0) {
                fist_change_speed(o);
            } else if (player_fist.returning == 1) {
                if (ABS(o->speed_x) < player_fist.speed)
                    fist_change_speed(o);
                target_x = player_box_x + (player_box_w >> 1) - o->offset_x;
                if (o->flags & OBJ_FLIP)
                    target_x += HAND_DISTANCE;
                else
                    target_x -= HAND_DISTANCE;
                /* the hand is farther out while he climbs */
                if (player.state == PLAYER_CLIMBING) {
                    if (o->flags & OBJ_FLIP)
                        target_x += HAND_DISTANCE;
                    else
                        target_x -= HAND_DISTANCE;
                }
                target_y = Y_AT_PLAYER(o) << 4;
                if ((o->flags & OBJ_FLIP && o->x <= target_x) || (!(o->flags & OBJ_FLIP) && o->x >= target_x)) {
                    fist_take_back(o);
                } else {
                    /* Aims y so that it arrives together with x. */
                    y_change = target_y - player_fist.y_fine;
                    dx = target_x - o->x;
                    if (dx != 0)
                        y_change /= dx;
                    o->speed_y = y_change * o->speed_x;
                    fine_speed_y = o->speed_y;
                    if (fine_speed_y + player_fist.y_fine >= MIN(player_fist.y_fine, target_y)
                        && fine_speed_y + player_fist.y_fine <= MAX(player_fist.y_fine, target_y))
                        o->speed_y = fine_speed_y >> 4;
                    else
                        o->speed_y = (target_y - player_fist.y_fine) >> 4;
                }
            }
        } else {
            player_fist.returning = 1;
            if (o->flags & OBJ_FLIP)
                o->speed_x--;
            else
                o->speed_x++;
        }
        if (o->link != -1)
            fist_move_carried(o);
    }
}

void hit_flash_show_at_fist(void) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 flash_x;
    s16 flash_y;
    s16 flash_w;
    s16 flash_h;
    Object *flash;
    Object *fist;
    s16 i;
    s16 count;

    flash = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; flash++, i++) {
        if (flash->type == TYPE_HIT_FLASH && !(flash->flags & OBJ_ACTIVE)) {
            fist = &level_objects.list[fist_id];
            object_frame_box(fist, &x, &y, &w, &h);
            /* never read */
            object_frame_box(flash, &flash_x, &flash_y, &flash_w, &flash_h);
            flash->frame = 0;
            flash->x = x - flash->offset_x;
            if (fist->speed_x > 0)
                flash->x += w;
            flash->y = y + (h >> 1) - ((flash->offset_y + flash->own_5E[0]) >> 1);
            object_update_screen_pos(flash);
            flash->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            return;
        }
    }
}
