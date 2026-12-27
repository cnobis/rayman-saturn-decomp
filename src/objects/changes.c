#include "common.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "script.h"

extern s16 scatter_speeds_x[7];
extern s16 scatter_speeds_y[7];

/* active_ids starting one element early. The original addresses it separately. */
extern s16 active_ids_shifted[100];

void object_clear_gravity_counts(Object *o) {
    o->counts[0] = 0;
    o->counts[1] = 0;
}

/* push only counts for an object that is already in the air, and only while its speed is below 32. */
void object_thrown_by_fist(Object *o, s16 push) {
    if (o->state == STATE_IN_AIR) {
        if (ABS(o->speed_x) < 32)
            o->speed_x += push;
    }
    if (o->type == TYPE_SPIKED_BALL) {
        if (o->state == STATE_IN_AIR && o->step == 0)
            return;
        object_set_state_and_step(o, STATE_IN_AIR, 0);
    } else {
        if (o->state == STATE_IN_AIR && o->step == 2)
            return;
        object_set_state_and_step(o, STATE_IN_AIR, 2);
    }
    object_clear_gravity_counts(o);
}

/* Walkers fly out of a cage when it opens, and out of the player when he loses a life. The levels keep their walkers
   next to each other in the object list, so only 14 objects from the first walker on are searched. */
void object_scatter_walkers(Object *o, u8 count) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *walker;
    Object *end;
    s16 i;
    u8 parts;

    walker = level_find_type(TYPE_WALKER);
    end = walker + 14;
    i = 0;
    /* The player's walkers come out of all his parts in turn, others out of part 0. */
    if (o->type == TYPE_PLAYER)
        parts = player.anims[player.anim].count;
    else
        parts = 1;
    for (; walker < end; walker++) {
        if (!(walker->flags & OBJ_ACTIVE) && walker->type == TYPE_WALKER) {
            object_set_state_and_step(walker, STATE_IN_AIR, 0);
            walker->timer = 20;
            walker->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            walker->counts[0] = 0;
            walker->counts[1] = 5;
            walker->speed_y = scatter_speeds_y[i];
            walker->speed_x = scatter_speeds_x[i];
            if (walker->speed_x > 0) {
                walker->states[STATE_IN_AIR][0].speed_right = walker->speed_x;
                walker->states[STATE_IN_AIR][0].speed_left = -walker->speed_x;
                walker->flags |= OBJ_FLIP;
                script_go_to_label(walker, 2, 1);
            } else {
                walker->states[STATE_IN_AIR][0].speed_right = -walker->speed_x;
                walker->states[STATE_IN_AIR][0].speed_left = walker->speed_x;
                walker->flags &= ~OBJ_FLIP;
                script_go_to_label(walker, 2, 1);
            }
            walker->states[STATE_IN_AIR][1].speed_right = walker->states[STATE_IN_AIR][0].speed_right;
            walker->states[STATE_IN_AIR][1].speed_left = walker->states[STATE_IN_AIR][0].speed_left;
            object_part_box(o, i % parts, &x, &y, &w, &h);
            walker->x = x + (w >> 1) - walker->offset_x;
            walker->y = y + (h >> 1) - walker->offset_y;
            object_update_screen_pos(walker);
            walker->frame = 0;
            walker->anim = OBJECT_STEP(walker).anim;
            walker->flags2 &= ~OBJ2_SPLASHED;
            i++;
            if (i == count)
                break;
        }
    }
}

/* Hunters enter play 120 pixels later in level 3 of every world. The larger range of the fairy dust is set in Picture
   City and never reset. */
void level_init_type_tables(void) {
    u8 type;

    for (type = 0; type < TYPE_NONE; type++) {
        if (type == TYPE_HUNTER) {
            if (current_level == 3)
                type_range_extra[0][type] = -120;
            else
                type_range_extra[0][type] = 0;
        }
        if (type == TYPE_PLATFORM || type == TYPE_THIN_PLATFORM || type == TYPE_LIFT_CALLED) {
            if (current_world == WORLD_DREAM_FOREST)
                type_flags[type].carries_on_parts = 1;
            else
                type_flags[type].carries_on_parts = 0;
        }
        if (type == TYPE_FAIRY_DUST && current_world == WORLD_PICTURE_CITY)
            type_range_extra[0][type] = 150;
    }
}

void object_remove_at_anim_end(Object *o) {
    if (OBJECT_ANIM_ENDS(o)) {
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        if (o->type == TYPE_FAIRY_DUST) {
            o->x = FAR_AWAY;
            o->y = FAR_AWAY;
        }
    }
}

void object_take_fist_damage(Object *o) {
    if (o->hit_points < player_fist.damage)
        o->hit_points = 0;
    else
        o->hit_points -= player_fist.damage;
}

/* Speeds for a flight at the position in own_3A and own_38, where the caller has saved the player's x and y. The longer
   axis gets the full pace and the other one its share. If the shorter share comes out as 0, vx gets 16 more.

   An object cannot fly backward. If vx points behind it, vx is negated, and vy becomes 2 if it was 0. For a target at
   exactly the same height vx is computed with the wrong sign, which this correction hides as long as the object faces
   its target.

   The saved position then moves on in the same direction, so the object never reaches it. */
void object_aim_at_saved_position(Object *o, s16 *vx, s16 *vy, s16 pace_x, s16 pace_y) {
    s16 dx;
    s16 dy;
    s16 step_x;
    s16 step_y;
    s16 abs_dx;
    s16 abs_dy;

    *vx = 0;
    *vy = 0;
    dx = o->own_3A + player.offset_x - o->x - o->offset_x;
    dy = o->own_38 + player.offset_y - o->y - o->offset_y;
    abs_dx = ABS(dx);
    abs_dy = ABS(dy);
    if (dx != 0 && dy != 0) {
        if (abs_dx > abs_dy) {
            step_x = dx / abs_dy;
            step_y = dy / abs_dy;
            *vx = pace_x;
            if (dx <= 0)
                *vx = -pace_x;
            *vy = dy * pace_y / abs_dx;
            if (*vy == 0)
                *vx += dx > 0 ? 16 : -16;
        } else {
            step_y = dy / abs_dx;
            step_x = dx / abs_dx;
            *vy = pace_y;
            if (dy <= 0)
                *vy = -pace_y;
            *vx = dx * pace_x / abs_dy;
        }
    } else if (dy == 0) {
        *vx = pace_x;
        if (dx > 0)
            *vx = -pace_x;
        step_x = -1;
        if (dx > 0)
            step_x = 1;
        step_y = 0;
    } else {
        *vy = pace_y;
        if (dy <= 0)
            *vy = -pace_y;
        step_x = 0;
        step_y = -1;
        if (dy > 0)
            step_y = 1;
    }
    if ((!(o->flags & OBJ_FLIP) && *vx > 0) || ((o->flags & OBJ_FLIP) && *vx < 0)) {
        *vx = -*vx;
        if (*vy == 0)
            *vy = 2;
    }
    o->own_3A += step_x * 2;
    o->own_38 += step_y * 2;
}

/* Never called. It removes the id before the object's own, because the shift starts one entry too early. */
void active_ids_remove(Object *o) {
    Object *candidate;
    s16 i;
    s16 j;

    o->flags &= ~OBJ_ACTIVE;
    i = 0;
    candidate = &level_objects.list[active_ids[0]];
    while (i < active_count && candidate->id != o->id) {
        i++;
        candidate = &level_objects.list[active_ids[i]];
    }
    for (j = i; j <= active_count; j++)
        active_ids_shifted[j] = active_ids[j];
    active_count--;
}
