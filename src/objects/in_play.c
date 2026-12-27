/* An object is updated and drawn only near the screen. When it goes out of range it is reset, and the player will find
   it at its start again. Linked objects enter together and leave when the last of them is out of range. */
#include "common.h"
#include "boss.h"
#include "effects.h"
#include "level.h"
#include "object.h"
#include "object_types.h"
#include "platforms.h"
#include "player.h"

/* Screen coordinates for the x and y of an object. The margins around the screen are uneven: 284 pixels on the left,
   124 on the right, 144 at the top and 80 at the bottom. */
#define RANGE_LEFT (-284)
#define RANGE_RIGHT 444
#define RANGE_TOP (-144)
#define RANGE_BOTTOM 304

/* Extra margin for an object that is in play already */
#define RANGE_TO_STAY 60

/* The reset object may not enter again until it has been out of range. Types with may_return_at_once may also return
   while in range after a wait of 120 frames. */
void object_leave_play(Object *o) {
    object_reset(o);
    o->flags |= OBJ_ALIVE;
    o->entry_state = ENTRY_MUST_LEAVE;
    object_update_screen_pos(o);
    o->wake_delay = (o->flags & OBJ_LINKED) ? 0 : 120;
    o->flags &= ~OBJ_ACTIVE;
}

/* mark shows a sparkle where the object appears. */
void object_enter_play(Object *o, u8 mark) {
    if (o->flags & OBJ_ALIVE) {
        o->flags |= OBJ_ACTIVE | OBJ_LISTED;
        o->entry_state = ENTRY_IN_PLAY;
        if (mark)
            sparkle_show_at_object(o);
    }
}

/* x and y are screen coordinates. wide selects the larger range for objects in play. A boss stays in play once he has
   come into range. */
s16 object_is_in_range(s16 x, s16 y, Object *o, u8 wide) {
    s16 more_x;
    s16 more_y;
    s16 in_range; /* 0: open, 1: yes, 2: no */
    u8 half_width;
    u8 type;

    type = current_type;
    more_x = type_range_extra[0][type];
    more_y = type_range_extra[1][type];
    half_width = o->offset_x;
    in_range = 0;
    if (type_flags[type].has_own_range) {
        if (type_flags[type].is_boss && boss_in_range)
            in_range = 1;
        else {
            switch (current_type) {
            case TYPE_LEAPING_FISH:
            case TYPE_BOULDER:
                if (x > RANGE_LEFT && x < RANGE_RIGHT)
                    in_range = 1;
                break;
            case TYPE_ROPED_SLAB:
                /* Coming near the screen gives the slab its hit points. From then on it and its weights stay in
                   play. */
                if (y + more_y > -50 && x > RANGE_LEFT && x < 500 && !level_objects.list[roped_slab_id].hit_points) {
                    level_objects.list[roped_slab_id].hit_points = 10;
                    object_set_state_and_step(&level_objects.list[roped_slab_id], 2, 4);
                }
                /* fall through */
            case TYPE_ROPE_WEIGHT:
                if (level_objects.list[roped_slab_id].hit_points)
                    in_range = 1;
                break;
            case TYPE_WATER:
                if (x > RANGE_LEFT && x < 500)
                    in_range = 1;
                break;
            case TYPE_STONE_CAP_SENT:
                if (x > RANGE_LEFT && x < RANGE_RIGHT && y > -100 && y < 250)
                    in_range = 1;
                break;
            case TYPE_SPACE_SHOT:
            case TYPE_SPACE_SHOT_2:
                half_width = 128;
                break;
            case TYPE_GIVING_WAY_PLATFORM:
            case TYPE_GIVING_WAY_PLATFORM_2:
                /* They exist only during the fight. When one goes, a player standing on it falls. */
                if (o->y >= 50 && o->y <= 370 && boss_in_range)
                    in_range = 1;
                else {
                    if (player.link == o->id) {
                        player.link = -1;
                        o->own_40 = 1000;
                        object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_FALL);
                    }
                    in_range = 2;
                }
                break;
            /* always in play */
            case TYPE_FIST:
            case TYPE_SPIKED_BALL_JUGGLER:
            case TYPE_SPARKLE:
            case TYPE_FAIRY:
            case TYPE_KNIFE:
            case TYPE_PLAYER_ECHO:
            case TYPE_FIST_ECHO:
            case TYPE_FIRE_LINE:
                in_range = 1;
                break;
            }
        }
    }
    if (in_range == 0) {
        in_range = 1;
        if (wide) {
            more_x += RANGE_TO_STAY;
            more_y += RANGE_TO_STAY;
        }
        if (x < RANGE_LEFT - more_x || x > RANGE_RIGHT + more_x || y < RANGE_TOP - more_y || y > RANGE_BOTTOM + more_y
            || o->y + o->offset_y < -30 || o->y > (level_map.h << 4) + 30
            || o->x + half_width * 2 < 0 || o->x > (level_map.w << 4))
            in_range = 0;
    }
    if (in_range == 1 && type_flags[current_type].is_boss) {
        boss_in_range = 1;
        /* The player has a different standing animation during a fight. */
        if ((!standing_anim_swapped && o->hit_points && hit_point_bar_on) || (standing_anim_swapped && !o->hit_points))
            player_swap_standing_anim();
    }
    return in_range == 1;
}

void object_remove_from_level(Object *o) {
    o->flags &= ~OBJ_ALIVE;
    o->x = FAR_AWAY;
    o->y = FAR_AWAY;
    o->entry_state = ENTRY_MAY_ENTER;
}

/* Called for every living object that might be in range. Coming into range brings the whole group into play. An object
   that leaves the range stays active as ENTRY_OUT_WITH_GROUP until the rest of its group is out as well, and then all
   of them are reset. A type with acts_alone is reset at once. */
void object_decide_in_play(s16 x, s16 y, Object *o) {
    u8 was_active;
    u8 id;
    s16 entry;
    Object *member;
    u8 some_in_range;

    current_type = o->type;
    was_active = OBJECT_FLAGS(o)->active;
    OBJECT_FLAGS(o)->active = 0;
    if (!(o->flags & OBJ_ALIVE))
        return;
    if (object_is_in_range(x, y, o, was_active)) {
        if (o->wake_delay == 0) {
            if (!type_flags[current_type].may_return_at_once) {
                switch (o->entry_state) {
                case ENTRY_MUST_LEAVE:
                    goto wait;
                case ENTRY_OUT_WITH_GROUP:
                    if (current_type != TYPE_LEAPING_FISH)
                        goto wait;
                }
            }
            OBJECT_FLAGS(o)->active = was_active;
            if (type_flags[current_type].acts_alone) {
                object_enter_play(o, !(o->flags & OBJ_ACTIVE) && type_flags[o->type].may_return_at_once);
            } else {
                id = o->id;
                do {
                    member = &level_objects.list[id];
                    object_enter_play(member, !(member->flags & OBJ_ACTIVE) && type_flags[o->type].may_return_at_once);
                    id = group_next[member->id];
                } while (id != o->id);
            }
            return;
        }
    wait:
        if (o->wake_delay > 0)
            o->wake_delay--;
        return;
    }
    o->wake_delay = 0;
    if (type_flags[current_type].leaves_for_good) {
        object_remove_from_level(o);
        return;
    }
    entry = o->entry_state;
    if (entry == ENTRY_MUST_LEAVE) {
        o->entry_state = ENTRY_MAY_ENTER;
        return;
    }
    /* entry_state has to be read a second time here. */
    if (entry != ENTRY_IN_PLAY && o->entry_state != ENTRY_OUT_WITH_GROUP)
        return;
    if (type_flags[current_type].acts_alone) {
        object_leave_play(o);
        return;
    }
    id = o->id;
    o->entry_state = ENTRY_OUT_WITH_GROUP;
    o->flags |= OBJ_ACTIVE;
    some_in_range = 0;
    /* Leaping fish do not wait for each other. */
    if (current_type != TYPE_LEAPING_FISH) {
        do {
            member = &level_objects.list[id];
            if (member->entry_state != ENTRY_OUT_WITH_GROUP) {
                some_in_range = 1;
                break;
            }
            id = group_next[member->id];
        } while (id != o->id);
    }
    /* Above the map it waits without updates. */
    if (o->y + o->offset_y < -30)
        o->flags &= ~OBJ_ACTIVE;
    if (!some_in_range) {
        id = o->id;
        do {
            member = &level_objects.list[id];
            object_leave_play(member);
            id = group_next[member->id];
        } while (id != o->id);
    }
}
