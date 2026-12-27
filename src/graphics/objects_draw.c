#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "object_types.h"
#include "player.h"

#define OBJ_IN_PLAY (OBJ_ACTIVE | OBJ_ALIVE)

#define IS_CAVES_LEVEL_8 (current_world == WORLD_CAVES && current_level == 8)

void object_draw_plain(Object *o) {
    object_draw_parts(o);
}

/* Cymbals have six parts. The first three are drawn behind the player, the last three in front of him. OBJ_FLIP is
   ignored. */
void object_draw_half(Object *o, u8 first_half) {
    Anim *anim = &o->anims[o->anim];
    FramePart *parts = anim->parts + PART_COUNT(anim) * o->frame;
    u16 i, first, last;
    SpriteInfo *sprite;
    s16 y;
    FramePart *part;

    if (!first_half) {
        last = 5;
        first = 3;
    } else {
        last = 2;
        first = 0;
    }
    for (i = first; i <= last; i++) {
        /* Indexing parts compiles differently. */
        part = (FramePart *)(i * 4 + (s32)parts);
        y = o->screen_y + part->y;
        sprite = &o->sprites[part->sprite];
        if (sprite->has_pixels > 0)
            sprite_draw(sprite, o->screen_x + part->x, y);
    }
}

void hit_point_bar_draw_active(void) {
    Object *o;
    s16 i;

    o = &level_objects.list[active_ids[0]];
    for (i = 0; i < active_count;) {
        i++;
        if (type_flags[o->type].is_boss) {
            hit_point_bar_draw(o);
            break;
        }
        o = &level_objects.list[active_ids[i]];
    }
}

/* Goes from layer 7 at the back to layer 1. The player comes after layer 3, and the front halves of the cymbals after
   layer 2. Triggers are not drawn, nor are the feet of Mr Sax and Mr Stone, which are objects of their own type. */
void objects_draw(void) {
    Object *o;
    s16 layer;
    s16 i;
    u8 type;

    layer = 7;
    do {
        for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
             i++, o = &level_objects.list[active_ids[i]]) {
            if (o->layer != layer)
                continue;
            if (o->type == TYPE_WATER && IS_CAVES_LEVEL_8) {
                if (o->x > 299)
                    object_draw_parts(o);
                continue;
            }
            type = o->type;
            if (type == TYPE_CYMBALS)
                object_draw_half(o, 1);
            else if (type != TYPE_DOTS_TRIGGER && type != TYPE_NUMBERED_ORB && type != TYPE_GROUP_TRIGGER
                     && type != TYPE_MR_SAX_FEET && type != TYPE_MR_STONE_FEET) {
                if (type == TYPE_SEAL)
                    object_draw_parts_in_front(o);
                else
                    object_draw_parts(o);
            }
        }
        if (layer == 3) {
            /* He is invulnerable for a while after a hit and blinks during the last 90 frames. */
            if ((player.timer & 1 || player.timer > 90) && (player.flags & OBJ_IN_PLAY) == OBJ_IN_PLAY)
                object_draw_parts(&player);
        } else if (layer == 2) {
            if (split_object_count) {
                for (i = 0; i < split_object_count; i++) {
                    o = &level_objects.list[split_object_ids[i]];
                    if (o->flags & OBJ_ACTIVE)
                        object_draw_half(o, 0);
                }
            }
        }
        layer--;
    } while (layer > 0);
    /* The dune is the only object drawn from layer 0. It covers everything else. */
    if (IS_CAVES_LEVEL_8) {
        for (i = 0, o = &level_objects.list[active_ids[0]]; i < active_count;
             i++, o = &level_objects.list[active_ids[i]]) {
            if (o->layer == 0 && o->type == TYPE_DUNE) {
                object_draw_parts(o);
                return;
            }
        }
    }
}
