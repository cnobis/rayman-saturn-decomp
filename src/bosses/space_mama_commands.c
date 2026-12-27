/* Space Mama's command lists, and the patterns of pots she lays.

   A command usually sets a step, a target and a label of her script. The next one is due when she reaches the target or
   the script has waited long enough (object_at_target).

   She flies in inside her washing machine and climbs out. Hits move her from walking and shooting to jumping at the
   player, then to laying pots. After that she takes cover behind the machine, which absorbs the hits until it
   breaks. From then on she jumps, shoots and lays pots until she is defeated. */
#include "common.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object_types.h"
#include "player.h"
#include "progress.h"
#include "script.h"
#include "space_mama.h"

/* laid_last_column_x before the first column */
#define NO_COLUMN -32000

/* A pattern has eight rows, laid in parallel, and a column for every 36 pixels of flight. */
extern s16 **laid_patterns[7]; /* [pattern][row][column] */
extern u8 laid_row_columns[8]; /* column of each row, 255 before the first */
extern s16 laid_last_column_x; /* her x at the last column */

/* Entries of a pattern: the starting step of the pot. Turned ones face against her flight. Some values are
   duplicates. */
enum {
    POT_STEP_0,
    POT_STEP_2,
    POT_STEP_6,
    POT_STEP_4_TURNED,
    POT_STEP_0_AGAIN,
    POT_STEP_2_AGAIN,
    POT_STEP_6_TURNED,
    POT_STEP_4_TURNED_AGAIN,
    NO_POT
};

/* One step per hit. After the last the machine is gone. */
enum {
    MACHINE_STEP_FIRST = 37,
    MACHINE_STEP_LAST = 42
};

/* The bottom row stands 11 pixels below her feet, the others 11 pixels apart above it. */
void space_mama_lay_pots(Object *o) {
    Object *laid;
    s16 id;
    s16 n;
    s16 x;
    s16 own_x;
    u8 row;
    u8 step;
    u8 flip;

    /* Laid when she is within 8 pixels of the player's x. */
    if (laid_pattern_number == PATTERN_ONE_ON_PLAYER) {
        if (laid_last_column_x == NO_COLUMN) {
            n = player.x + player.offset_x;
            own_x = o->x + o->offset_x;
            if (n < own_x - 8 || n > own_x + 8)
                return;
            laid = level_objects.list;
            for (id = 0; id < level_objects.count; laid++, id++) {
                if (laid->type == TYPE_SPACE_POT && !(laid->flags & OBJ_ACTIVE)) {
                    laid->step = 0;
                    OBJECT_FLAGS(laid)->flip = 0;
                    laid->x = own_x - laid->offset_x;
                    laid->y = o->y + o->offset_y - laid->offset_y - 33;
                    laid->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                    laid->own_6B = 50;
                    break;
                }
            }
            laid_pattern_number = NO_PATTERN;
            laid_last_column_x = own_x;
            return;
        }
    }
    for (row = 0; row <= 7; row++) {
        if (laid_row_columns[row] == 7) {
            /* the last column */
            laid_pattern_number = NO_PATTERN;
            laid_row_columns[row] = 255;
            laid_last_column_x = NO_COLUMN;
        } else {
            x = o->x + o->offset_x;
            /* Only row 0 tests the distance. */
            if (row != 0 || ABS(x - laid_last_column_x) > 36) {
                laid_row_columns[row]++;
                switch (laid_patterns[laid_pattern_number][row][laid_row_columns[row]]) {
                case POT_STEP_0:
                case POT_STEP_0_AGAIN:
                    step = 0;
                    flip = 0;
                    break;
                case POT_STEP_2:
                case POT_STEP_2_AGAIN:
                    step = 2;
                    flip = OBJECT_FLAGS(o)->flip;
                    break;
                case POT_STEP_6:
                    step = 6;
                    flip = OBJECT_FLAGS(o)->flip;
                    break;
                case POT_STEP_6_TURNED:
                    step = 6;
                    flip = !OBJECT_FLAGS(o)->flip;
                    break;
                case POT_STEP_4_TURNED:
                case POT_STEP_4_TURNED_AGAIN:
                    step = 4;
                    flip = !OBJECT_FLAGS(o)->flip;
                    break;
                case NO_POT:
                    laid_pot_ids[row][laid_row_columns[row]] = -1;
                    x = 0; /* nothing to lay */
                    break;
                }
                if (x) {
                    laid = level_objects.list;
                    n = level_objects.count;
                    for (id = 0; id < n; laid++, id++) {
                        if (laid->type == TYPE_SPACE_POT && !(laid->flags & OBJ_ACTIVE)) {
                            laid->step = step;
                            OBJECT_FLAGS(laid)->flip = flip;
                            laid_pot_ids[row][laid_row_columns[row]] = id;
                            laid->frame = 0;
                            laid->x = x - laid->offset_x;
                            laid->y = o->y + o->offset_y - laid->offset_y + (row - 6) * 11;
                            laid->flags |= OBJ_ACTIVE | OBJ_ALIVE;
                            break;
                        }
                    }
                    if (id >= n)
                        laid_pot_ids[row][laid_row_columns[row]] = -1;
                }
                laid_last_column_x = o->x + o->offset_x;
            } else
                return;
        }
    }
}

/* Shows the first frame without waiting for the next update. */
void object_show_step(Object *o, u8 step) {
    object_set_state_and_step(o, 0, step);
    o->frame = 0;
    o->anim = o->states[0][step].anim;
}

/* TYPE_SPACE_MAMA in or behind the machine, TYPE_SPACE_MAMA_START in the open. The type sets the hit zones and the
   hit list, and which object the beams start from. */
void space_mama_set_type(Object *o, u8 as_space_mama) {
    if (as_space_mama)
        o->type = TYPE_SPACE_MAMA;
    else
        o->type = TYPE_SPACE_MAMA_START;
    o->hit_zones = type_hit_zones[o->type];
}

/* Returns the last command (255 for none). Script label 0 is a timed wait. Label 1 runs until she reaches the
   target. */
u8 space_mama_read_commands(Object *o) {
    Object *front;
    Object *machine;
    Object *fist;
    u8 command;
    s16 pick;
    s16 i;

    front = &level_objects.list[space_mama_front_id];
    machine = &level_objects.list[washing_machine_id];
    command = 255;
    /* a circle has to be finished first */
    if (space_mama_circle_angle == NO_CIRCLE) {
        while (boss_command_due) {
            command = space_mama_lists[boss_list_number][boss_list_index++];
            switch (command) {
            case MAMA_NEXT_LIST:
                boss_list_number++;
            case MAMA_REPEAT_LIST:
                boss_list_index = 0;
                boss_command_due = 1;
                break;
            case MAMA_RETURN:
                boss_list_number = interrupted_list_number;
                boss_list_index = interrupted_list_index;
                if (boss_list_index == 255)
                    boss_list_index++;
                boss_command_due = 1;
                interrupted_list_number = MAMA_NO_LIST;
                break;
            case MAMA_END_LEVEL:
                /* 4 frames before the end of her animation */
                player_target_x = NO_TARGET;
                level_ending = 1;
                o->script_arg = object_anim_frames_left(o, 1) - 4;
                boss_command_due = 0;
                break;
            case MAMA_FALL_DOWN_DEFEATED:
                /* the player stays where he is */
                object_set_state_and_step(o, 0, MAMA_STEP_DEFEATED);
                player_target_x = player.x;
                script_go_to_label(o, 0, 1);
                o->script_arg = 0;
                level_ending = 1;
                boss_command_due = 1;
                break;
            case MAMA_HIT_BEHIND_MACHINE:
                switch (machine->step) {
                case MACHINE_STEP_FIRST:
                case MACHINE_STEP_FIRST + 1:
                case MACHINE_STEP_FIRST + 2:
                case MACHINE_STEP_FIRST + 3:
                case MACHINE_STEP_FIRST + 4:
                    object_set_state_and_step(o, 0, MAMA_STEP_HIDDEN_HIT);
                    object_show_step(front, FRONT_STEP_HIT);
                    object_set_step(machine, machine->step + 1);
                    script_go_to_label(o, 0, 1);
                    machine->x = o->x;
                    machine->y = o->y;
                    machine->frame = 0;
                    boss_command_due = 0;
                    break;
                case MACHINE_STEP_LAST:
                    OBJECT_FLAGS(front)->alive = 0;
                    OBJECT_FLAGS(machine)->alive = 0;
                    boss_list_number = MAMA_LIST_AFTER_MACHINE;
                    boss_list_index = 0;
                    boss_command_due = 1;
                    break;
                }
                throw_from_part = NO_THROW;
                break;
            case MAMA_AVOID_FIST:
                /* Leaps over the fist toward where it came from. The distance is the speed of the step times the wait
                   in the script. */
                fist = &level_objects.list[fist_id];
                object_set_state_and_step(o, 0, MAMA_STEP_LEAPS);
                steer_target_y = o->y;
                if (fist->speed_x) {
                    script_go_to_label(o, 0, 1);
                    steer_target_x = o->states[0][MAMA_STEP_LEAPS].speed_right * o->script_arg / 16;
                    if (fist->speed_x < 0)
                        steer_target_x = o->x + steer_target_x;
                    else if (fist->speed_x > 0)
                        steer_target_x = o->x - steer_target_x;
                    steer_weight_x = 255;
                    steer_weight_y = 255;
                    steer_frame_divider = 1;
                    object_steer_to_target(o, 1, 255, 255);
                    script_go_to_label(o, 1, 1);
                } else {
                    script_go_to_label(o, 0, 1);
                }
                boss_command_due = 0;
                break;
            case MAMA_LEAVE_LEVEL:
                level_choose_next(o);
                level_change_requested = 1;
                progress_flags[0] |= SPACE_MAMA_DEFEATED;
                boss_command_due = 0;
                break;
            case MAMA_FACE_PLAYER:
                i = OBJECT_FLAGS(o)->flip;
                object_face_player(o);
                if (OBJECT_FLAGS(o)->flip != i) {
                    object_set_state_and_step(o, 0, MAMA_STEP_TURNS);
                    script_go_to_label(o, 0, 1);
                    boss_command_due = 0;
                } else {
                    boss_command_due = 1;
                }
                break;
            case MAMA_FLY_IN:
                space_mama_advance_count = 0;
                space_mama_hit_count = 0;
                o->layer = 3;
                space_mama_set_type(o, 1);
                object_set_state_and_step(o, 0, MAMA_STEP_IN_MACHINE);
                space_mama_put_on_edge(o, 0);
                o->flags &= ~OBJ_FLIP;
                o->x += -144;
                o->y = arena_ground_y - o->offset_y - 32;
                steer_target_x = arena_x_min - o->offset_x + 50;
                steer_target_y = o->y;
                steer_frame_divider = 1;
                steer_weight_x = 255;
                steer_weight_y = 255;
                object_steer_to_target(o, 1, 255, 255);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_CIRCLE:
                space_mama_set_type(o, 1);
                space_mama_circle_middle_x = o->x;
                space_mama_circle_middle_y = o->y - 60;
                space_mama_circle_angle = 4;
                space_mama_circle_step();
                object_steer_to_target(o, 1, 255, 255);
                steer_frame_divider = 1;
                steer_weight_x = 255;
                steer_weight_y = 255;
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_FLY_UP:
                space_mama_set_type(o, 1);
                steer_target_x = o->x + 110;
                steer_target_y = arena_ground_y - o->offset_y - 124;
                steer_frame_divider = 1;
                steer_weight_x = 255;
                steer_weight_y = 255;
                object_steer_to_target(o, 1, 255, 255);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_DROP:
                /* the y speed is left to gravity */
                space_mama_set_type(o, 1);
                object_set_state_and_step(o, 2, 1);
                steer_target_y = arena_ground_y - o->offset_y;
                steer_target_x = o->x;
                steer_frame_divider = 1;
                steer_weight_x = 255;
                steer_weight_y = 0;
                object_steer_to_target(o, 1, 255, 0);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_CLIMB_OUT:
                /* Her own sprite still includes the machine. The other two objects are only moved into place. */
                space_mama_set_type(o, 1);
                object_set_state_and_step(o, 0, MAMA_STEP_CLIMBS_OUT);
                front->x = o->x;
                front->y = o->y;
                machine->x = o->x;
                machine->y = o->y;
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_SHOW_MACHINE:
                space_mama_set_type(o, 0);
                object_set_state_and_step(machine, 0, MACHINE_STEP_FIRST);
                machine->flags |= OBJ_ALIVE;
                object_update_screen_pos(machine);
                boss_command_due = 1;
                break;
            case MAMA_WAIT_BEHIND_MACHINE:
                space_mama_set_type(o, 1);
                machine->flags |= OBJ_ALIVE;
                o->layer = 6;
                front->flags |= OBJ_ALIVE;
                object_set_state_and_step(o, 0, MAMA_STEP_HIDDEN_WAITS);
                object_show_step(front, FRONT_STEP_WAITS);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_REST:
                space_mama_set_type(o, 0);
                if (random_up_to(1))
                    object_set_state_and_step(o, 0, MAMA_STEP_STANDS);
                else
                    object_set_state_and_step(o, 0, MAMA_STEP_STANDS_2);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_WALK:
                /* as far as the step carries her during the wait of the script */
                space_mama_set_type(o, 0);
                space_mama_advance_count++;
                object_set_state_and_step(o, 1, 1);
                script_go_to_label(o, 0, 1);
                steer_target_y = o->y;
                steer_target_x = o->states[1][1].speed_right * o->script_arg / 16;
                if (o->flags & OBJ_FLIP)
                    steer_target_x = o->x + steer_target_x;
                else
                    steer_target_x = o->x - steer_target_x;
                steer_frame_divider = 1;
                steer_weight_x = 255;
                steer_weight_y = 255;
                object_steer_to_target(o, 1, 255, 255);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_AIM:
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_RAISES_PIN);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_SHOOT:
                /* part 5 is the pin */
                space_mama_set_type(o, 0);
                throw_from_part = 5;
                space_mama_beam_choice = 4;
                object_set_state_and_step(o, 0, MAMA_STEP_AIMS);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_AIM_HIGHER:
                switch (o->step) {
                case MAMA_STEP_HIDDEN_SHOOTS_LOW:
                    object_set_step(o, MAMA_STEP_HIDDEN_LOW_TO_MIDDLE);
                    object_show_step(front, FRONT_STEP_LOW_TO_MIDDLE);
                    break;
                case MAMA_STEP_HIDDEN_WAITS:
                case MAMA_STEP_HIDDEN_SHOOTS_MIDDLE:
                case MAMA_STEP_HIDDEN_LOW_TO_MIDDLE:
                    object_set_step(o, MAMA_STEP_HIDDEN_MIDDLE_TO_HIGH);
                    object_show_step(front, FRONT_STEP_MIDDLE_TO_HIGH);
                    break;
                }
                goto behind_machine;
            case MAMA_AIM_LOWER:
                switch (o->step) {
                case MAMA_STEP_HIDDEN_SHOOTS_HIGH:
                    object_set_step(o, MAMA_STEP_HIDDEN_HIGH_TO_MIDDLE);
                    object_show_step(front, FRONT_STEP_HIGH_TO_MIDDLE);
                    break;
                case MAMA_STEP_HIDDEN_WAITS:
                case MAMA_STEP_HIDDEN_SHOOTS_MIDDLE:
                case MAMA_STEP_HIDDEN_HIGH_TO_MIDDLE:
                    object_set_step(o, MAMA_STEP_HIDDEN_MIDDLE_TO_LOW);
                    object_show_step(front, FRONT_STEP_MIDDLE_TO_LOW);
                    break;
                }
            behind_machine:
                space_mama_set_type(o, 1);
                front->flags |= OBJ_ALIVE;
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_SHOOT_MIDDLE:
            case MAMA_SHOOT_HIGH:
            case MAMA_SHOOT_LOW:
                /* part 8 of the front object is the pin */
                space_mama_set_type(o, 1);
                throw_from_part = 8;
                space_mama_beam_choice = space_mama_lists[boss_list_number][boss_list_index++];
                switch (command) {
                case MAMA_SHOOT_HIGH:
                    object_set_state_and_step(o, 0, MAMA_STEP_HIDDEN_SHOOTS_HIGH);
                    object_show_step(front, FRONT_STEP_SHOOTS_HIGH);
                    break;
                case MAMA_SHOOT_MIDDLE:
                    object_set_state_and_step(o, 0, MAMA_STEP_HIDDEN_SHOOTS_MIDDLE);
                    object_show_step(front, FRONT_STEP_SHOOTS_MIDDLE);
                    break;
                case MAMA_SHOOT_LOW:
                    object_set_state_and_step(o, 0, MAMA_STEP_HIDDEN_SHOOTS_LOW);
                    object_show_step(front, FRONT_STEP_SHOOTS_LOW);
                    break;
                }
                front->flags |= OBJ_ALIVE;
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_LOWER_PIN:
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_LOWERS_PIN);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_BEGIN_JUMP:
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_BEGINS_JUMP);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_LEAVE_MACHINE:
                /* The machine is thrown off while she rises off the screen. Behind the machine her x is 100 pixels
                   further left than in the other steps. */
                space_mama_set_type(o, 0);
                machine->flags |= OBJ_ALIVE;
                o->layer = 3;
                machine->speed_y = -6;
                object_set_state_and_step(machine, 2, 1);
                machine->speed_x = OBJECT_STEP(machine).speed_left;
                level_objects.list[washing_machine_id].flags |= OBJ_ALIVE;
                object_set_state_and_step(o, 0, MAMA_STEP_SPINS);
                o->x += 100;
                goto rise;
            case MAMA_JUMP_FORWARD:
                /* Rises off the screen and drifts 80 pixels forward (soft steering). */
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_JUMPS);
            rise:
                steer_target_x = o->x;
                steer_target_y = arena_y_max - o->offset_y - 16;
                object_steer_to_target(o, 1, 255, 255);
                if (command == MAMA_JUMP_FORWARD) {
                    steer_weight_x = 32;
                    steer_weight_y = 32;
                    steer_frame_divider = 2;
                    if (o->flags & OBJ_FLIP)
                        steer_target_x += 80;
                    else
                        steer_target_x -= 80;
                }
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_COME_DOWN_TURNED:
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                goto come_down;
            case MAMA_COME_DOWN_AT_MACHINE:
                o->flags |= OBJ_FLIP;
            case MAMA_COME_DOWN_AT_EDGE:
            case MAMA_COME_DOWN_ON_PLAYER:
            come_down:
                space_mama_pause_frames = 60;
                space_mama_set_type(o, 0);
                space_mama_put_on_edge(o, OBJECT_FLAGS(o)->flip);
                if (command == MAMA_COME_DOWN_ON_PLAYER) {
                    steer_target_x = player.x + player.offset_x - o->offset_x;
                    o->x = steer_target_x;
                } else if (command == MAMA_COME_DOWN_AT_MACHINE) {
                    steer_target_x = level_objects.list[washing_machine_id].x + 100;
                    o->x = steer_target_x + 80;
                } else if (o->flags & OBJ_FLIP) {
                    steer_target_x = o->x + 48;
                    o->x = steer_target_x + 80;
                } else {
                    steer_target_x = o->x - 160;
                    /* Unreachable because this command always sets OBJ_FLIP. */
                    if (command == MAMA_COME_DOWN_AT_MACHINE)
                        steer_target_x += 112;
                    o->x = steer_target_x - 80;
                }
                o->y = arena_y_max - o->offset_y - 16;
                steer_target_y = o->y;
                steer_weight_x = 24;
                steer_weight_y = 24;
                steer_frame_divider = 1;
                object_steer_to_target(o, 1, 255, 255);
                steer_target_y = arena_ground_y - o->offset_y;
                object_set_state_and_step(o, 0, MAMA_STEP_SPINS);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                break;
            case MAMA_LAND:
                object_face_player(o);
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_LANDS);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_JUMP_FROM_MACHINE:
                /* her own sprite includes the machine again */
                space_mama_set_type(o, 1);
                OBJECT_FLAGS(front)->alive = 0;
                OBJECT_FLAGS(machine)->alive = 0;
                object_set_state_and_step(o, 0, MAMA_STEP_JUMPS_FROM_MACHINE);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_LAND_BEHIND_MACHINE:
                /* Her sprite shows the machine until MAMA_WAIT_BEHIND_MACHINE. */
                space_mama_set_type(o, 1);
                o->x -= 100;
                machine->flags &= ~OBJ_ALIVE;
                object_set_state_and_step(o, 0, MAMA_STEP_LANDS_BEHIND_MACHINE);
                script_go_to_label(o, 0, 1);
                boss_command_due = 0;
                break;
            case MAMA_FLY_AWAY:
                space_mama_set_type(o, 0);
                object_set_state_and_step(o, 0, MAMA_STEP_FLIES);
                steer_target_x = o->x;
                steer_target_y = arena_y_max - o->offset_y - 16;
                steer_weight_x = 255;
                steer_weight_y = 255;
                steer_frame_divider = 1;
                object_steer_to_target(o, 1, 255, 255);
                script_go_to_label(o, 1, 1);
                boss_command_due = 0;
                laid_pattern_number = NO_PATTERN;
                break;
            case MAMA_LAY_POTS:
                /* The height counts from 32 pixels above the ground. Pattern 255 is a random one except 1 and 6. */
                space_mama_set_type(o, 0);
                space_mama_put_on_edge(o, !OBJECT_FLAGS(o)->flip);
                if (o->flags & OBJ_FLIP) {
                    o->x -= 144;
                    steer_target_x = arena_x_max - (o->offset_x - SCREEN_WIDTH) + 144;
                } else {
                    o->x += 144;
                    steer_target_x = arena_x_min - o->offset_x - 144;
                }
                o->y = arena_ground_y - o->offset_y
                    - (space_mama_lists[boss_list_number][boss_list_index++] + 32);
                steer_target_y = o->y;
                object_set_state_and_step(o, 0, MAMA_STEP_FLIES);
                steer_weight_x = 255;
                steer_weight_y = 255;
                steer_frame_divider = 1;
                object_steer_to_target(o, 1, 255, 255);
                script_go_to_label(o, 1, 1);
                laid_pattern_delay = 41;
                laid_pattern_number = space_mama_lists[boss_list_number][boss_list_index++];
                if (laid_pattern_number == 255) {
                    do
                        laid_pattern_number = pick = random_up_to(6);
                    while ((u8)pick == 1 || (u8)pick == 6);
                }
                for (i = 0; i <= 7; i++)
                    laid_row_columns[i] = 255;
                laid_last_column_x = NO_COLUMN;
                boss_command_due = 0;
                break;
            case MAMA_TURN_AND_BREAK_POTS:
                space_mama_set_type(o, 0);
                OBJECT_FLAGS(o)->flip = !OBJECT_FLAGS(o)->flip;
                object_set_state_and_step(o, 0, MAMA_STEP_STANDS);
                script_go_to_label(o, 0, 1);
                space_pot_start_countdowns();
                boss_command_due = 0;
                break;
            }
        }
    }
    return command;
}
