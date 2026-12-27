/* The status display takes its sprites from an object that every level contains (status_sprites_id). The hit point bar
   of a boss uses sprites of the fist. */
#include "common.h"
#include "boss.h"
#include "graphics.h"
#include "last_fight.h"
#include "level.h"
#include "object_types.h"
#include "player.h"

/* status_sprites_id */
enum {
    SPRITE_HIT_POINTS = 17,      /* none left (one and two follow) */
    SPRITE_MORE_HIT_POINTS = 20, /* the same for the third and fourth hit point */
    SPRITE_LIVES = 27,
    SPRITE_DIGIT = 28,           /* 0 (the other digits follow) */
    SPRITE_TINGS = 56
};

/* fist_id */
enum {
    SPRITE_BAR_END = 60,
    SPRITE_BAR = 61,
    SPRITE_MOSKITO = 62,
    SPRITE_MR_STONE = 106,
    SPRITE_MR_SKOPS = 107,
    SPRITE_SPACE_MAMA = 108,
    SPRITE_MR_SAX = 109,
    SPRITE_MR_DARK = 110,
    SPRITE_VIKING = 111
};

#define DIGIT_WIDTH 16

extern s16 debug_counter; /* never written */

/* The sparkles that announce a new life or full health. own_6B is their delay in frames. */
void status_objects_draw(void) {
    Object *o;

    if (life_gain_object_id != -1) {
        o = &level_objects.list[life_gain_object_id];
        o->screen_x = 61 - o->offset_x;
        o->screen_y = 5 - o->own_5E[0];
        if (o->own_6B == 0)
            object_draw_parts(o);
    }
    if (full_health_object_id != -1) {
        o = &level_objects.list[full_health_object_id];
        o->screen_x = 66 - o->offset_x;
        o->screen_y = 14 - o->own_5E[0];
        if (o->own_6B == 0)
            object_draw_parts(o);
    }
}

/* The bar is anchored at the lower left and has six pixels per hit point. Lost points push it out of the screen to the
   left. A boss that starts with fewer than 29 points gets a bar that begins further left, and the portrait covers its
   end. */
void hit_point_bar_draw(Object *o) {
    Object *owner;
    s32 points;
    s32 first_points;
    s32 lost_pixels;
    s32 short_pixels;
    u8 pixels_per_point;
    s32 x;

    if (hit_point_bar_on == 0)
        return;
    points = o->hit_points;
    if (points == 0)
        return;
    owner = &level_objects.list[fist_id];
    first_points = o->start_hit_points;
    pixels_per_point = 6;
    lost_pixels = (first_points - points) * pixels_per_point;
    short_pixels = (29 - first_points) * pixels_per_point;
    x = 20 - short_pixels;
    x -= lost_pixels;
    object_sprite_draw(&owner->sprites, SPRITE_BAR, x, 205, 1);
    object_sprite_draw(&owner->sprites, SPRITE_BAR_END, 21 - short_pixels, 204, 1);
    switch (o->type) {
    case TYPE_MOSKITO:
        object_sprite_draw(&owner->sprites, SPRITE_MOSKITO, 0, 194, 1);
        break;
    case TYPE_RED_MOSKITO:
        object_sprite_draw(&owner->sprites, SPRITE_MOSKITO, 0, 194, 1);
        break;
    case TYPE_MR_STONE:
        object_sprite_draw(&owner->sprites, SPRITE_MR_STONE, 0, 194, 1);
        break;
    case TYPE_MR_STONE_WALKING:
        object_sprite_draw(&owner->sprites, SPRITE_MR_STONE, 0, 194, 1);
        break;
    case TYPE_SPACE_MAMA_START:
        object_sprite_draw(&owner->sprites, SPRITE_SPACE_MAMA, 0, 194, 1);
        break;
    case TYPE_SPACE_MAMA:
        object_sprite_draw(&owner->sprites, SPRITE_SPACE_MAMA, 0, 194, 1);
        break;
    case TYPE_VIKING:
        object_sprite_draw(&owner->sprites, SPRITE_VIKING, 0, 194, 1);
        break;
    case TYPE_MR_SKOPS:
        object_sprite_draw(&owner->sprites, SPRITE_MR_SKOPS, 0, 194, 1);
        break;
    /* Mr Dark's forms in the last fight */
    case TYPE_MIXED_VIKING:
        object_sprite_draw(&owner->sprites, SPRITE_MR_DARK, 0, 194, 1);
        break;
    case TYPE_MIXED_STONE_BIRD:
        object_sprite_draw(&owner->sprites, SPRITE_MR_DARK, 0, 194, 1);
        break;
    case TYPE_MIXED_BIRD:
        object_sprite_draw(&owner->sprites, SPRITE_MR_DARK, 0, 194, 1);
        break;
    case TYPE_MR_DARK_FIGHT:
        object_sprite_draw(&owner->sprites, SPRITE_MR_DARK, 0, 194, 1);
        break;
    case TYPE_MR_SAX:
        object_sprite_draw(&owner->sprites, SPRITE_MR_SAX, 0, 194, 1);
        break;
    case TYPE_MR_SAX_CHASING:
        object_sprite_draw(&owner->sprites, SPRITE_MR_SAX, 0, 194, 1);
        break;
    }
}

void status_display_draw(s16 time_left) {
    Object *owner;

    owner = &level_objects.list[status_sprites_id];
    if (time_left == NO_TIME_LIMIT) {
        object_sprite_draw_in_front(&owner->sprites, SPRITE_LIVES, 16, 5, 1);
        object_sprite_draw_in_front(&owner->sprites, SPRITE_TINGS, 244, 5, 1);
        object_sprite_draw_in_front(&owner->sprites, player_counters.shown_digits[0] + SPRITE_DIGIT, 55, 5, 1);
        object_sprite_draw_in_front(&owner->sprites, player_counters.shown_digits[1] + SPRITE_DIGIT, 70, 5, 1);
        /* 255 means that he is dead. */
        if (player.hit_points != 255) {
            object_sprite_draw_in_front(&owner->sprites, player_counters.shown_digits[3] + SPRITE_HIT_POINTS, 35, 27,
                                        1);
            if (player_counters.max_hit_points == 4)
                object_sprite_draw_in_front(&owner->sprites, player_counters.shown_digits[2] + SPRITE_MORE_HIT_POINTS,
                                            59, 27, 1);
        }
        object_sprite_draw_in_front(&owner->sprites, player_counters.ting_digits[0] + SPRITE_DIGIT, 276, 5, 1);
        object_sprite_draw_in_front(&owner->sprites, player_counters.ting_digits[1] + SPRITE_DIGIT, 290, 5, 1);
    } else {
        object_sprite_draw(&owner->sprites, SPRITE_TINGS, 14, 186, 1);
        object_sprite_draw(&owner->sprites, player_counters.ting_digits[0] + SPRITE_DIGIT, 46, 186, 1);
        object_sprite_draw(&owner->sprites, player_counters.ting_digits[1] + SPRITE_DIGIT, 60, 186, 1);
    }
    if (life_gain_object_id != -1 || full_health_object_id != -1)
        status_objects_draw();
    trail_scene_draw_text();
}

void status_draw_number_3_digits(s16 n, s16 x, s16 y) {
    s16 ones;
    s16 tens;
    s16 hundreds;
    Object *owner;

    owner = &level_objects.list[status_sprites_id];
    ones = n % 10;
    tens = (s16)(n / 10) % 10;
    hundreds = n / 100;

    object_sprite_draw(&owner->sprites, hundreds + SPRITE_DIGIT, x, y, 1);
    object_sprite_draw(&owner->sprites, tens + SPRITE_DIGIT, x + DIGIT_WIDTH, y, 1);
    object_sprite_draw(&owner->sprites, ones + SPRITE_DIGIT, x + 2 * DIGIT_WIDTH, y, 1);
}

void status_draw_number_5_digits(s16 n, s32 x, s32 y) {
    s8 ones;
    s8 tens;
    s8 hundreds;
    s8 thousands;
    s8 ten_thousands;
    Object *owner;

    owner = &level_objects.list[status_sprites_id];
    ones = n % 10;
    tens = (s16)(n / 10) % 10;
    hundreds = (s16)(n / 100) % 10;
    thousands = (s16)(n / 1000) % 10;
    ten_thousands = (s16)(n / 10000) % 10;

    object_sprite_draw(&owner->sprites, ten_thousands + SPRITE_DIGIT, x, y, 1);
    object_sprite_draw(&owner->sprites, thousands + SPRITE_DIGIT, x + DIGIT_WIDTH, y, 1);
    object_sprite_draw(&owner->sprites, hundreds + SPRITE_DIGIT, x + 2 * DIGIT_WIDTH, y, 1);
    object_sprite_draw(&owner->sprites, tens + SPRITE_DIGIT, x + 3 * DIGIT_WIDTH, y, 1);
    object_sprite_draw(&owner->sprites, ones + SPRITE_DIGIT, x + 4 * DIGIT_WIDTH, y, 1);
}

/* Never called. Prints the type of the tile at the player's feet. */
void debug_draw_player_tile(void) {
    status_draw_number_3_digits(
        CALLED_AS(s32 (*)(s16, s16), tile_at)(player.x + player.offset_x, player.y + player.offset_y), 260, 170);
}

/* Never called. */
void debug_draw_counter(void) {
    status_draw_number_5_digits(debug_counter, 20, 170);
}
