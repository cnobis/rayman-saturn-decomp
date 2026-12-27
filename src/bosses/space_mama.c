/* Space Mama's movement and shots, and her reaction to hits. The command lists are in space_mama_commands.c.

   Her shots are beams that first grow at the end of the rolling pin and then fly off. */
#include "common.h"
#include "boss.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "space_mama.h"

/* step flag */
#define STEP_OPEN_TO_HITS 128

/* The part she has to be hit on, which depends on her step */
enum {
    HIT_NEVER_COUNTS = -1,
    HIT_ON_PART_1 = 1,   /* costs a hit point */
    HIT_ON_NO_PART = 255 /* hit zones without a part (used behind the machine) */
};

/* Animations of the front object. A light glows at the tip of the pin, except in the variants shown while a beam
   grows there. */
enum {
    ANIM_SHOOTS_MIDDLE = 0,
    ANIM_SHOOTS_MIDDLE_BEAM_GROWS = 47,
    ANIM_SHOOTS_HIGH = 1,
    ANIM_SHOOTS_HIGH_BEAM_GROWS = 46,
    ANIM_SHOOTS_LOW = 28,
    ANIM_SHOOTS_LOW_BEAM_GROWS = 48
};

/* Steps of a beam. The longer ones take longer to grow. */
enum {
    BEAM_LONGEST = 2,
    BEAM_SHORT = 3,
    BEAM_LONGER = 4,
    BEAM_STEP_5 = 5 /* never started from the code */
};

/* link of a beam is the object that holds the pin, and own_3E the part of it. start is 1 in the first frame. */
void space_shot_hold_at_thrower(Object *o, u8 start) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *thrower;
    Step *step;

    thrower = &level_objects.list[o->link];
    object_part_box(thrower, o->own_3E, &x, &y, &w, &h);
    if (start) {
        /* Modifies the step table. space_shot_update restores it. */
        step = &OBJECT_STEP(thrower);
        switch (thrower->step) {
        case FRONT_STEP_SHOOTS_MIDDLE:
            step->anim = ANIM_SHOOTS_MIDDLE_BEAM_GROWS;
            break;
        case FRONT_STEP_SHOOTS_LOW:
            step->anim = ANIM_SHOOTS_LOW_BEAM_GROWS;
            break;
        case FRONT_STEP_SHOOTS_HIGH:
            step->anim = ANIM_SHOOTS_HIGH_BEAM_GROWS;
            break;
        }
        thrower->anim = step->anim;
        o->x = x - o->offset_x;
        if (thrower->flags & OBJ_FLIP) {
            o->command = COMMAND_GO_RIGHT;
            o->x += w - 5;
        } else {
            o->command = COMMAND_GO_LEFT;
            o->x += 5;
        }
    }
    o->speed_y = 0;
    o->y = y + (h >> 1) - (o->offset_y + o->own_5E[0]) / 2 + 2;
}

/* Behind the machine the pin belongs to the front object. */
void space_mama_shoot(Object *thrower) {
    Object *o;
    u8 step;
    u8 type;
    s16 n;
    s16 i;

    switch (space_mama_beam_choice) {
    case 1:
        step = BEAM_SHORT;
        type = TYPE_SPACE_SHOT;
        break;
    case 2:
        step = BEAM_LONGER;
        type = TYPE_SPACE_SHOT;
        break;
    case 3:
        step = BEAM_LONGEST;
        type = TYPE_SPACE_SHOT;
        break;
    case 4:
        step = BEAM_LONGER;
        type = TYPE_SPACE_SHOT_2;
        break;
    }
    i = 0;
    o = level_objects.list;
    n = level_objects.count;
    for (; i < n; o++, i++) {
        if (o->type == type && !(o->flags & OBJ_ACTIVE)) {
            if (thrower->type == TYPE_SPACE_MAMA)
                thrower = &level_objects.list[space_mama_front_id];
            o->link = thrower->id;
            o->own_3E = throw_from_part;
            o->flags &= ~OBJ_SCRIPT_ON;
            ((ObjectFlags *)&o->flags_base)->flip = ((ObjectFlags *)&thrower->flags_base)->flip;
            o->frame = 0;
            o->step = step;
            thrower->link = o->id;
            space_shot_hold_at_thrower(o, 1);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_update_screen_pos(o);
            break;
        }
    }
    throw_from_part = NO_THROW;
    space_mama_beam_choice = 0;
}

/* A hit sets OBJ_MARKED, which skips the movement for one frame. */
void space_mama_update(Object *o) {
    if (space_mama_pause_frames != 0) {
        space_mama_pause_frames--;
    } else if (space_mama_arena_ready(o) != 0) {
        if (boss_safe_frames != 0)
            boss_safe_frames--;
        if (!(o->flags & OBJ_MARKED)) {
            if (o->command == COMMAND_WAIT) {
                /* waiting, which is when she shoots */
                if (throw_from_part != NO_THROW)
                    space_mama_shoot(o);
                steer_target_x = NO_TARGET;
                steer_target_y = NO_TARGET;
                space_mama_circle_angle = NO_CIRCLE;
                o->speed_x = 0;
                o->speed_y = 0;
            } else {
                throw_from_part = NO_THROW;
                if (space_mama_circle_angle != NO_CIRCLE) {
                    space_mama_circle_step();
                } else if (laid_pattern_delay == 0 && laid_pattern_number != NO_PATTERN && o->state == 0
                           && o->step == MAMA_STEP_FLIES) {
                    space_mama_lay_pots(o);
                } else if (laid_pattern_delay != 0) {
                    laid_pattern_delay--;
                }
                object_steer_to_target(o, steer_frame_divider, steer_weight_x, steer_weight_y);
            }
            /* sets boss_command_due */
            object_at_target(o);
        }
        space_mama_read_commands(o);
    }
    o->flags &= ~OBJ_MARKED;
}

/* Moves on to the next list after enough hits. During the hit lists this changes the list to return to. */
void space_mama_pick_harder_list(void) {
    u8 *list;
    u8 *index;
    u8 old;

    if (boss_list_number == MAMA_LIST_HIT_START || boss_list_number == MAMA_LIST_HIT) {
        list = &interrupted_list_number;
        index = &interrupted_list_index;
    } else {
        list = &boss_list_number;
        index = &boss_list_index;
    }
    old = *list;
    switch (old) {
    case MAMA_LIST_WALKS:
        if (space_mama_hit_count > 1 && space_mama_advance_count > 2) {
            *list = MAMA_LIST_JUMPS;
            space_mama_advance_count = 0;
        }
        break;
    case MAMA_LIST_JUMPS:
        if (space_mama_hit_count > 2)
            *list = MAMA_LIST_LAYS_POTS;
        break;
    case MAMA_LIST_LAYS_POTS:
    case MAMA_LIST_GOES_TO_MACHINE:
    case MAMA_LIST_BEHIND_MACHINE:
        break;
    }
    if (old != *list) {
        *index = 0;
        space_mama_hit_count = 0;
    }
}

/* Skips the rest of an interrupted action, so that the list resumes with a new one. The argument is unused. */
void space_mama_save_list_index(Object *o) {
    s32 again;
    u8 index;

    do {
        again = 0;
        switch (space_mama_lists[boss_list_number][boss_list_index]) {
        case MAMA_REPEAT_LIST:
            boss_list_index = 0;
            again = 1;
            break;
        case MAMA_NEXT_LIST:
            boss_list_number++;
            again = 1;
            boss_list_index = 0;
            break;
        case MAMA_SHOOT_HIGH:
        case MAMA_SHOOT_LOW:
            boss_list_index++;
        case MAMA_REST:
        case MAMA_SHOOT:
        case MAMA_LOWER_PIN:
        case MAMA_LAND:
        case MAMA_AIM:
        case MAMA_AIM_HIGHER:
        case MAMA_AIM_LOWER:
        case MAMA_WAIT_BEHIND_MACHINE:
            boss_list_index++;
            again = 1;
            break;
        case MAMA_LAY_POTS:
            /* Stops on the pattern byte, which is one short of the next command. MAMA_JUMP_FORWARD has to share this
               ending. */
            index = boss_list_index + 2;
            goto set_index;
        case MAMA_TURN_AND_BREAK_POTS:
            /* Would loop forever, because the index doesn't change. */
            again = 1;
            break;
        case MAMA_JUMP_FORWARD:
            /* back to MAMA_BEGIN_JUMP */
            if (boss_list_index != 0) {
                index = boss_list_index - 1;
            set_index:
                boss_list_index = index;
                again = 1;
            }
            break;
        }
    } while (again);
    interrupted_list_index = boss_list_index;
    interrupted_list_number = boss_list_number;
}

/* Any hit that counts starts a hit list and makes her safe for 255 frames, but only one on part 1 costs a hit point. */
void space_mama_take_hit(Object *o, s16 part) {
    s16 wanted;

    if (!(OBJECT_STEP(o).flags & STEP_OPEN_TO_HITS))
        return;
    if (boss_safe_frames != 0)
        return;
    switch ((o->state << 8) + o->step) {
    case MAMA_STEP_HIDDEN_WAITS:
    case MAMA_STEP_HIDDEN_SHOOTS_MIDDLE:
    case MAMA_STEP_HIDDEN_SHOOTS_HIGH:
    case MAMA_STEP_HIDDEN_HIGH_TO_MIDDLE:
    case MAMA_STEP_HIDDEN_MIDDLE_TO_HIGH:
    case MAMA_STEP_HIDDEN_MIDDLE_TO_LOW:
    case MAMA_STEP_HIDDEN_LOW_TO_MIDDLE:
    case MAMA_STEP_HIDDEN_SHOOTS_LOW:
        wanted = HIT_ON_NO_PART;
        break;
    case MAMA_STEP_LEAPS:
    case MAMA_STEP_JUMPS_FROM_MACHINE:
    case MAMA_STEP_CLIMBS_OUT:
    case MAMA_STEP_BEGINS_JUMP:
    case MAMA_STEP_JUMPS:
    case MAMA_STEP_FLIES:
    case MAMA_STEP_START:
    case MAMA_STEP_IN_MACHINE:
        wanted = HIT_NEVER_COUNTS;
        break;
    default:
        wanted = HIT_ON_PART_1;
        break;
    }
    if (wanted != part)
        return;
    if (wanted == HIT_ON_PART_1) {
        player_fist.damage = 1;
        object_take_fist_damage(o);
        space_mama_hit_count++;
        space_mama_pick_harder_list();
    }
    if (o->hit_points) {
        if (boss_list_number != MAMA_LIST_HIT_START && boss_list_number != MAMA_LIST_HIT) {
            space_mama_save_list_index(o);
            if (o->type == TYPE_SPACE_MAMA_START)
                boss_list_number = MAMA_LIST_HIT_START;
            else
                boss_list_number = MAMA_LIST_HIT;
        }
    } else {
        boss_list_number = MAMA_LIST_DEFEATED;
        boss_defeated = 1;
    }
    boss_list_index = 0;
    boss_safe_frames = 255;
    boss_command_due = 1;
    o->flags |= OBJ_MARKED;
}

/* Once the beam has left, the light returns to the pin. */
void space_shot_update(Object *o) {
    u8 last_growing_frame;
    Object *thrower;
    Step *step;

    switch (o->step) {
    case BEAM_SHORT:
    case BEAM_STEP_5:
        last_growing_frame = 0;
        break;
    case BEAM_LONGER:
        last_growing_frame = 7;
        break;
    case BEAM_LONGEST:
        last_growing_frame = 14;
        break;
    }
    if (o->frame <= last_growing_frame)
        space_shot_hold_at_thrower(o, 0);
    else {
        thrower = &level_objects.list[o->link];
        if (thrower->link == o->id) {
            step = &OBJECT_STEP(thrower);
            switch (thrower->anim) {
            case ANIM_SHOOTS_HIGH_BEAM_GROWS:
                step->anim = ANIM_SHOOTS_HIGH;
                break;
            case ANIM_SHOOTS_MIDDLE_BEAM_GROWS:
                step->anim = ANIM_SHOOTS_MIDDLE;
                break;
            case ANIM_SHOOTS_LOW_BEAM_GROWS:
                step->anim = ANIM_SHOOTS_LOW;
                break;
            }
        }
    }
    object_speed_from_step(o);
}

/* own_6B is 0 for a pot that has no countdown yet. */
void space_pot_count_down(Object *o) {
    if (o->own_6B) {
        o->own_6B--;
        if (o->own_6B == 0)
            space_pot_break_up(o);
    }
}
