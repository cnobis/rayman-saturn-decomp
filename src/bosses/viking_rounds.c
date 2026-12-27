/* The rounds of the viking's fight, and where each knife goes. knife_modes_by_round has two modes per row. The next
   round takes the second one, or skips to the next row if the viking was hit. After four rows the table starts over
   with shorter delays. */
#include "common.h"
#include "enemies.h"
#include "level.h"
#include "object_types.h"
#include "viking.h"

/* first slot to the right of the gap (by knife_gap_index) */
extern u8 knife_gap_slots[8];

void viking_follow_ship(Object *o) {
    if (pirate_ship_id != -1) {
        Object *ship = &level_objects.list[pirate_ship_id];

        object_follow_part(o, ship, 6, -165, -94);
    } else {
        o->speed_x = 0;
        o->speed_y = 0;
    }
}

/* The first five knives of the level get the slots. The argument is unused. */
void knives_assign_slots(Object *viking) {
    u8 slot = 0;
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    u8 i;

    for (i = 0; i < count; o++, i++) {
        if (slot > 4)
            break;
        if (o->type == TYPE_KNIFE) {
            object_slots[slot].x = 0;
            object_slots[slot].y = 0;
            object_slots[slot].attack_delay = 1;
            object_slots[slot].arrive_delay = 1;
            object_slots[slot].shake_count = SHAKE_BEGINS;
            object_slots[slot].launch_speed_x = 0;
            object_slots[slot].launch_speed_y = 0;
            object_slots[slot].direction_frame = 0;
            object_slots[slot].arrived = 0;
            object_slots[slot].attack_type = ATTACK_NONE;
            object_slots[slot].object_id = i;
            o->flags &= ~OBJ_ALIVE;
            o->flags &= ~OBJ_ACTIVE;
            o->own_3C = slot;
            slot++;
        }
    }
}

void knives_clear_arrived(void) {
    u8 i;

    for (i = 0; i <= 4; i++)
        object_slots[i].arrived = 0;
}

u8 knives_all_arrived(void) {
    u8 count = 0;
    u8 i;

    for (i = 0; i <= 4; i++) {
        if (object_slots[i].arrived == 1)
            count++;
    }
    return count == knife_counts_by_mode[knife_modes_by_round[knives_mode_row][knives_mode_column]];
}

u8 knife_slot_number(Object *o) {
    u8 slot = o->own_3C;

    if (slot > 4)
        slot = NO_SLOT;
    return slot;
}

/* Splits 240 pixels into equal columns and returns the screen x of the middle of one. If the viking faces right the
   columns start at 80 instead to stay clear of her. */
s16 knife_slot_x(u8 column, u8 columns) {
    s16 x;

    if (columns == 0)
        x = 0;
    else {
        x = (column * 2 + 1) * (240 / (columns * 2));
        if (level_objects.list[viking_id].flags & OBJ_FLIP)
            x += 80;
    }
    return x;
}

s16 knife_row_y(s16 row, s16 spread) {
    s16 y;

    if (spread == 0)
        y = 44;
    else
        y = row * 16 + 44;
    return y;
}

/* Loops until it finds ground. */
s16 ground_y_below(s16 x, s16 y) {
    u8 tile;

    tile = tile_at(x, y);
    while (!tile_flags[tile].is_ground) {
        y += 16;
        tile = tile_at(x, y);
    }
    y = tile_ground_distance(tile, x & 15, 0) + (y & -16);
    return y;
}

/* Where the knife attacks from after it has come out of the ground. In the two side modes, knife 1 goes to one side
   of the screen and the others to the other, each at its own height. In all other modes it falls where it is. */
void knife_set_target(Object *self) {
    Object o; /* the original copies the whole struct */
    s16 x;
    s16 y;
    u8 slot;
    u8 second_column;

    slot = knife_slot_number(self);
    if (slot == NO_SLOT)
        return;
    o = KNIFE_OF_SLOT(slot);
    x = o.x + o.offset_x;
    y = o.y + o.offset_y;
    object_slots[slot].arrived = 0;
    switch (knives_mode) {
    case ROUND_ARC:
    case ROUND_RAIN:
    case ROUND_RAIN_2:
    case ROUND_AT_PLAYER:
        object_slots[slot].x = x;
        object_slots[slot].y = y;
        object_slots[slot].attack_type = ATTACK_FALL;
        object_slots[slot].attack_delay = 1;
        object_slots[slot].arrive_delay = 1;
        break;
    case ROUND_FROM_SIDES:
    case ROUND_FROM_SIDES_2:
        second_column = (knives_mode == ROUND_FROM_SIDES) * 4;
        if (slot == 1)
            object_slots[slot].x = knife_slot_x(second_column, 6);
        else
            object_slots[slot].x = knife_slot_x(4 - second_column, 6);
        object_slots[slot].y = knife_row_y(9 - slot, 1) + 8;
        object_slots[slot].attack_type = ATTACK_SIDEWAYS;
        /* both branches are the same in the original */
        if (slot == 0)
            object_slots[slot].attack_delay = 50;
        else
            object_slots[slot].attack_delay = 50;
        object_slots[slot].arrive_delay = 70;
        break;
    }
}

/* Knives start at part 6 of the viking (her throwing arm). */
void knife_send(u8 slot) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *o;
    KnifeSlot *knife;
    KnifeSlot *slots;

    if (slot >= knives_in_round)
        return;
    if (slot > 4)
        return;
    knife = &object_slots[slot];
    o = &level_objects.list[knife->object_id];
    if (o->flags & OBJ_ACTIVE)
        return;
    o->layer = 0;
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    knife->arrived = 0;
    if (knives_mode == ROUND_ARC || knives_mode == ROUND_FROM_SIDES || knives_mode == ROUND_FROM_SIDES_2) {
        object_set_state_and_step(o, KNIFE_IN_AIR, KNIFE_FLIES_ARC);
        o->anim = o->states[KNIFE_IN_AIR][KNIFE_FLIES_ARC].anim;
        knife->attack_type = ATTACK_NOT_YET;
        knife->x = knife_slot_x(slot, knives_in_round);
        /* level with her feet */
        knife->y = level_objects.list[viking_id].screen_y + level_objects.list[viking_id].offset_y - o->offset_y;
        knife->attack_delay = 1;
    } else {
        object_set_state_and_step(o, KNIFE_IN_AIR, KNIFE_FLIES_STRAIGHT);
        o->anim = o->states[KNIFE_IN_AIR][KNIFE_FLIES_STRAIGHT].anim;
        if (knives_mode == ROUND_AT_PLAYER) {
            knife->x = knife_slot_x(slot, knives_in_round);
            knife->y = knife_row_y(0, 0);
            knife->attack_type = ATTACK_PLAYER;
            knife->attack_delay = knife_attack_delay;
        } else {
            /* the gap is one column wide */
            if (slot >= knife_gap_slots[knife_gap_index])
                knife->x = knife_slot_x(slot + 1, knives_in_round + 1);
            else
                knife->x = knife_slot_x(slot, knives_in_round + 1);
            slots = object_slots; /* object_slots[slot] compiles differently here */
            knife = &slots[slot];
            knife->x -= slot * 4;
            knife->y = knife_row_y(0, 0);
            knife->attack_type = ATTACK_DOWN;
            if (slot == 0)
                knife->attack_delay = knife_attack_delay;
            else
                knife->attack_delay = 1;
        }
    }
    o->frame = 0;
    object_part_box(&level_objects.list[viking_id], 6, &x, &y, &w, &h);
    if (level_objects.list[viking_id].flags & OBJ_FLIP)
        x += w;
    o->x = x - o->offset_x;
    o->y = y - o->offset_y;
    o->start_x = o->x;
    o->start_y = o->y;
}

/* 16 directions as a frame number: 0 is down, 4 right, 8 up, 12 left. Exact diagonals are 2, 6, 10 and 14. Every
   other slope gets the frame next to the nearer axis. */
u8 speed_direction_frame(s16 speed_x, s16 speed_y) {
    s16 x;
    s16 y;
    s16 difference;
    u8 direction = 0;

    if (speed_x == 0)
        direction = speed_y < 0 ? 8 : 0;
    else if (speed_y == 0) {
        if (speed_x != 0)
            direction = speed_x > 0 ? 4 : 12;
    } else {
        /* computed for the upper right quadrant, then mirrored */
        x = ABS(speed_x);
        y = ABS(speed_y);
        difference = x - y;
        if (difference != 0)
            direction = difference >= 0 ? 5 : 7;
        else
            direction = 6;
        if (speed_x > 0) {
            if (speed_y > 0)
                direction = 8 - direction;
        } else if (speed_y < 0)
            direction = 16 - direction;
        else
            direction += 8;
    }
    return direction;
}

void object_show_speed_direction(Object *o) {
    o->frame = speed_direction_frame(o->speed_x, o->speed_y);
}

/* The box that hurts the player is 6 x 6 pixels at the tip of the blade. A horizontal knife hits with the whole
   blade, and one that falls without tumbling with its full height. Stuck in the ground it is harmless, so the box
   goes off the map. */
void knife_hit_box(Object *o, s16 *ox, s16 *oy, s16 *pw, s16 *ph) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;

    object_part_box(o, 0, &x, &y, &w, &h);
    *pw = 6;
    *ph = 6;
    if (o->state == KNIFE_IN_AIR && (o->step == KNIFE_FLIES_ARC || o->step == KNIFE_FLIES_STRAIGHT)) {
        switch (o->frame) {
        case 0:
            *ox = x + ((w - *pw) >> 1);
            *oy = y + h - *ph;
            break;
        case 1:
        case 2:
        case 3:
            *ox = x + w - *pw;
            *oy = y + h - *ph;
            break;
        case 4:
            *pw = w;
            *ox = x + w - *pw;
            *oy = y + ((h - *ph) >> 1);
            break;
        case 5:
        case 6:
        case 7:
            *ox = x + w - *pw;
            *oy = y;
            break;
        case 8:
            *ox = x + ((w - *pw) >> 1);
            *oy = y;
            break;
        case 9:
        case 10:
        case 11:
            *ox = x;
            *oy = y;
            break;
        case 12:
            *pw = w;
            *ox = x;
            *oy = y + ((h - *ph) >> 1);
            break;
        case 13:
        case 14:
        case 15:
            *ox = x;
            *oy = y + h - *ph;
            break;
        default:
            *ox = x + ((w - *pw) >> 1);
            *oy = y + h - *ph;
            break;
        }
    } else if (o->state == KNIFE_IN_AIR && o->step == KNIFE_FALLS && !(OBJECT_STEP(o).timing & 0xF0)) {
        *ph = h;
        *ox = x + ((w - *pw) >> 1);
        *oy = y;
    } else if ((o->state == KNIFE_IN_AIR && o->step == KNIFE_SPINS)
               || (o->state == KNIFE_IN_AIR && o->step == KNIFE_FALLS && OBJECT_STEP(o).timing & 0xF0)) {
        *ox = o->x + 128 - (*pw >> 1);
        *oy = o->y + 96 - (*ph >> 1);
    } else if (o->state == KNIFE_IN_AIR && o->step == KNIFE_PULLS_OUT) {
        *ox = x + ((w - *pw) >> 1);
        *oy = y + h - *ph;
    } else {
        *ox = -*pw;
        *oy = -*ph;
    }
}

void knives_begin_round(void) {
    u8 i;

    if (knives_mode == ROUND_RAIN || knives_mode == ROUND_RAIN_2) {
        knife_gap_index++;
        if (knife_gap_index > 4)
            knife_gap_index = 0;
    }
    if (viking_hit_this_round == 0) {
        knives_mode_column++;
        if (knives_mode_column == 2) {
            knives_mode_column = 0;
            knives_mode_row++;
            if (knives_mode_row == 4) {
                knives_mode_row = 0;
                viking_wait_frames -= 10;
                knife_attack_delay -= 10;
            }
        }
    } else {
        knives_mode_column = 0;
        knives_mode_row++;
        if (knives_mode_row == 4) {
            knives_mode_row = 0;
            viking_wait_frames -= 10;
            knife_attack_delay -= 10;
        }
    }
    if (viking_wait_frames < 100)
        viking_wait_frames = 100;
    if (knife_attack_delay < 50)
        knife_attack_delay = 50;
    knives_phase = KNIVES_FLY_OUT;
    knives_mode = knife_modes_by_round[knives_mode_row][knives_mode_column];
    knives_in_round = knife_counts_by_mode[knives_mode];
    viking_hit_this_round = 0;
    for (i = 0; i <= 4; i++) {
        KNIFE_OF_SLOT(i).flags &= ~OBJ_ACTIVE;
        KNIFE_OF_SLOT(i).flags &= ~OBJ_ALIVE;
    }
}
