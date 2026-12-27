#include "common.h"
#include "graphics.h"
#include "world_map.h"

/* For sprite_draw_turned. Every second tile of a side is flipped. */
enum {
    TURN_FOR_RIGHT = 1,
    TURN_FOR_BOTTOM = 2,
    TURN_FOR_LEFT = 3,
    TURN_FOR_LEFT_FLIPPED = 5,
    TURN_FOR_BOTTOM_FLIPPED = 6,
    TURN_FOR_RIGHT_FLIPPED = 7
};

#define FRAME_TOP 45
#define OVERLAP 5 /* pixels, where two sides meet */

/* The frame is made of twelve copies of one tile: four each at the top and the bottom, two at each side. The map
   layer covers the whole screen, so filled boxes hide the corners and everything outside. */
void map_frame_draw(void) {
    void (*box)(s16 x, s16 y, s16 width, s16 height);
    SpriteInfo *tile;
    s16 frame_x;
    s16 x;
    s16 thickness;
    s16 right;
    s16 left;
    s16 y;
    s16 tile_height;
    s16 outer_right;
    s16 below;
    s16 height;

    tile = map_place_objects[24].sprites + 1;
    thickness = tile->height;
    x = 159 - tile->width * 2;
    frame_x = x;
    sprite_draw_flipped(tile, x, FRAME_TOP);
    x += tile->width;
    sprite_draw(tile, x, FRAME_TOP);
    x += tile->width;
    sprite_draw_flipped(tile, x, FRAME_TOP);
    x += tile->width;
    sprite_draw(tile, x, FRAME_TOP);
    right = x + tile->width;
    y = thickness + FRAME_TOP - OVERLAP;
    box = CALLED_AS(void (*)(s16, s16, s16, s16), box_draw_filled);
    box(left = frame_x - thickness + OVERLAP, FRAME_TOP, thickness - OVERLAP, thickness - OVERLAP);
    box(right, FRAME_TOP, thickness - OVERLAP, thickness);

    sprite_draw_turned(tile, left, y, TURN_FOR_LEFT);
    y += tile->width;
    sprite_draw_turned(tile, left, y, TURN_FOR_LEFT_FLIPPED);

    y = thickness + FRAME_TOP - OVERLAP;
    x = frame_x + (u16)tile->width * 4 - OVERLAP;
    sprite_draw_turned(tile, x, y, TURN_FOR_RIGHT_FLIPPED);
    y += tile->width;
    sprite_draw_turned(tile, x, y, TURN_FOR_RIGHT);
    y += tile->width;

    y -= OVERLAP;
    sprite_draw_turned(tile, frame_x, y, TURN_FOR_BOTTOM);
    x = frame_x + tile->width;
    sprite_draw_turned(tile, x, y, TURN_FOR_BOTTOM_FLIPPED);
    x += tile->width;
    sprite_draw_turned(tile, x, y, TURN_FOR_BOTTOM);
    x += tile->width;
    sprite_draw_turned(tile, x, y, TURN_FOR_BOTTOM_FLIPPED);
    box(left, y, thickness - OVERLAP, thickness);
    box(right, y, thickness - OVERLAP, thickness);

    /* Above, below, left and right of the frame. height is the outer height from here on. */
    tile_height = tile->height;
    left = frame_x - tile_height;
    height = tile->width;
    outer_right = left + (height * 2 + tile_height) * 2;
    height += tile_height;
    height += height;
    below = height + FRAME_TOP;
    box(0, 0, 319, FRAME_TOP);
    box(0, height + FRAME_TOP - 2 * OVERLAP, 320, 224 + 2 * OVERLAP - below);
    box(0, FRAME_TOP, left + OVERLAP, height - OVERLAP);
    box(outer_right - OVERLAP, FRAME_TOP, outer_right - left, height - OVERLAP);
}

/* Empty. The start screen and the questions about saved games call it. */
void menu_stub(void) {
}
