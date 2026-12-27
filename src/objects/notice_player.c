#include "common.h"
#include "camera.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "player.h"

/* From the middle of the box to notice_range pixels in front of the object. */
void object_box_ahead(Object *o, s16 *x, s16 *w) {
    if (!(o->flags & OBJ_FLIP))
        *x -= o->notice_range;
    else
        *x += *w >> 1;
    *w = (*w >> 1) + o->notice_range;
}

/* Tests the player against the zone that the object watches, by default object_box_ahead. noticed is 1 in the first
   frame he is inside, then it runs from 2 to 19 over and over. Outside it is 0. */
void object_notice_player(Object *o) {
    s16 x, y, w, h;
    u8 noticed;

    object_frame_box(o, &x, &y, &w, &h);
    switch (o->type) {
    case TYPE_FAIRY:
        /* Centering with h looks like a mistake for w. */
        x += (h >> 1) - (o->notice_range >> 1);
        y -= 16;
        w = o->notice_range;
        h += 64;
        break;
    case TYPE_ORANGE_FRUIT:
        /* Everything below the fruit (one screen deep). */
        y += h;
        h += SCREEN_HEIGHT;
        break;
    case TYPE_CANNON_HELMET_RIDING:
    case TYPE_CANNON_HELMET:
        object_box_ahead(o, &x, &w);
        if (o->state == STATE_AT_REST && o->step == 4) {
            y += h >> 1;
            h += o->notice_range * 4 + (h >> 1);
        }
        break;
    case TYPE_DARK_CREATURE:
        switch (o->own_5E[1]) { /* variant */
        case 3:
            if (o->state == STATE_AT_REST && o->step == 0) {
                h += o->notice_range;
                y -= o->notice_range;
                w += o->notice_range;
                x -= o->notice_range >> 1;
            }
            break;
        case 7:
            if (o->state == STATE_WALKING && o->step == 1) {
                x += (w >> 1) - 1;
                w = 20;
                y += h >> 1;
                h += o->notice_range;
                if (!(o->flags & OBJ_FLIP))
                    x -= 20;
            }
            break;
        case 4:
            y -= o->notice_range + h;
            x -= w >> 1;
            w += w;
            h += o->notice_range;
            break;
        case 2:
            y -= o->notice_range + h;
            h += o->notice_range;
            w += o->notice_range * 2;
            x -= o->notice_range;
            break;
        case 5:
        case 6:
            break;
        }
        break;
    case TYPE_TUSKED_FISH:
        x += (o->flags & OBJ_FLIP) ? w : -w;
        y -= 50;
        h += 50;
        break;
    case TYPE_RIDDEN_MOSKITO:
        if (o->hit_points) {
            /* An invisible marker as high as the level. */
            y = 0;
            h = level_map_height << 4;
        }
        break;
    case TYPE_MR_SAX_FEET:
    case TYPE_MR_STONE_FEET:
        /* Also a marker. The boss changes his pace when the player passes it. */
        x = o->x + o->offset_x;
        w = 16;
        y = 0;
        h = level_map_height << 4;
        break;
    case TYPE_WATER_CLOWN:
        h += o->notice_range >> 1;
        y -= o->notice_range >> 1;
        object_box_ahead(o, &x, &w);
        break;
    case TYPE_BANDIT_LOBBING:
        h = o->notice_range;
        y -= o->notice_range >> 1;
        /* fall through */
    case TYPE_MAGICIAN:
    case TYPE_BANDIT:
    case TYPE_STALK_CREATURE:
    case TYPE_CYMBALS:
    case TYPE_CYMBAL_PARTNER:
    case TYPE_CYMBAL_LEADER:
        w += o->notice_range * 2;
        x -= o->notice_range;
        break;
    case TYPE_BOMB_FLYER_HOVERING:
        if (!(o->flags & OBJ_FLIP))
            x += -(o->notice_range >> 1) + (w >> 1);
        else
            x += w >> 1;
        w = o->notice_range >> 1;
        y += h >> 1;
        h = (h >> 1) + o->notice_range;
        break;
    case TYPE_STONE_GUARD:
    case TYPE_STONE_GUARD_WALKING:
        object_box_ahead(o, &x, &w);
        h *= 2;
        break;
    case TYPE_MIMIC_INSECT:
        if (!(o->flags & OBJ_FLIP))
            x -= o->notice_range;
        else
            x += (w >> 1) - 150;
        w = o->notice_range + 150;
        y -= (o->notice_range - h) >> 1;
        h = o->notice_range;
        break;
    case TYPE_PAN_FLYER:
    case TYPE_PAN_FLYER_FAST:
        object_box_ahead(o, &x, &w);
        h = 150;
        break;
    case TYPE_PAN_FLYER_RIGHT:
    case TYPE_PAN_FLYER_FAST_RIGHT:
        object_box_ahead(o, &x, &w);
        x += 70;
        y += 50;
        h = 150;
        break;
    case TYPE_BEETLE:
        if ((o->state == STATE_AT_REST && (o->step == 24 || o->step == 30 || o->step == 11))
            || (o->state == STATE_WALKING && o->step == 2)) {
            x -= 40;
            w += 80;
            h = 10;
        } else {
            x -= 130;
            w += 260;
            h = 200;
        }
        break;
    case TYPE_MR_DARK_FIGHT:
        object_box_ahead(o, &x, &w);
        h = 250;
        break;
    case TYPE_JOE:
        h += 20;
        break;
    case TYPE_PHOTOGRAPHER:
        break;
    default:
        object_box_ahead(o, &x, &w);
        break;
    }
    if (boxes_meet(x, y, w, h, player_box_x, player_box_y, player_box_w, player_box_h)) {
        noticed = o->noticed;
        if (noticed < 2) {
            if (noticed == 0)
                o->noticed = 1;
            else if (noticed == 1)
                o->noticed = 2;
        } else {
            o->noticed = noticed + 1;
            if (o->noticed == 20)
                o->noticed = 2;
        }
    } else {
        o->noticed = 0;
        if (o->type == TYPE_PHOTOGRAPHER)
            o->flags &= ~OBJ_MARKED;
    }
}
