/* The line flickers because every link picks a new sprite and offset every few frames. */
#include "common.h"
#include "camera.h"
#include "graphics.h"
#include "level.h"
#include "player.h"

#define LINK_COUNT 30
#define LINK_GAP 5 /* pixels between two links */

typedef struct {
    s8 count; /* frames since the last change */
    s8 limit; /* changes when count exceeds it */
    u8 shift; /* pixels to the right and down */
    s8 look;  /* index into sprites */
} Blink;

extern Blink swing_links[LINK_COUNT];
/* Stops at 30. On a longer line the remaining links share the entry behind the array. */
extern s16 swing_link_number;

void swing_link_draw(s16 x, s16 y) {
    u8 sprites[8];
    Blink *link;
    Blink *same; /* same as link. Without it this compiles differently */
    u8 drawn;
    Object *owner;

    /* Sprites of the fist object */
    sprites[0] = 21;
    sprites[1] = 22;
    sprites[2] = 23;
    sprites[3] = 24;
    sprites[4] = 21;
    sprites[5] = 25;
    sprites[6] = 22;
    sprites[7] = 21;
    link = &swing_links[swing_link_number];
    same = link;
    link->count++;
    if (link->count > link->limit) {
        drawn = random_up_to(7);
        link->count = 0;
        link->limit = random_up_to(5);
        link->shift = drawn;
        link->look = drawn;
    }
    drawn = same->shift;
    x = x - camera_x + drawn - 8;
    y = y - camera_y + drawn;
    if (x > 0 && SCREEN_WIDTH - x > 0 && y > 0 && SCREEN_HEIGHT - y > 0) {
        owner = &level_objects.list[fist_id];
        sprite_draw(&owner->sprites[sprites[same->look]], x, y);
    }
    if (swing_link_number < LINK_COUNT)
        swing_link_number++;
}

void swing_line_draw(void) {
    Object *ring;
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 from_x;
    s16 from_y;
    s16 to_x;
    s16 to_y;

    if (player.state == PLAYER_SWINGING && (player.flags & OBJ_ACTIVE)) {
        ring = &level_objects.list[swing_pivot_id];
        swing_link_number = 0;
        object_part_box(&player, 1, &x, &y, &w, &h);
        from_x = x + (w >> 1);
        to_x = ring->x + ring->offset_x;
        from_y = y + (h >> 1) - 6;
        to_y = ring->y + ring->own_5E[0];
        dotted_line_walk(swing_link_draw, from_x, from_y, to_x, to_y, LINK_GAP, 100);
    }
}
