/* The figure on the start screen. It walks out to the left, crosses the screen, looks in from the right, crosses
   again and ends up standing in the middle. Start puts it there at once. */
#include "common.h"
#include "game.h"
#include "menus.h"

/* title_object.command */
enum {
    ACT_LEAVES_LEFT,
    ACT_CROSSES,
    ACT_LOOKS_IN,  /* from the right, until its steps bring it to a halt */
    ACT_ANIMATION, /* waits for the end of the animation */
    ACT_CROSSES_AGAIN,
    ACT_STANDS
};

/* title_object.state */
enum {
    STATE_STANDS,
    STATE_WALKS
};

#define STEP_STANDS_AFTER_START 2
#define MIDDLE_X 144

#define SCREEN_MIDDLE() (title_object.screen_x + title_object.offset_x)

void start_screen_object_init(void) {
    title_object.offset_x = 200;
    title_object.offset_y = 240;
    title_object.screen_x = 120;
    title_object.screen_y = -48;
    ((ObjectFlags *)&title_object.flags_base)->flip = 0;
    title_object.state = STATE_WALKS;
    title_object.step = 0;
    title_object.command = ACT_LEAVES_LEFT;
    ((ObjectFlags *)&title_object.flags_base)->flip = 0; /* already cleared above */
}

/* screen_finished comes in as 1 while Start is held. It is cleared here, and set again two frames after the button is
   released. */
void start_screen_object_update(void) {
    Step *step;
    u8 pace;

    step = &OBJECT_STEP(&title_object);
    pace = step->timing >> 4;
    title_object.speed_x = 0;
    if (pace && frame_divider[pace] == 0)
        object_speed_from_step(&title_object);
    title_object.screen_x += title_object.speed_x;
    if (screen_finished == 1) {
        title_object.command = ACT_STANDS;
        object_set_state_and_step(&title_object, STATE_STANDS, STEP_STANDS_AFTER_START);
        title_object.own_6B = 2;
        title_object.screen_x = MIDDLE_X - title_object.offset_x;
        title_object.flags &= ~OBJ_FLIP;
        screen_finished = 0;
    }
    switch (title_object.command) {
    case ACT_LEAVES_LEFT:
        if (SCREEN_MIDDLE() < -100) {
            title_object.command++;
            object_set_state_and_step(&title_object, STATE_WALKS, 1);
            title_object.screen_x = -title_object.offset_x - 60;
            title_object.flags |= OBJ_FLIP;
        }
        break;
    case ACT_CROSSES:
        if (SCREEN_MIDDLE() > 400) {
            title_object.command++;
            object_set_state_and_step(&title_object, STATE_WALKS, 2);
            title_object.screen_x = -title_object.offset_x + 350;
            title_object.frame = 0;
            title_object.flags &= ~OBJ_FLIP;
        }
        break;
    case ACT_LOOKS_IN:
        if (title_object.state == STATE_STANDS && title_object.step == 0)
            title_object.command++;
        break;
    case ACT_ANIMATION:
        if (OBJECT_ANIM_ENDS(&title_object)) {
            title_object.command++;
            object_set_state_and_step(&title_object, STATE_WALKS, 3);
            title_object.screen_x = -60 - title_object.offset_x;
            title_object.flags |= OBJ_FLIP;
        }
        break;
    case ACT_CROSSES_AGAIN:
        if (SCREEN_MIDDLE() > 400) {
            title_object.command++;
            object_set_state_and_step(&title_object, STATE_STANDS, 1);
            title_object.screen_x = MIDDLE_X - title_object.offset_x;
            title_object.flags &= ~OBJ_FLIP;
        }
        break;
    case ACT_STANDS:
        if (title_object.state == STATE_STANDS && title_object.step == STEP_STANDS_AFTER_START) {
            if (title_object.own_6B != 0)
                title_object.own_6B--;
            else
                screen_finished = 1;
        }
        break;
    }
    object_animate(&title_object);
}
