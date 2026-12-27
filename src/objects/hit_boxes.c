/* Hit tests. object_meets_box tests the box of the player or of his fist against an object, and hit_test of the object
   selects the method. Under HIT_TEST_BOX and HIT_TEST_PARTS an object with entries in the table hit_zones is tested
   against those. The boxes of all other objects are hard-coded here by type. */
#include "common.h"
#include "enemies.h"
#include "game.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "viking.h"

enum {
    ZONE_IN_PART = 2, /* x and y are relative to the part */
    ZONE_FIST_ONLY = 4
};

#define NO_HIT -1

#define END_OF_PARTS -1

extern s16 hit_zone_count;

/* By animation frame. The bottom is relative to the feet, and -1 means there is no box in that frame. */
extern s16 drumstick_box_bottoms[20];
extern s16 drumstick_box_widths[20];
extern s16 drumstick_box_heights[20];

/* Never called. part counts from 1. */
void hit_zones_append(s16 x, s16 y, u8 w, u8 h, u8 flags, s32 part) {
    Zone *zone = &hit_zones[hit_zone_count];

    zone->x = x;
    zone->y = y;
    zone->w = w;
    zone->h = h;
    zone->flags = flags;
    zone->part = part - 1;
    hit_zone_count++;
}

/* Never called. */
void type_set_hit_zones(u8 type, s16 first, s16 count) {
    type_hit_zones[type] = first | (count << 11);
}

s16 object_hit_zone_count(Object *o) {
    return (u16)o->hit_zones >> 11;
}

s16 object_first_hit_zone(Object *o) {
    return (u16)o->hit_zones & 0x7FF;
}

Zone *object_hit_zone(Object *o, s16 i) {
    return &hit_zones[object_first_hit_zone(o) + i];
}

/* Never called. */
s32 hit_zones_next_place(void) {
    return hit_zone_count;
}

/* The parts for HIT_TEST_PARTS. A type without a list has part 0. */
s16 object_part_can_be_hit(Object *o, s16 part) {
    s8 parts[12];
    s8 *end;
    s16 i;
    s16 found;

    switch (o->type) {
    case TYPE_STALK_CREATURE:
        parts[0] = 0;
        parts[1] = 1;
        parts[2] = 2;
        end = &parts[3];
        break;
    case TYPE_WARY_HUNTER:
        if (o->state != STATE_AT_REST)
            parts[0] = 2;
        else if (o->step == 15 || o->step == 16 || o->step == 17)
            parts[0] = 4;
        else
            parts[0] = 2;
        end = &parts[1];
        break;
    case TYPE_MIMIC_INSECT:
    case TYPE_JUMPING_INSECT:
        parts[0] = 1;
        if (o->step == 11) {
            if (o->state == STATE_IN_AIR)
                parts[1] = 3;
            else if (o->frame > 15)
                parts[1] = 2;
            else
                parts[1] = END_OF_PARTS;
            end = &parts[2];
        } else
            end = &parts[1];
        break;
    default:
        parts[0] = 0;
        end = &parts[1];
        break;
    }
    *end = END_OF_PARTS;
    i = 0;
    do {
        found = part == (u8)parts[i];
        i++;
    } while ((u8)parts[i] != (u8)END_OF_PARTS && found != 1);
    return found;
}

/* Tests if the line from py0 to py1 at px crosses the top or bottom edge of the box. Never called, like the horizontal
   version below. */
s16 box_cut_vertical(s16 x0, s16 x1, s16 y0, s16 y1, s16 px, s16 py0, s16 py1) {
    s16 crosses = 0;

    if (x0 < px && x1 > px) {
        if (py0 < y0 && py1 > y0)
            crosses = 1;
        else if (py0 < y1 && py1 > y1)
            crosses = 1;
    }
    return crosses;
}

s16 box_cut_horizontal(s16 x0, s16 x1, s16 y0, s16 y1, s16 py, s16 px0, s16 px1) {
    s16 crosses = 0;

    if (y0 < py && y1 > py) {
        if (px0 < x0 && px1 > x0)
            crosses = 1;
        else if (px0 < x1 && px1 > x1)
            crosses = 1;
    }
    return crosses;
}

/* Boxes that only touch count as a hit. */
s16 boxes_meet(s16 ax, s16 ay, s16 aw, s16 ah, s16 bx, s16 by, s16 bw, s16 bh) {
    ax -= bw;
    ay -= bh;
    aw += bw;
    ah += bh;
    return bx >= ax && by >= ay && bx <= ax + aw && by <= ay + ah;
}

/* The box for HIT_TEST_BOX. The caller mirrors it again if the object is flipped. Boxes from object_frame_box and
   object_part_box are mirrored already, so for a flipped object they end up where they would be without the flip. */
void object_vulnerable_box(Object *o, s16 *px, s16 *py, s16 *pw, s16 *ph) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 flip;

    switch (o->type) {
    case TYPE_SPIKE_WITH_EYES:
        object_part_box(o, 1, px, py, pw, ph);
        if (*pw > *ph) {
            *px += 4;
            *pw -= 8;
            *py += 8;
            *ph -= 12;
        } else {
            *px += (*pw >> 1) - 3;
            *pw = 6;
            *py += 16;
            *ph -= 32;
        }
        break;
    case TYPE_PLAYER_ECHO:
        object_hit_box(o, px, py, pw, ph);
        break;
    case TYPE_ROCK_PIECE:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 13;
        *py = y + 13;
        *pw = 4;
        *ph = 4;
        break;
    case TYPE_HEALTH_ORB:
    case TYPE_PLUM:
    case TYPE_PLUM_FLOATING:
    case TYPE_PLUM_HANGING:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 10;
        *py = y + 10;
        *pw = w - 20;
        *ph = h - 20;
        break;
    case TYPE_THROWN_RING:
        object_frame_box(o, px, py, pw, ph);
        break;
    case TYPE_LIGHTNING:
        object_frame_box(o, px, py, pw, ph);
        *px += (*pw >> 1) - 2;
        *py += (*ph >> 1) - 2;
        *pw = 4;
        *ph = 4;
        break;
    case TYPE_CLOUD_SHOT:
    case TYPE_SPARK_SHOT_PAIR:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 10;
        *py = y + 4;
        *pw = w - 30;
        *ph = h - 8;
        break;
    case TYPE_SPARK_SHOT:
    case TYPE_NOTE_UNUSED:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 2;
        *py = y - 4;
        *pw = w - 4;
        *ph = h + 3;
        break;
    case TYPE_BOULDER:
        /* Taken without the flip, unlike the other types. */
        flip = OBJECT_FLAGS(o)->flip;
        OBJECT_FLAGS(o)->flip = 0;
        object_frame_box(o, &x, &y, &w, &h);
        OBJECT_FLAGS(o)->flip = flip;
        if (o->own_3C != 2) {
            *px = x + 3;
            *py = y + 20;
            *pw = 50;
            *ph = 40;
        } else {
            *px = x + 20;
            *py = y + 35;
            *pw = 1;
            *ph = 1;
        }
        break;
    case TYPE_ICE_CURTAIN:
    case TYPE_SCRIPTED_HAZARD:
        object_part_box(o, 2, &x, &y, &w, &h);
        *px = x;
        *py = y;
        *pw = 16;
        *ph = 32;
        break;
    case TYPE_STONE_CAP:
    case TYPE_STONE_CAP_SENT:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 4;
        *py = y + 2;
        *pw = w - 8;
        *ph = h - 6;
        break;
    case TYPE_CAGE:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 8;
        *py = y + 8;
        *pw = w - 16;
        *ph = h - 16;
        break;
    case TYPE_STONE_MAN:
    case TYPE_STONE_MAN_SPARKING:
    case TYPE_STONE_GUARD:
    case TYPE_STONE_GUARD_WALKING:
        *px = o->x + o->offset_x - 8;
        *py = o->y + o->offset_y - 60;
        *pw = 16;
        *ph = 50;
        /* It ducks in step 5 and rises again in step 6. */
        if (o->state == STATE_AT_REST) {
            if (o->step == 5) {
                *py += o->frame * 2;
                *ph -= o->frame * 2;
            } else if (o->step == 6) {
                *ph = 25;
                *py += 25;
                *py -= o->frame <= 15 ? o->frame * 2 : 30;
                *ph += o->frame <= 15 ? o->frame * 2 : 30;
            }
        }
        break;
    case TYPE_CAGE_OPENED:
        *px = o->x;
        *py = o->y;
        *pw = 0;
        *ph = 0;
        break;
    case TYPE_MAGICIAN:
        *px = o->x;
        *py = o->y;
        *pw = 50;
        *ph = 110;
        break;
    case TYPE_HAMMER_CLOWN:
        if (o->state == STATE_AT_REST && o->step == 2 && o->frame > 15) {
            *px = o->x + (o->flags & OBJ_FLIP ? 80 : 16);
            *py = o->y + 40;
            *pw = 68;
            *ph = 48;
        } else {
            if (o->state == STATE_AT_REST && o->step == 2)
                *px = o->x + (o->flags & OBJ_FLIP ? 80 : 48);
            else
                *px = o->x + 64;
            *py = o->y + 38;
            *pw = 32;
            *ph = 48;
        }
        break;
    case TYPE_THROWN_SHOT:
        object_frame_box(o, px, py, pw, ph);
        break;
    case TYPE_WATER_BALL:
        object_part_box(o, 0, &x, &y, &w, &h);
        if (o->state == STATE_IN_AIR && o->step == 2) {
            *px = x + 5;
            *py = y + 28;
            *pw = 6;
            *ph = 22;
        } else if (o->state == STATE_IN_AIR && o->step == 1) {
            *px = x + 6;
            *py = y + 18;
            *pw = 13;
            *ph = 11;
        } else if (o->state == STATE_IN_AIR && o->step == 0) {
            *px = x + 7;
            *py = y + 8;
            *pw = 19;
            *ph = 11;
        }
        break;
    case TYPE_TRUMPET:
        object_frame_box(o, &x, &y, &w, &h);
        *px = x + 24;
        *py = y + 14;
        *pw = w - 48;
        *ph = h - 27;
        break;
    case TYPE_DROPPED_BOMB:
        *px = o->x + 76;
        *py = o->y + 85;
        *pw = 8;
        *ph = 8;
        break;
    case TYPE_BURST:
        *px = o->x;
        *py = o->y;
        if (o->step == 0) {
            *pw = 22;
            *ph = 22;
            *px += 68;
            *py += 65;
        } else {
            *pw = 0;
            *ph = 0;
        }
        break;
    case TYPE_KNIFE:
        knife_hit_box(o, px, py, pw, ph);
        break;
    case TYPE_BEETLE:
        beetle_hit_box(o, px, py, pw, ph);
        break;
    case TYPE_TUSKED_FISH:
        if (o->state == STATE_IN_AIR && (o->step == 15 || o->step == 12 || o->step == 13)) {
            *px = o->x + 54;
            *py = o->y + 55;
            *pw = 14;
            *ph = 21;
        } else {
            *px = o->x + 74;
            *py = o->y + 45;
            *pw = 14;
            *ph = 21;
        }
        break;
    case TYPE_HIT_POINT_SIGN:
        if (o->hit_points == 1) {
            *px = o->x + 138;
            *py = o->y + 138;
            *pw = 43;
            *ph = 15;
        }
        if (o->hit_points == 2) {
            *px = o->x + 131;
            *py = o->y + 88;
            *pw = 17;
            *ph = 49;
        }
        if (o->hit_points == 3) {
            *px = o->x + 62;
            *py = o->y + 138;
            *pw = 43;
            *ph = 16;
        }
        if (o->hit_points == 4) {
            *px = o->x + 96;
            *py = o->y + 87;
            *pw = 17;
            *ph = 48;
        }
        break;
    default:
        object_frame_box(o, px, py, pw, ph);
        break;
    }
}

/* The box of one part for HIT_TEST_PARTS. dx, dy, dw and dh adjust the box of the sprite, and a direct assignment to w
   or h replaces its size. Returns 0 if the part has no sprite in this frame, and for a stalk creature that cannot be
   hit. */
s16 object_vulnerable_part_box(Object *o, s16 part, s16 *px, s16 *py, s16 *pw, s16 *ph) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 dw;
    s16 dh;
    s16 dx;
    s16 dy;
    s16 type;
    s16 can_be_hit;

    type = o->type;
    dy = 0;
    dx = 0;
    dh = 0;
    dw = 0;
    can_be_hit = CALLED_AS(s16 (*)(), object_part_box)(o, part, &x, &y, &w, &h);
    if (can_be_hit) {
        switch (type) {
        case TYPE_CYMBALS:
            switch (part) {
            case 3:
                dx = 4;
                dy = 2;
                dw = -4;
                dh = -10;
                break;
            case 4:
                dx = 0;
                dy = 2;
                dw = 0;
                dh = -10;
                break;
            case 5:
                dx = 0;
                dy = 2;
                dw = -4;
                dh = -10;
                break;
            }
            break;
        case TYPE_STALK_CREATURE:
            if (o->state <= STATE_WALKING && o->step == 0) {
                switch (part) {
                case 0:
                    dx = 10;
                    dy = 0;
                    w = 34;
                    h = 32;
                    break;
                case 1:
                    dx = 4;
                    dy = 0;
                    w = 26;
                    break;
                case 2:
                    dx = 4;
                    dy = 0;
                    w = 48;
                    h = 24;
                    break;
                }
            } else if (o->state == STATE_AT_REST && o->step == 1) {
                x = o->x + 112;
                y = o->y + 184;
                w = 32;
                h = 16;
            } else {
                w = 0;
                h = 0;
                can_be_hit = 0;
            }
            break;
        case TYPE_WARY_HUNTER:
            switch (part) {
            case 4:
                dx = -3;
                dy = 0;
                w = 21;
                h = 10;
                break;
            case 2:
                dx = 1;
                dy = -4;
                dw = -2;
                dh = 6;
                break;
            }
            break;
        case TYPE_MIMIC_INSECT:
        case TYPE_JUMPING_INSECT:
            switch (part) {
            case 1:
                if (o->state == STATE_AT_REST && (o->step == 9 || o->step == 10 || o->step == 11)) {
                    dx = -8;
                    dy = 5;
                    w = 26;
                    h = 8;
                } else {
                    dx = 1;
                    dy = -5;
                    w = 16;
                    h = 30;
                }
                break;
            case 2:
                dx = 0;
                dy = 7;
                w = 16;
                h = 16;
                break;
            case 3:
                dx = 0;
                dy = 2;
                w = 13;
                h = 9;
                break;
            }
            break;
        }
        *px = x + dx;
        *py = y + dy;
        *pw = w + dw;
        *ph = h + dh;
    }
    return can_be_hit;
}

/* HIT_TEST_SPECIAL. For Mr Stone the result tells the fist code where he was hit: 6 for the upper box, 1 for the lower
   one, 9 for part 9 in rest step 10. The player gets 1 for either box. */
s16 object_meets_box_special(s16 x, s16 y, s16 w, s16 h, Object *o) {
    s16 body_x;
    s16 body_y;
    s16 body_w;
    s16 body_h;
    s16 below_x;
    s16 below_y;
    s16 below_w;
    s16 below_h;
    s16 box_met;
    s16 bottom;

    box_met = NO_HIT;
    switch (o->type) {
    case TYPE_DRUMSTICK:
        bottom = drumstick_box_bottoms[o->frame];
        if (bottom != -1) {
            if (boxes_meet(x, y, w, h, o->x + o->offset_x - (drumstick_box_widths[o->frame] >> 1),
                           o->y + o->offset_y + bottom - drumstick_box_heights[o->frame],
                           drumstick_box_widths[o->frame], drumstick_box_heights[o->frame]))
                box_met = 1;
        }
        break;
    case TYPE_MR_STONE:
    case TYPE_MR_STONE_WALKING:
    case TYPE_MR_STONE_JUMPING:
    case TYPE_MR_STONE_SHOOTING:
        /* There is no parameter for whose box this is, so the height is compared with the player's. */
        if (h == player_box_h) {
            mr_stone_body_boxes(o, &body_x, &body_y, &body_w, &body_h, &below_x, &below_y, &below_w,
                                           &below_h);
            if (boxes_meet(x, y, w, h, body_x, body_y, body_w, body_h))
                box_met = 1;
            else if (boxes_meet(x, y, w, h, below_x, below_y, below_w, below_h))
                box_met = 1;
        } else {
            mr_stone_body_boxes(o, &body_x, &body_y, &body_w, &body_h, &below_x, &below_y, &below_w,
                                           &below_h);
            if (boxes_meet(x, y, w, h, body_x, body_y, body_w, body_h))
                box_met = 6;
            if (boxes_meet(x, y, w, h, below_x, below_y, below_w, below_h))
                box_met = 1;
            if (o->state == STATE_AT_REST && o->step == 10) {
                /* Bug: width and height are swapped. */
                object_part_box(o, 9, &body_x, &body_y, &body_h, &body_w);
                if (boxes_meet(x, y, w, h, body_x, body_y, body_w, body_h))
                    box_met = 9;
            }
        }
        break;
    }
    return box_met;
}

/* Returns the part that was hit, or 1 for HIT_TEST_BOX. hitter is a type and only matters for ZONE_FIST_ONLY. */
s16 object_meets_box_in_zones(s16 hitter, s16 bx, s16 by, s16 bw, s16 bh, Object *o) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 result;
    s16 zones;
    s16 i;
    s16 parts;
    Zone *zone;
    Anim *anim;
    FramePart *shown;

    x = y = w = h = 0;
    result = NO_HIT;
    if (o->hit_zones != 0) {
        zones = object_hit_zone_count(o);
        if (current_world == WORLD_DREAM_FOREST) {
            if (((o->type == TYPE_MOSKITO || o->type == TYPE_RED_MOSKITO) && !(OBJECT_STEP(o).flags & STEP_LOW))
                || (o->type == TYPE_WARY_HUNTER && (OBJECT_STEP(o).flags & STEP_LOW)))
                zones--;
        }
        for (i = 0; i < zones; i++) {
            zone = object_hit_zone(o, i);
            if (!(zone->flags & ZONE_FIST_ONLY) || hitter == TYPE_FIST) {
                if (zone->flags & ZONE_IN_PART) {
                    anim = &o->anims[o->anim];
                    shown = anim->parts + PART_COUNT(anim) * o->frame;
                    /* If the part has no sprite, the variables still hold the previous zone, and that one is tested
                       again. */
                    if (shown[zone->part].sprite != 0) {
                        object_part_box(o, zone->part, &x, &y, &w, &h);
                        if (o->flags & OBJ_FLIP)
                            x += w - zone->w - zone->x;
                        else
                            x += zone->x;
                        y += zone->y;
                        w = zone->w;
                        h = zone->h;
                    }
                } else {
                    x = o->x + zone->x;
                    y = o->y + zone->y;
                    w = zone->w;
                    h = zone->h;
                    if (o->flags & OBJ_FLIP)
                        x = ((o->x + o->offset_x) << 1) - (x + w);
                }
                if (boxes_meet(bx, by, bw, bh, x, y, w, h)) {
                    result = zone->part;
                    break;
                }
            }
        }
    } else if (o->hit_test == HIT_TEST_BOX) {
        object_vulnerable_box(o, &x, &y, &w, &h);
        if (o->flags & OBJ_FLIP)
            x = ((o->x + o->offset_x) << 1) - (x + w);
        result = boxes_meet(bx, by, bw, bh, x, y, w, h);
        result = result ? result : NO_HIT;
    } else if (o->hit_test == HIT_TEST_PARTS) {
        parts = PART_COUNT(&o->anims[o->anim]);
        for (i = 0; i < parts; i++) {
            if (object_part_can_be_hit(o, i) && object_vulnerable_part_box(o, i, &x, &y, &w, &h)) {
                if (boxes_meet(bx, by, bw, bh, x, y, w, h)) {
                    result = i;
                    break;
                }
            }
        }
    }
    return result;
}

s16 object_meets_box_in_part(s16 x, s16 y, s16 w, s16 h, Object *o) {
    s16 part_x;
    s16 part_y;
    s16 part_w;
    s16 part_h;
    s16 hit;

    hit = object_part_box(o, o->hit_test, &part_x, &part_y, &part_w, &part_h);
    if (hit)
        hit = boxes_meet(x, y, w, h, part_x, part_y, part_w, part_h);
    return hit ? o->hit_test : NO_HIT;
}

/* type is TYPE_PLAYER or TYPE_FIST. The result is NO_HIT or, for most types, the part that was hit. */
s16 object_meets_box(s16 type, s16 x, s16 y, s16 w, s16 h, Object *o) {
    s16 hit;

    switch (o->hit_test) {
    case HIT_TEST_SPECIAL:
        hit = object_meets_box_special(x, y, w, h, o);
        break;
    case HIT_TEST_BOX:
    case HIT_TEST_PARTS:
        hit = object_meets_box_in_zones(type, x, y, w, h, o);
        break;
    default:
        hit = object_meets_box_in_part(x, y, w, h, o);
        break;
    }
    return hit;
}
