/* The notes of Mr Sax and the plan he launches them by.

   A plain note (TYPE_NOTE) bounces along until the player strikes it. That turns it into a blue one (the only kind that
   hurts Mr Sax). A lit bomb bursts into eight small notes when its timer runs out. The other bomb sets off a chain of
   bursts to both sides where it lands. The notes of TYPE_NOTE_IN_ROW stand along the way in the chase, and run off when
   Mr Sax gets close.

   Each level contains spare objects of every type, and a launch takes the first inactive one. */
#include "common.h"
#include "boss.h"
#include "effects.h"
#include "game.h"
#include "level.h"
#include "mr_sax.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"

typedef struct {
    u8 type;  /* 0 to 2 (added to TYPE_NOTE). Also the step it flies in */
    u8 unk_1; /* never read */
    s16 speed_x;
    s16 speed_y;
    s16 timer; /* frames until a lit bomb bursts */
    s16 unk_8;
} LaunchType;

/* Steps of a bomb in state 0 */
enum {
    BOMB_LANDED = 1,
    BOMB_ROW_TO_RIGHT = 2, /* a burst of the chain */
    BOMB_ROW_TO_LEFT = 3
};

/* Directions of the small notes. Odd ones are flipped. */
enum {
    UP_LEFT,
    UP_RIGHT,
    DOWN_LEFT,
    DOWN_RIGHT,
    LEFT,
    RIGHT,
    UP,
    DOWN
};

extern LaunchType launch_type_table[7];
extern LaunchPlanEntry launch_plans[LAUNCH_PLAN_ROWS][11];
extern s16 D_060BE874; /* never read */

/* Called when the level sets him up. */
void mr_sax_init(Object *o) {
    o->y = object_ground_y(o) - o->offset_y;
    object_update_screen_pos(o);
    o->flags |= OBJ_ALIVE;
    o->flags &= ~OBJ_ACTIVE;
    o->speed_x = 0;
    o->speed_y = 0;
    fight_phase = 0;
    boss_in_range = 0;
    launch_plan_row = 0;
    if (o->type == TYPE_MR_SAX)
        o->hit_points = mr_sax_state.saved_hit_points;
    mr_sax_state.hit_status = HIT_NONE;
    D_060BE874 = 0;
    mr_sax_state.countdown = 0;
}

/* side is 0 for the chain to the right and 1 for the one to the left. timer counts the bursts still to come. */
void note_bomb_start_next(Object *from, s16 side) {
    Object *o;
    s16 count;
    s16 i;
    s16 dx;

    if (from->timer <= 0)
        return;
    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        if (o->type == TYPE_NOTE_BOMB && !(o->flags & OBJ_ACTIVE)) {
            o->flags &= ~OBJ_FLIP;
            o->speed_y = 0;
            o->speed_x = 0;
            dx = from->offset_x >> 1;
            if (side)
                dx = -dx;
            o->x = from->x + dx;
            o->y = from->y;
            o->start_x = o->x;
            o->start_y = o->y;
            o->state = 0;
            o->step = side + BOMB_ROW_TO_RIGHT;
            script_go_to_label(o, 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ALIVE;
            o->flags2 &= ~OBJ2_SPLASHED;
            o->flags |= OBJ_ACTIVE;
            o->counts[0] = 0;
            o->timer = from->timer - 1;
            object_update_screen_pos(o);
            o->own_3C = 10; /* frames until the next burst */
            object_show_burst(o);
            return;
        }
    }
}

/* Three more bursts will follow on each side. */
void note_bomb_start_row(Object *o) {
    o->speed_x = 0;
    o->speed_y = 0;
    object_update_screen_pos(o);
    object_set_state_and_step(o, 0, BOMB_LANDED);
    object_play_sound(SOUND_NOTE_BOMB_LANDS, o->id);
    object_show_burst(o);
    o->own_3C = 10;
    o->timer = 3;
}

void note_update(Object *o) {
    s16 distance;
    u8 k;
    s16 shake;

    switch (o->type) {
    /* Trembles faster the closer Mr Sax is, and runs from him at 20 pixels. */
    case TYPE_NOTE_IN_ROW:
        if (o->speed_x != 0)
            break;
        distance = o->x + o->offset_x - mr_sax_state.hit_x;
        if (distance < 20) {
            object_set_state_and_step(o, 2, 0);
            o->speed_x = 3;
            o->flags |= OBJ_FLIP;
            break;
        }
        if (distance >= 200)
            break;
        k = (distance >> 3) - 2;
        if (k < 2)
            k = 2;
        shake = distance < 50 ? 2 : 1;
        if (frame_divider[k] < (k >> 1))
            o->x = o->start_x + shake;
        else
            o->x = o->start_x;
        break;

    case TYPE_NOTE_BOMB:
        if (o->state != 0)
            break;
        if (--o->own_3C != 0)
            break;
        switch (o->step) {
        case BOMB_LANDED:
            note_bomb_start_next(o, 1);
            /* falls through, the first burst starts both chains */
        case BOMB_ROW_TO_RIGHT:
            note_bomb_start_next(o, 0);
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        case BOMB_ROW_TO_LEFT:
            note_bomb_start_next(o, 1);
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            break;
        }
        break;

    /* The burst is drawn 30 pixels below the hit. */
    case TYPE_NOTE_BLUE:
        if (boxes_meet(o->x + o->offset_x - 8, o->y + o->offset_y - 8, 16, 16, mr_sax_state.hit_x,
                       mr_sax_state.hit_y, 20, 140)) {
            if (mr_sax_state.hit_status == HIT_NONE)
                mr_sax_state.hit_status = HIT_LANDED;
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            o->y += 30;
            object_play_sound(SOUND_NOTE_HITS_MR_SAX, o->id);
            object_show_burst(o);
        }
        break;
    }
}

/* Relies on the small notes being consecutive in the object list. Diagonal ones move 1 pixel per frame on each axis,
   the others 2. */
void small_note_send(Object *o, Object *src, s16 direction) {
    while (o->type == TYPE_SMALL_NOTE && (o->flags & OBJ_ACTIVE))
        o++;
    if (o->type != TYPE_SMALL_NOTE)
        return;
    if (direction <= DOWN_RIGHT) {
        OBJECT_FLAGS(o)->flip = direction % 2;
        o->speed_y = direction <= UP_RIGHT ? -1 : 1;
        o->speed_x = (o->flags & OBJ_FLIP) ? 1 : -1;
    } else {
        OBJECT_FLAGS(o)->flip = direction % 2;
        switch (direction) {
        case LEFT:
            o->speed_y = 0;
            o->speed_x = -2;
            break;
        case RIGHT:
            o->speed_x = 2;
            o->speed_y = 0;
            break;
        case UP:
            o->speed_x = 0;
            o->speed_y = -2;
            break;
        case DOWN:
            o->speed_x = 0;
            o->speed_y = 2;
            break;
        }
    }
    o->x = src->x;
    o->y = src->y;
    o->state = 2;
    o->step = 5;
    script_go_to_label(o, 1, 1);
    object_update_screen_pos(o);
    o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
    object_update_screen_pos(o);
}

/* Called when the timer runs out, or when the player strikes the bomb. Without a free small note it doesn't burst. */
void note_bomb_burst(Object *src) {
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;

    for (i = 0; i < count; i++, o++) {
        if (o->type == TYPE_SMALL_NOTE && !(o->flags & OBJ_ACTIVE)) {
            object_play_sound(SOUND_NOTE_BOMB_BURSTS, src->id);
            object_show_burst(src);
            small_note_send(o, src, UP_LEFT);
            o++;
            small_note_send(o, src, UP_RIGHT);
            o++;
            small_note_send(o, src, DOWN_LEFT);
            o++;
            small_note_send(o, src, DOWN_RIGHT);
            o++;
            small_note_send(o, src, LEFT);
            o++;
            small_note_send(o, src, RIGHT);
            o++;
            small_note_send(o, src, UP);
            o++;
            small_note_send(o, src, DOWN);
            ((ObjectFlags *)&src->flags_base)->active = 0;
            ((ObjectFlags *)&src->flags_base)->alive = 0;
            break;
        }
    }
}

/* A note that was standing hops up to the left. A flying one leaves at 4 pixels per frame in the direction of the
   fist. own_3C and timer are set but never read for this type. */
void object_turn_into_blue_note(Object *src) {
    Object *o;
    s16 count;
    s16 i;

    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        if (o->type == TYPE_NOTE_BLUE && !(o->flags & OBJ_ACTIVE)) {
            if (src->speed_x == 0) {
                o->flags &= ~OBJ_FLIP;
                o->speed_x = -1;
                o->speed_y = -4;
                o->counts[1] = 10;
                o->own_3C = 2;
            } else {
                o->speed_x = level_objects.list[fist_id].speed_x < 0 ? -4 : 4;
                if (o->speed_x < 0)
                    o->flags &= ~OBJ_FLIP;
                else
                    o->flags |= OBJ_FLIP;
                o->counts[1] = 255; /* almost no gravity: the speed grows once every 255 frames */
                o->own_3C = 1;
                o->speed_y = -1;
            }
            o->x = src->x;
            o->y = src->y;
            o->start_x = o->x;
            o->state = 2;
            o->step = 3;
            script_go_to_label(o, 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->counts[0] = 0;
            o->timer = 200;
            src->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            object_update_screen_pos(o);
            return;
        }
    }
}

/* Unlit bombs ignore the fist. A blue note can be struck again and picks up the speed of the fist. */
void launched_object_take_hit(Object *o) {
    switch (o->type) {
    case TYPE_NOTE:
    case TYPE_NOTE_IN_ROW:
        object_turn_into_blue_note(o);
        break;
    case TYPE_NOTE_BOMB_LIT:
        note_bomb_burst(o);
        break;
    case TYPE_NOTE_BLUE:
        o->speed_x += level_objects.list[fist_id].speed_x;
        o->speed_y = -1;
        o->counts[1] = 255;
        o->own_3C = 1;
        break;
    }
}

/* Notes bounce back with the speed they fell with, and slow ones a little faster. */
void launched_object_land(Object *o) {
    switch (o->type) {
    case TYPE_NOTE_BOMB:
        note_bomb_start_row(o);
        break;
    case TYPE_NOTE:
    case TYPE_NOTE_BLUE:
    case TYPE_NOTE_IN_ROW:
        o->speed_y = -ABS(o->speed_y);
        if (o->speed_y > -3)
            o->speed_y--;
        o->counts[0] = 10 - o->counts[0];
        object_update_screen_pos(o);
        break;
    }
}

void mr_sax_send_object(Object *self) {
    Object *o;
    s16 i;
    s16 count;

    for (i = 0, o = level_objects.list, count = level_objects.count; i < count; o++, i++) {
        if (o->type == launch_type_table[launch_type].type + TYPE_NOTE && !(o->flags & OBJ_ACTIVE)) {
            OBJECT_FLAGS(o)->flip = OBJECT_FLAGS(self)->flip;
            o->speed_y = launch_type_table[launch_type].speed_y;
            if (o->flags & OBJ_FLIP) {
                o->speed_x = launch_type_table[launch_type].speed_x;
                o->x = mr_sax_state.launch_x + 23 - o->offset_x;
            } else {
                o->speed_x = -launch_type_table[launch_type].speed_x;
                o->x = mr_sax_state.launch_x + 9 - o->offset_x;
            }
            o->y = mr_sax_state.launch_y - o->offset_y + 25;
            o->state = 2;
            o->step = launch_type_table[launch_type].type;
            script_go_to_label(o, 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ALIVE;
            o->flags2 &= ~OBJ2_SPLASHED;
            o->flags |= OBJ_ACTIVE;
            o->counts[0] = 0;
            o->counts[1] = 10;
            o->timer = launch_type_table[launch_type].timer;
            object_update_screen_pos(o);
            return;
        }
    }
}

u8 mr_sax_next_plan_entry(void) {
    launch_plan_entry.launch_type = launch_plans[launch_plan_row][launch_plan_index].launch_type;
    launch_plan_entry.pause = launch_plans[launch_plan_row][launch_plan_index].pause;
    launch_plan_entry.ends_row = launch_plans[launch_plan_row][launch_plan_index].ends_row;
    if (launch_plan_entry.ends_row != 0)
        launch_plan_index = 0;
    else
        launch_plan_index++;
    return launch_plan_entry.launch_type;
}

/* Outside the last fight he only has plain notes.

   Bug: after a turn he blows even if the plan's entry is a move. launch_type less one is then used as a row of the
   table. That is still valid for LAUNCH_THREE_HOPS, but the other two moves read past its end. */
void mr_sax_launch(Object *o) {
    if (o->type == TYPE_MR_SAX) {
        if (launch_type >= LAUNCH_THREE_HOPS)
            launch_type--;
        mr_sax_send_object(o);
        fight_action_count = launch_plan_entry.pause + 1;
        launch_type = mr_sax_next_plan_entry();
    } else {
        launch_type = 0;
        mr_sax_send_object(o);
    }
}
