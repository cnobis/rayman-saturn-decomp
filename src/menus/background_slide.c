/* The title strip is on NBG0 and scrolls over the still on NBG1. Each menu sets a target and calls menu_slide_step
   every frame. */
#include "common.h"
#include "graphics.h"
#include "menus.h"

extern struct {
    s16 pos; /* scroll position, so the strip moves up as it grows */
    s16 target;
    s16 speed;
    s16 on;
} menu_slide;

/* Speeds up by 1 per frame. The limit drops as the target gets near. */
void menu_slide_step(void) {
    s16 distance;
    s16 dir;

    distance = menu_slide.target - menu_slide.pos;
    if (distance < 0) {
        dir = -1;
        distance = -distance;
    } else {
        dir = 1;
    }
    if (distance > 20) {
        if (++menu_slide.speed > 4)
            menu_slide.speed = 4;
    } else if (distance > 12) {
        if (++menu_slide.speed > 3)
            menu_slide.speed = 3;
    } else if (distance > 6) {
        if (++menu_slide.speed > 2)
            menu_slide.speed = 2;
    } else if (distance > 0) {
        if (++menu_slide.speed > 1)
            menu_slide.speed = 1;
    } else {
        menu_slide.speed = 0;
    }
    menu_slide.pos += dir * menu_slide.speed;
    if (menu_slide.on)
        UNDECLARED(vdp2_nbg0_scroll_y)(menu_slide.pos);
}

void menu_slide_start(void) {
    if (menu_slide.on == 0) {
        menu_slide.pos = -112;
        menu_slide.on = 1;
    }
}

void menu_slide_set_target(u8 place) {
    switch (place) {
    case TITLE_FOR_OPTIONS:
        menu_slide.target = 270; /* off the screen */
        break;
    case TITLE_FOR_START_MENU:
        menu_slide.target = 60;
        break;
    case TITLE_FOR_SAVES:
        menu_slide.target = -120;
        break;
    case TITLE_FOR_START_SCREEN:
        menu_slide.target = 40;
        break;
    case TITLE_FOR_QUESTIONS:
        menu_slide.target = 10;
        break;
    }
}

void menu_slide_stop(void) {
    menu_slide.on = 0;
}
