#include "common.h"
#include "arithmetic.h"
#include "camera.h"
#include "game.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"

#define FRAME_PARTS(anim, frame) ((anim)->parts + PART_COUNT(anim) * (frame))

extern s16 random_table[256];

/* Game frames until the current animation has played `times` times. frame_divider[period] is how long the current
   animation frame has been shown. */
s16 object_anim_frames_left(Object *o, u8 times) {
    Step *step = &OBJECT_STEP(o);
    u8 period = step->timing >> 4;
    s16 frames = o->anims[step->anim].frame_count * period * times - frame_divider[period] + 1;

    return MAX(frames, 1);
}

void object_frame_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h) {
    FrameBox *box = &o->anims[o->anim].boxes[o->frame];

    *w = box->w;
    *h = box->h;
    if (!(o->flags & OBJ_FLIP))
        *x = o->x + box->x;
    else
        *x = o->x + o->offset_x * 2 - box->x - *w;
    *y = o->y + box->y;
}

/* These two always return 0. objects_update passes the results to the sound functions, which ignore them. */
s32 object_pan_unused_argument(void) {
    return 0;
}

s32 object_sound_unused_argument(void) {
    return 0;
}

/* Never called. */
void active_ids_append(s16 id) {
    s16 *ids = active_ids;
    s16 index = active_count++;

    ids[index] = id;
    ids++;
    ids[index] = -1;
}

u8 tile_at(s16 x, s16 y) {
    return tile_at_cell(x >> 4, y >> 4);
}

/* Setting anim_change tells object_animate to start the animation and the sound of the new step. */
void object_set_step(Object *o, u8 step) {
    o->step = step;
    o->anim_change = 1;
}

void object_set_state(Object *o, u8 state) {
    o->state = state;
    o->anim_change = 1;
}

void object_set_state_and_step(Object *o, u8 state, u8 step) {
    o->state = state;
    o->step = step;
    o->anim_change = 1;
}

/* The point of a scripted object that is tested for turn marks (relative to its x and y). Most of the switches over the
   world are pointless, since every world gets the same value. */
s16 object_probe_dx(Object *o) {
    s16 dx;

    switch (o->type) {
    case TYPE_SCRIPTED_CLOUD:
        switch (current_world) {
        case WORLD_DREAM_FOREST:
            dx = 40;
            break;
        case WORLD_BAND_LAND:
            dx = 64;
            break;
        default:
            dx = 40;
            break;
        }
        break;
    case TYPE_PAN_FLYER_FAST:
    case TYPE_PAN_FLYER_FAST_RIGHT:
        dx = 80;
        break;
    case TYPE_SPIKED_STAR_SCRIPTED:
        switch (current_world) {
        case WORLD_DREAM_FOREST:
            dx = 18;
            break;
        case WORLD_BAND_LAND:
            dx = 18;
            break;
        default:
            dx = 18;
            break;
        }
        break;
    case TYPE_SCRIPTED_CRYSTAL:
        dx = 18;
        break;
    case TYPE_SCRIPTED_HAZARD:
        dx = 70;
        break;
    case TYPE_STONE_SLAB:
        dx = 128;
        break;
    case TYPE_DARK_CREATURE:
        switch (o->own_5E[1]) { /* variant */
        case 5:
        case 6:
        case 7:
            dx = 80;
            break;
        default:
            dx = 40;
            break;
        }
        break;
    case TYPE_PAN_FLYER:
    case TYPE_PAN_FLYER_RIGHT:
        dx = 80;
        break;
    case TYPE_WHEEL_OF_FOUR:
    case TYPE_WHEEL_OF_FOUR_CLOSE:
    case TYPE_WHEEL_OF_THREE:
        dx = 104;
        break;
    case TYPE_SWING_RING:
        dx = 36;
        break;
    default:
        dx = 40;
        break;
    }
    return dx;
}

/* Bug: dy is never set for a dark creature of variants 1 to 4. */
s16 object_probe_dy(Object *o) {
    s16 dy;

    switch (o->type) {
    case TYPE_SCRIPTED_CLOUD:
        switch (current_world) {
        case WORLD_DREAM_FOREST:
            dy = 40;
            break;
        case WORLD_BAND_LAND:
            dy = 40;
            break;
        default:
            dy = 40;
            break;
        }
        break;
    case TYPE_SPIKED_STAR_SCRIPTED:
        switch (current_world) {
        case WORLD_DREAM_FOREST:
            dy = 18;
            break;
        case WORLD_BAND_LAND:
            dy = 18;
            break;
        default:
            dy = 18;
            break;
        }
        break;
    case TYPE_SCRIPTED_CRYSTAL:
        dy = 18;
        break;
    case TYPE_DARK_CREATURE:
        switch (o->own_5E[1]) {
        case 6:
        case 7:
            if (o->speed_y > 0)
                dy = 64;
            else
                dy = 78;
            break;
        case 5:
            dy = 72;
            break;
        }
        break;
    case TYPE_WHEEL_OF_FOUR:
    case TYPE_WHEEL_OF_FOUR_CLOSE:
    case TYPE_WHEEL_OF_THREE:
        dy = 104;
        break;
    case TYPE_BEETLE:
        dy = 90;
        break;
    case TYPE_SCRIPTED_HAZARD:
        dy = 40;
        break;
    case TYPE_STONE_SLAB:
        dy = 64;
        break;
    case TYPE_SWING_RING:
        dy = 32;
        break;
    case TYPE_PAN_FLYER:
    case TYPE_PAN_FLYER_RIGHT:
    case TYPE_PAN_FLYER_FAST:
    case TYPE_PAN_FLYER_FAST_RIGHT:
        dy = 96;
        break;
    default:
        dy = 40;
        break;
    }
    return dy;
}

s16 object_probe_turn_mark(Object *o, s16 dx, s16 dy) {
    return tile_flags[(s16)CALLED_AS(s32 (*)(s16, s16), tile_at)(o->x + dx, o->y + dy)].is_turn_mark;
}

/* Measures how far part own_5E[1] has moved since the last frame (own_3A for x and own_38 for y).
   player_follow_platform moves the player by the same amount. */
void object_track_part(Object *o, Anim *anim, Anim *old_anim, s16 old_frame) {
    FramePart *parts = FRAME_PARTS(anim, o->frame);
    FramePart *old_parts = FRAME_PARTS(old_anim, old_frame);
    s16 part = o->own_5E[1];
    s16 width = o->sprites[parts[part].sprite].width;
    s16 x;
    s16 old_x;
    s16 y;
    s16 old_y;

    if (o->flags & OBJ_FLIP) {
        /* The old position is mirrored with the width of the new sprite too. */
        s16 right = o->x + o->offset_x * 2 - width;

        old_x = right - old_parts[part].x;
        x = right - parts[part].x;
    } else {
        x = o->x + parts[part].x;
        old_x = old_parts[part].x + o->x;
    }
    y = parts[part].y + o->y;
    old_y = old_parts[part].y + o->y;
    o->own_38 = y - old_y;
    o->own_3A = x - old_x;
}

/* Returns 0 and leaves the box alone if the part has no sprite in this frame. */
s32 object_part_box(Object *o, s16 part, s16 *x, s16 *y, s16 *w, s16 *h) {
    Anim *anim = &o->anims[o->anim];
    FramePart *shown = FRAME_PARTS(anim, o->frame);
    SpriteInfo *sprite;

    shown += part;
    sprite = &o->sprites[shown->sprite];

    if (shown->sprite != 0 && sprite->has_pixels != 0) {
        *w = sprite->width;
        *h = sprite->height;
        if (o->flags & OBJ_FLIP)
            *x = o->x + (o->offset_x * 2 - shown->x - sprite->width);
        else
            *x = o->x + shown->x;
        *y = shown->y + o->y;
        return 1;
    }
    return 0;
}

/* The boxes are fitted to the player's animations. His echo has the same ones. */
void object_hit_box(Object *o, s16 *x, s16 *y, s16 *w, s16 *h) {
    s16 frame;

    if (OBJECT_STEP(o).flags & STEP_LOW) {
        *x = o->x + 72;
        *y = o->y + 64;
        *w = 16;
        *h = 14;
    } else if (o->state == PLAYER_HANGING) {
        *x = o->x + 72;
        *y = o->y + 40;
        *w = 16;
        *h = 46;
    } else if (o->state == PLAYER_SWINGING) {
        /* The swing is a full circle in 64 frames, and the second half repeats the first. In frames 10 to 22 of a half
           the body is close to horizontal. */
        frame = o->frame;
        if (frame > 32)
            frame -= 32;
        if (frame >= 10 && frame <= 22) {
            *x = o->x + 64;
            *y = o->y + 54;
            *w = 36;
            *h = 20;
        } else {
            *x = o->x + 70;
            *y = o->y + 40;
            *w = 20;
            *h = 40;
        }
    } else {
        *x = o->x + 72;
        *y = o->y + 24;
        *w = 16;
        *h = 54;
    }
    if (o->scale != 0) {
        /* The box shrinks toward the feet. The drawing code needs the origin in screen coordinates, so it is put back
           afterwards. */
        scale_set_origin(o->x + o->offset_x, o->y + o->offset_y);
        *x = scale_x(o->scale, *x);
        *y = scale_y(o->scale, *y);
        *w = scale_length(o->scale, *w);
        *h = scale_length(o->scale, *h);
        scale_set_origin(o->screen_x + o->offset_x, o->screen_y + o->offset_y);
    }
}

/* Mr Stone has two boxes. The upper one is part 6, or part 3 in two of the steps in the air less a margin of 4 pixels.
   The lower one hangs below that part. It is 7 pixels wider on each side and half as high as the whole frame. In rest
   steps 16 and 19 the upper box is all of part 0. */
void mr_stone_body_boxes(Object *o, s16 *x, s16 *y, s16 *w, s16 *h, s16 *below_x, s16 *below_y,
                                    s16 *below_w, s16 *below_h) {
    s16 frame_h;
    s16 part = 6;

    object_frame_box(o, x, y, w, &frame_h);
    if (o->state == STATE_IN_AIR && (o->step == 0 || o->step == 4))
        part = 3;
    object_part_box(o, part, x, y, w, h);
    *below_x = *x - 7;
    *below_y = *y + *h;
    *below_w = *w + 14;
    *below_h = frame_h >> 1;
    *x += 4;
    *w -= 8;
    *y += 4;
    *h -= 8;
    if (o->state == STATE_AT_REST && (o->step == 16 || o->step == 19))
        object_part_box(o, 0, x, y, w, h);
}

/* 0 to max inclusive. The sequence is the same after every start of a game, because game_init_new resets the sum and
   the count. */
s16 random_up_to(s16 max) {
    random_sum += random_table[random_count & 255];
    random_count++;
    max++;
    return (u16)random_sum % max;
}

void object_face_player(Object *o) {
    if (player.x + player.offset_x - o->x - o->offset_x > 0)
        o->flags |= OBJ_FLIP;
    else
        o->flags &= ~OBJ_FLIP;
}

/* These four react only in the first frame in which they notice the player. */
s16 object_player_in_zone(Object *o) {
    s16 result;

    switch (o->type) {
    case TYPE_WALKER:
    case TYPE_SMALL_HUNTER:
    case TYPE_WALKER_REMEMBERED:
    case TYPE_WARY_HUNTER:
        result = o->noticed == 1;
        break;
    default:
        result = o->noticed != 0;
        break;
    }
    return result;
}

void object_update_screen_pos(Object *o) {
    o->screen_y = o->y - camera_y;
    o->screen_x = o->x - camera_x;
}
