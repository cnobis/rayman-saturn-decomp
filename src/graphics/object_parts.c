/* Draws an object part by part. An animation keeps the parts of all its frames in one array, and each part places one
   sprite relative to the object's upper left corner. OBJ_FLIP mirrors the positions and the sprites about the column
   offset_x. */
#include "common.h"
#include "arithmetic.h"
#include "graphics.h"
#include "menus.h"
#include "object_types.h"
#include "player.h"

/* The second test cannot fail if the first one holds. */
#define PART_IS_BLANK(NUMBER) ((NUMBER) == 0 && (NUMBER) <= (u16)o->blank_sprite)

#define FLIPPED_X(PART) (o->offset_x * 2 - (PART).x - sprite->width)

/* A sprite can be flipped by the way it is stored, by the part and by the object. Two flips cancel each other out. */
#define AS_STORED (!(o->flags & OBJ_FLIP) ? (stored_flipped ^ 1 ^ part_flip) != 0 : (stored_flipped ^ part_flip) != 0)

/* Moves part 5 of animations 14 to 16 of the shrunken player 16 pixels to the left when he faces right. */
#define SMALL_PART_SHIFT (o->scale == 256 && i == 5 && o->anim >= 14 && o->anim <= 16 ? -16 : 0)

/* Pivot of the tilted player (from his upper left corner) */
#define TURN_X 72
#define TURN_Y 64

/* The object that walks across the start screen. Its sprites are in the world's sheet. */
void title_object_draw(void) {
    Object *o;
    u16 i;
    Anim *anim;
    FramePart *parts;
    SpriteInfo *sprite;
    s16 x;
    s16 y;
    s32 stored_flipped;
    s32 part_flip;
    u32 number;

    o = &title_object;
    anim = &o->anims[o->anim];
    parts = anim->parts + PART_COUNT(anim) * o->frame;
    if (o->screen_x < -256 || o->screen_x > SCREEN_WIDTH)
        return;
    if (o->screen_y < -256 || o->screen_y > SCREEN_HEIGHT)
        return;
    for (i = 0; i < PART_COUNT(anim); i++) {
        y = o->screen_y + parts[i].y;
        number = parts[i].sprite;
        if (PART_IS_BLANK(number))
            continue;
        sprite = o->sprites + number;
        if (sprite->has_pixels <= 0)
            continue;
        if (!(o->flags & OBJ_FLIP))
            x = parts[i].x + o->screen_x;
        else
            x = o->screen_x + FLIPPED_X(parts[i]);
        stored_flipped = sprite->stored_flipped;
        part_flip = parts[i].flip;
        if (AS_STORED)
            world_sprite_draw(sprite, x, y);
        else
            world_sprite_draw_flipped(sprite, x, y);
    }
}

/* The positions of the player's parts are scaled when he has shrunk, and on a slope they are rotated by
   player_draw_angle about a point near his feet. The sprites themselves always stay upright. */
void object_draw_parts(Object *o) {
    u16 i;
    Anim *anim;
    FramePart *parts;
    SpriteInfo *sprite;
    s16 x;
    s16 y;
    s32 angle;
    s32 cosine;
    s32 sine;
    s32 shift;
    s32 from_x;
    s32 from_y;
    s32 unused;
    s32 turned_x;
    s32 turned_y;
    s32 stored_flipped;
    s32 part_flip;
    u32 number;

    anim = &o->anims[o->anim];
    parts = anim->parts + PART_COUNT(anim) * o->frame;
    if (o->screen_x < -256 || o->screen_x > SCREEN_WIDTH)
        return;
    if (o->screen_y < -256 || o->screen_y > SCREEN_HEIGHT)
        return;
    if (o->type == TYPE_PLAYER) {
        for (i = 0; i < PART_COUNT(anim); i++) {
            if (player_draw_angle == 0) {
                y = o->screen_y + parts[i].y;
                number = parts[i].sprite;
                if (PART_IS_BLANK(number))
                    continue;
                sprite = o->sprites + number;
                if (!sprite->has_pixels)
                    continue;
                if (!(o->flags & OBJ_FLIP))
                    x = parts[i].x + o->screen_x;
                else {
                    shift = SMALL_PART_SHIFT;
                    x = shift + (o->screen_x + FLIPPED_X(parts[i]));
                }
                stored_flipped = sprite->stored_flipped;
                part_flip = parts[i].flip;
                if (AS_STORED)
                    sprite_draw(sprite, scale_x(o->scale, x), scale_y(o->scale, y));
                else
                    sprite_draw_flipped(sprite, scale_x(o->scale, x), scale_y(o->scale, y));
            } else {
                y = o->screen_y + parts[i].y;
                number = parts[i].sprite;
                if (PART_IS_BLANK(number))
                    continue;
                sprite = o->sprites + number;
                if (!sprite->has_pixels)
                    continue;
                if (!(o->flags & OBJ_FLIP))
                    x = parts[i].x + o->screen_x;
                else {
                    shift = SMALL_PART_SHIFT;
                    x = shift + (o->screen_x + FLIPPED_X(parts[i]));
                }
                angle = player_draw_angle;
                cosine = angle + 64;
                if (cosine > 255)
                    cosine -= 256;
                cosine = sine_table[cosine];
                sine = sine_table[angle];
                from_x = scale_x(o->scale, x) - o->screen_x - TURN_X;
                from_y = scale_y(o->scale, y) - o->screen_y - TURN_Y;
                turned_x = (from_x * cosine - from_y * sine) / 256;
                turned_y = (from_x * sine + from_y * cosine) / 256;
                x = turned_x + o->screen_x + TURN_X;
                y = turned_y + o->screen_y + TURN_Y;
                /* Leftover rotated edges of the sprite (never used). */
                from_x = sprite->stored_width;
                unused = from_x * sine / 256;
                unused = from_x * cosine / 256;
                unused = (u16)sprite->height * sine / 256;
                unused = (u16)sprite->height * cosine / 256;
                stored_flipped = sprite->stored_flipped;
                part_flip = parts[i].flip;
                if (AS_STORED)
                    sprite_draw(sprite, x, y);
                else
                    sprite_draw_flipped(sprite, x, y);
            }
        }
    } else {
        for (i = 0; i < PART_COUNT(anim); i++) {
            y = o->screen_y + parts[i].y;
            number = parts[i].sprite;
            if (PART_IS_BLANK(number))
                continue;
            sprite = o->sprites + number;
            if (sprite->has_pixels <= 0)
                continue;
            if (!(o->flags & OBJ_FLIP))
                x = parts[i].x + o->screen_x;
            else
                x = o->screen_x + FLIPPED_X(parts[i]);
            stored_flipped = sprite->stored_flipped;
            part_flip = parts[i].flip;
            if (AS_STORED)
                sprite_draw(sprite, x, y);
            else
                sprite_draw_flipped(sprite, x, y);
        }
    }
}

/* The same in front of all layers. Only the seal is drawn with it, so the player's branch is dead code. */
void object_draw_parts_in_front(Object *o) {
    Anim *anim;
    FramePart *parts;
    u16 i;
    SpriteInfo *sprite;
    s16 x;
    s16 y;
    s16 shift;
    u16 number;
    s32 stored_flipped;
    s32 part_flip;

    anim = &o->anims[o->anim];
    parts = anim->parts + PART_COUNT(anim) * o->frame;
    if (o->type == TYPE_PLAYER) {
        for (i = 0; i < PART_COUNT(anim); i++) {
            y = o->screen_y + parts[i].y;
            number = parts[i].sprite;
            if (PART_IS_BLANK(number))
                continue;
            sprite = &o->sprites[number];
            if (sprite->has_pixels == 0)
                continue;
            if (!(o->flags & OBJ_FLIP)) {
                x = parts[i].x + o->screen_x;
            } else {
                shift = SMALL_PART_SHIFT;
                x = shift + (o->screen_x + FLIPPED_X(parts[i]));
            }
            stored_flipped = sprite->stored_flipped;
            part_flip = parts[i].flip;
            if (AS_STORED)
                sprite_draw_in_front(sprite, scale_x(o->scale, x), scale_y(o->scale, y));
            else
                sprite_draw_in_front_flipped(sprite, scale_x(o->scale, x), scale_y(o->scale, y));
        }
    } else {
        if (o->screen_y <= -256)
            return;
        if (o->screen_x > 599)
            return;
        for (i = 0; i < PART_COUNT(anim); i++) {
            y = o->screen_y + parts[i].y;
            number = parts[i].sprite;
            if (PART_IS_BLANK(number))
                continue;
            sprite = &o->sprites[number];
            if (sprite->has_pixels == 0)
                continue;
            if (!(o->flags & OBJ_FLIP))
                x = parts[i].x + o->screen_x;
            else
                x = o->screen_x + FLIPPED_X(parts[i]);
            stored_flipped = sprite->stored_flipped;
            part_flip = parts[i].flip;
            if (AS_STORED)
                sprite_draw_in_front(sprite, x, y);
            else
                sprite_draw_in_front_flipped(sprite, x, y);
        }
    }
}

void object_draw(Object *o) {
    object_draw_parts(o);
}

/* Never called. Draws the object at (100, 100). If the frame has a single part, the offset of its pixels is printed
   as well, one number per byte. */
void object_draw_for_debug(Object *o) {
    u16 i;
    Anim *anim;
    FramePart *parts;
    SpriteInfo *sprite;
    s16 x;
    s16 y;
    s32 stored_flipped;
    s32 part_flip;
    u32 number;

    anim = &o->anims[o->anim];
    parts = anim->parts + PART_COUNT(anim) * o->frame;
    for (i = 0; i < PART_COUNT(anim); i++) {
        y = parts[i].y + 100;
        number = parts[i].sprite;
        if (PART_IS_BLANK(number))
            continue;
        sprite = o->sprites + number;
        if (sprite->has_pixels > 0) {
            if (!(o->flags & OBJ_FLIP))
                x = parts[i].x + 100;
            else
                x = FLIPPED_X(parts[i]) + 100;
            stored_flipped = sprite->stored_flipped;
            part_flip = parts[i].flip;
            if (AS_STORED)
                sprite_draw(sprite, x, y);
            else
                sprite_draw_flipped(sprite, x, y);
        }
        if (PART_COUNT(anim) == 1) {
            status_draw_number_3_digits(sprite->pixels >> 16, 100, 20);
            status_draw_number_3_digits(sprite->pixels >> 8 & 255, 160, 20);
            status_draw_number_3_digits(sprite->pixels & 255, 220, 20);
        }
    }
}

/* sprites is the first field of an Object. The sprite is flipped if stored_flipped equals flip_when: 1 shows it as it
   was drawn, 0 mirrors it (like the cursors in the menus). */
void object_sprite_draw(SpriteInfo **sprites, u8 number, s16 x, s16 y, u8 flip_when) {
    SpriteInfo *sprite = *sprites + number;

    if (sprite->stored_flipped != flip_when)
        sprite_draw(sprite, x, y);
    else
        sprite_draw_flipped(sprite, x, y);
}

void object_sprite_draw_in_front(SpriteInfo **sprites, u8 number, s16 x, s16 y, u8 flip_when) {
    SpriteInfo *sprite = *sprites + number;

    if (sprite->stored_flipped != flip_when)
        sprite_draw_in_front(sprite, x, y);
    else
        sprite_draw_in_front_flipped(sprite, x, y);
}
