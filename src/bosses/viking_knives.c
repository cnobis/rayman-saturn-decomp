/* Flight of the knives. Every knife takes its target from its slot and marks the slot as arrived when it is done
   with the current phase. The last knife of the round then advances knives_phase. Speeds are in 1/16 pixel per
   frame. */
#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "player.h"
#include "viking.h"

/* gravity period */
#define FALL_PERIOD 8

s16 pixels_to_sixteenths(s16 pixels) {
    return signed_shift_left(pixels, 4);
}

/* The first call launches the knife. Its upward speed depends on the distance. Later calls apply gravity. The 10 in
   speed_x is taken off both ways, so a throw to the right starts at 22/16 pixel per frame and one to the left at
   42/16. */
void knife_fly_arc(Object *o) {
    u8 slot;
    s16 dx;
    s16 dy;
    s16 speed_in_pixels;
    s16 launch_speed_y;
    s32 wide_dx; /* compiles differently without wide_dx, unit and factor */
    KnifeSlot *knife;
    u8 unit = 16;
    u8 factor = 8;

    slot = knife_slot_number(o);
    if (slot == NO_SLOT)
        return;
    dx = camera_x + object_slots[slot].x - (o->x + o->offset_x);
    dy = camera_y + object_slots[slot].y - (o->y + o->offset_y);
    knife = &object_slots[slot];
    if (knife->attack_delay != 0) {
        knife->attack_delay = 0;
        if (dx == 0) {
            o->speed_x = pixels_to_sixteenths(0);
            o->speed_y = pixels_to_sixteenths(-1);
        } else {
            speed_in_pixels = dx >= 0 ? 2 : -2;
            wide_dx = dx;
            launch_speed_y = -(factor * (dy * (speed_in_pixels * unit)) + dx * ((s16)wide_dx * factor))
                / (dx * speed_in_pixels * factor);
            o->speed_x = pixels_to_sixteenths(speed_in_pixels) - 10;
            o->speed_y = launch_speed_y;
        }
        object_show_speed_direction(o);
        o->layer = 3;
    } else {
        o->speed_y += 4;
        /* past the target it only falls */
        if (o->speed_x * dx < 0)
            o->speed_x = 0;
        object_show_speed_direction(o);
    }
}

/* Straight to the target at 4 pixels per frame, then waits for the others. In the rain it waits with the tip down.
   Otherwise it spins. */
void knife_fly_to_slot(Object *o) {
    KnifeSlot *knife;
    s16 dx;
    s16 dy;
    s16 longer;
    s16 frames;
    u8 slot;
    s16 speed;
    s32 pixels_per_frame;

    slot = knife_slot_number(o);
    if (slot == NO_SLOT)
        return;
    dx = camera_x + object_slots[slot].x - (o->x + o->offset_x);
    dy = camera_y + object_slots[slot].y - (o->y + o->offset_y);
    knife = &object_slots[slot];
    if (ABS(dx) > 3 || ABS(dy) > 3) {
        object_slots[slot].arrived = 0;
        /* frames is in 1/16, so the speeds come out in whole pixels */
        longer = ABS(dx) >= ABS(dy) ? ABS(dx) : ABS(dy);
        speed = 4;
        frames = signed_shift_left(longer, 4) / speed;
        pixels_per_frame = signed_shift_left(dx, 4) / frames;
        o->speed_x = pixels_to_sixteenths(pixels_per_frame);
        pixels_per_frame = signed_shift_left(dy, 4) / frames;
        o->speed_y = pixels_to_sixteenths(pixels_per_frame);
        object_show_speed_direction(o);
        o->layer = 3;
    } else {
        knife->arrived = 1;
        if (knives_mode != ROUND_RAIN && knives_mode != ROUND_RAIN_2) {
            if (o->state != KNIFE_IN_AIR || o->step != KNIFE_SPINS) {
                o->state = KNIFE_IN_AIR;
                o->step = KNIFE_SPINS;
            }
        } else
            o->frame = speed_direction_frame(0, 1);
        o->speed_x = 0;
        o->speed_y = 0;
        o->x = camera_x + object_slots[slot].x - o->offset_x;
        o->y = camera_y + object_slots[slot].y - o->offset_y;
        if (knives_all_arrived()) {
            knives_phase = KNIVES_ATTACK;
            knives_clear_arrived();
        }
    }
}

/* The knives leave the ground one by one at 2 pixels per frame. Each waits for its predecessor and then for its own
   delay. ATTACK_FALL knives stay where they are. */
void knife_gather_in_turn(Object *o) {
    KnifeSlot *knife;
    s16 dx;
    s16 dy;
    s16 longer;
    s16 frames;
    u8 slot;
    s16 speed;
    s32 pixels_per_frame;

    slot = knife_slot_number(o);
    if (slot == NO_SLOT)
        return;
    if (slot != 0 && object_slots[slot - 1].arrive_delay != 0)
        return;
    knife = &object_slots[slot];
    if (knife->arrive_delay == 0) {
        dx = 0;
        dy = 0;
        if (knife->attack_type != ATTACK_FALL) {
            dx = camera_x + knife->x - (o->x + o->offset_x);
            dy = camera_y + knife->y - (o->y + o->offset_y);
        }
        if (ABS(dx) > 1 || ABS(dy) > 1) {
            object_slots[slot].arrived = 0;
            longer = ABS(dx) >= ABS(dy) ? ABS(dx) : ABS(dy);
            speed = 2;
            frames = signed_shift_left(longer, 4) / speed;
            pixels_per_frame = signed_shift_left(dx, 4) / frames;
            o->speed_x = pixels_to_sixteenths(pixels_per_frame);
            pixels_per_frame = signed_shift_left(dy, 4) / frames;
            o->speed_y = pixels_to_sixteenths(pixels_per_frame);
        } else {
            knife->arrived = 1;
            o->speed_x = pixels_to_sixteenths(0);
            o->speed_y = pixels_to_sixteenths(0);
            if (knife->attack_type != ATTACK_FALL) {
                o->x = camera_x + knife->x - o->offset_x;
                o->y = camera_y + knife->y - o->offset_y;
            }
            if (knives_all_arrived()) {
                knives_phase = KNIVES_ATTACK;
                knives_clear_arrived();
            }
        }
    } else {
        knife->arrive_delay--;
    }
}

/* Never called. Same as knife_gather_in_turn, but moves all knives at once. */
void knife_gather(Object *o) {
    KnifeSlot *knife;
    s16 dx;
    s16 dy;
    s16 longer;
    s16 frames;
    s16 speed;
    s32 pixels_per_frame;
    u8 slot;

    slot = knife_slot_number(o);
    if (slot == NO_SLOT)
        return;
    knife = &object_slots[slot];
    dx = 0;
    dy = 0;
    if (knife->attack_type != ATTACK_FALL) {
        dx = camera_x + knife->x - (o->x + o->offset_x);
        dy = camera_y + knife->y - (o->y + o->offset_y);
    }
    if (ABS(dx) > 1 || ABS(dy) > 1) {
        object_slots[slot].arrived = 0;
        longer = ABS(dx) >= ABS(dy) ? ABS(dx) : ABS(dy);
        speed = 2;
        frames = signed_shift_left(longer, 4) / speed;
        pixels_per_frame = signed_shift_left(dx, 4) / frames;
        o->speed_x = pixels_to_sixteenths(pixels_per_frame);
        pixels_per_frame = signed_shift_left(dy, 4) / frames;
        o->speed_y = pixels_to_sixteenths(pixels_per_frame);
    } else {
        knife->arrived = 1;
        o->speed_x = pixels_to_sixteenths(0);
        o->speed_y = pixels_to_sixteenths(0);
        if (knife->attack_type != ATTACK_FALL) {
            o->x = camera_x + knife->x - o->offset_x;
            o->y = camera_y + knife->y - o->offset_y;
        }
        if (knives_all_arrived()) {
            knives_phase = KNIVES_ATTACK;
            knives_clear_arrived();
        }
    }
}

#define KEEP_AIM(slot) \
    object_slots[slot].direction_frame = direction; \
    object_slots[slot].launch_speed_x = vx; \
    object_slots[slot].launch_speed_y = vy; \
    object_slots[slot].shake_count--
#define TAKE_AIMED_SPEED(o, slot) \
    (o)->speed_x = object_slots[slot].launch_speed_x; \
    (o)->speed_y = object_slots[slot].launch_speed_y
#define MARK_UNDER_WAY(slot) \
    object_slots[slot].shake_count = SHAKE_BEGINS; \
    object_slots[slot].attack_delay = 0; \
    object_slots[slot].arrived = 0

/* The knives attack one by one. Each waits for its predecessor and then for its own delay. A knife that flies at the
   player or sideways first spins until it points the right way, then shakes briefly as a warning. When the last one has
   left the level the round is over, or the whole fight if the viking has no hit points left. */
void knife_attack(Object *o) {
    u8 slot;
    s16 vx;
    s16 step;
    s16 vy;
    s16 dx;
    s16 dy;
    s16 x;
    s16 y;
    s16 longer;
    s16 frames;
    s16 speed;
    u8 direction;

    slot = knife_slot_number(o);
    if (slot == NO_SLOT)
        return;
    if (slot != 0 && object_slots[slot - 1].attack_delay != 0)
        return;
    if (object_slots[slot].attack_delay == 0) {
        if (object_slots[slot].arrived)
            return;
        x = KNIFE_OF_SLOT(slot).x + KNIFE_OF_SLOT(slot).offset_x;
        y = KNIFE_OF_SLOT(slot).y + KNIFE_OF_SLOT(slot).offset_y;
        if (x >= -20 && x <= camera_x_max + 340 && y >= -20 && y <= camera_y_max + 244)
            return;
        object_slots[slot].arrived = 1;
        KNIFE_OF_SLOT(slot).flags &= ~OBJ_ACTIVE;
        KNIFE_OF_SLOT(slot).flags &= ~OBJ_ALIVE;
        if (!knives_all_arrived())
            return;
        knives_phase = KNIVES_GONE;
        if (level_objects.list[viking_id].hit_points != 0)
            return;
        boss_defeated = 1;
        level_ending = 1;
        progress_flags[0] |= VIKING_DEFEATED;
    } else if (object_slots[slot].attack_delay == 1) {
        if (object_slots[slot].shake_count == SHAKE_BEGINS) {
            object_slots[slot].x = player.x + player.offset_x;
            object_slots[slot].y = player.y + player.offset_y;
            dx = object_slots[slot].x - (o->x + o->offset_x);
            dy = object_slots[slot].y - (o->y + o->offset_y);
            switch (object_slots[slot].attack_type) {
            case ATTACK_PLAYER:
                step = KNIFE_FLIES_STRAIGHT;
                longer = ABS(dx) >= ABS(dy) ? ABS(dx) : ABS(dy);
                speed = 4;
                frames = signed_shift_left(longer, 4) / speed;
                vx = pixels_to_sixteenths(signed_shift_left(dx, 4) / frames);
                vy = pixels_to_sixteenths(signed_shift_left(dy, 4) / frames);
                direction = speed_direction_frame(vx, vy);
                break;
            case ATTACK_DOWN:
                step = KNIFE_FLIES_STRAIGHT;
                vx = pixels_to_sixteenths(0);
                vy = pixels_to_sixteenths(3);
                direction = speed_direction_frame(vx, vy);
                break;
            case ATTACK_SIDEWAYS:
                step = KNIFE_FLIES_STRAIGHT;
                vx = pixels_to_sixteenths(dx >= 0 ? 3 : -3);
                vy = pixels_to_sixteenths(0);
                direction = speed_direction_frame(vx, vy);
                break;
            case ATTACK_FALL:
                step = KNIFE_FALLS;
                vx = pixels_to_sixteenths(-1);
                vy = pixels_to_sixteenths(5);
                direction = speed_direction_frame(0, 1);
                break;
            }
            if (object_slots[slot].attack_type == ATTACK_FALL) {
                o->step = step;
                o->frame = direction;
                STOP_TUMBLING(o);
                KEEP_AIM(slot);
                TAKE_AIMED_SPEED(o, slot);
                MARK_UNDER_WAY(slot);
                START_TUMBLING(o);
                o->counts[0] = 0;
                o->counts[1] = FALL_PERIOD;
            } else if (object_slots[slot].attack_type == ATTACK_DOWN) {
                o->step = step;
                o->frame = direction;
                KEEP_AIM(slot);
                TAKE_AIMED_SPEED(o, slot);
                MARK_UNDER_WAY(slot);
            } else if (o->frame == direction) {
                o->step = step;
                o->frame = direction;
                KEEP_AIM(slot);
            }
        } else if (object_slots[slot].shake_count == 0) {
            TAKE_AIMED_SPEED(o, slot);
            if (object_slots[slot].attack_type == ATTACK_FALL) {
                START_TUMBLING(o);
                o->counts[0] = 0;
                o->counts[1] = FALL_PERIOD;
            }
            MARK_UNDER_WAY(slot);
        } else {
            o->speed_x = 0;
            o->speed_y = 0;
            o->frame = object_slots[slot].direction_frame;
            if (object_slots[slot].shake_count & 1)
                o->y += 2;
            else
                o->y -= 2;
            if (object_slots[slot].shake_count > 0)
                object_slots[slot].shake_count--;
        }
    } else {
        if (object_slots[slot].attack_delay > 1)
            object_slots[slot].attack_delay--;
        if (object_slots[slot].attack_delay == 1)
            object_slots[slot].shake_count = SHAKE_BEGINS;
    }
}

/* The player can stand on a knife in the ground until the landing viking shakes it out. */
void knife_update(Object *o) {
    switch (o->state) {
    case KNIFE_IN_GROUND:
        if (o->step == KNIFE_STICKS) {
            o->flags2 |= OBJ2_CARRIES;
            o->speed_x = signed_shift_right(o->speed_x, 1);
            object_follow_ground(o);
            if (camera_shake_step == 1 || knives_phase == KNIVES_GATHER) {
                if (knives_phase != KNIVES_GATHER) {
                    knives_phase = KNIVES_GATHER;
                    knives_clear_arrived();
                }
                object_set_state_and_step(o, KNIFE_IN_AIR, KNIFE_PULLS_OUT);
            }
        }
        break;
    case KNIFE_IN_AIR:
        o->flags2 &= ~OBJ2_CARRIES;
        switch (o->step) {
        case KNIFE_FLIES_ARC:
            if (knives_phase == KNIVES_FLY_OUT)
                knife_fly_arc(o);
            break;
        case KNIFE_FLIES_STRAIGHT:
            if (knives_phase == KNIVES_ATTACK)
                knife_attack(o);
            else if (knives_phase == KNIVES_FLY_OUT)
                knife_fly_to_slot(o);
            break;
        case KNIFE_FALLS:
            if (knives_phase == KNIVES_ATTACK)
                knife_attack(o);
            else if (knives_phase == KNIVES_FLY_OUT)
                knife_fly_to_slot(o);
            /* on the way down it stops tumbling once it points up */
            if (o->speed_y >= 0 && o->frame == speed_direction_frame(0, -1))
                STOP_TUMBLING(o);
            break;
        case KNIFE_SPINS:
            if (knives_phase == KNIVES_GATHER)
                knife_gather_in_turn(o);
            else if (knives_phase == KNIVES_ATTACK)
                knife_attack(o);
            break;
        case KNIFE_PULLS_OUT:
            o->speed_x = pixels_to_sixteenths(0);
            o->speed_y = pixels_to_sixteenths(-1);
            if (OBJECT_ANIM_ENDS(o)) {
                o->speed_y = pixels_to_sixteenths(0);
                if (knives_phase == KNIVES_GATHER) {
                    knife_set_target(o);
                    object_set_state_and_step(o, KNIFE_IN_AIR, KNIFE_SPINS);
                } else {
                    object_set_state_and_step(o, KNIFE_IN_GROUND, KNIFE_STICKS);
                }
            }
            break;
        }
        break;
    }
}
