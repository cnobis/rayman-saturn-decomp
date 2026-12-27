/* Groups of linked objects, which enter and leave play together. group_next is a ring of object ids. An object without
   a group points to itself.

   The links come from the level file. When a level begins, types that must not be linked are taken out, and each
   trigger is separated from its group. The group then stays away until the player touches the trigger. */
#include "common.h"
#include "enemies.h"
#include "level.h"
#include "object.h"
#include "object_types.h"

/* pirate_ship_release_group brings the crew back one by one. */
void pirate_ship_remove_group(void) {
    Object *o;
    u8 id;

    if (pirate_ship_id != -1) {
        o = &level_objects.list[pirate_ship_id];
        if (o->flags & OBJ_LINKED) {
            for (id = group_next[o->id]; id != o->id; id = group_next[id])
                level_objects.list[id].flags &= ~OBJ_ALIVE;
        }
    }
}

s16 group_has_trigger(Object *o) {
    u8 id;
    u8 found = 0;

    for (id = group_next[o->id]; id != o->id; id = group_next[id]) {
        if (level_objects.list[id].type == TYPE_GROUP_TRIGGER) {
            found = 1;
            break;
        }
    }
    return found;
}

/* These types may only be linked if the group has a trigger. */
s16 type_needs_group_trigger(Object *o) {
    u8 type = o->type;
    s16 result;

    if (type == TYPE_HUNTER || type == TYPE_SMALL_HUNTER || type == TYPE_WARY_HUNTER || type == TYPE_LIFE_STATUE
        || type == TYPE_FULL_HEALTH || type == TYPE_PLUM || type == TYPE_PLUM_FLOATING || type == TYPE_PLUM_HANGING
        || type == TYPE_ROLLING_BALL || type == TYPE_SPIKED_BALL || type == TYPE_SMALL_FORM_INSECT
        || type == TYPE_CAGE || type == TYPE_BULLET_WAITING || type == TYPE_DARK_CREATURE
        || type == TYPE_HOT_ROCK_FLYING || type == TYPE_HOT_ROCK_FALLING || type == TYPE_BREAKING_BOULDER
        || type == TYPE_KING)
        result = 1;
    else
        result = 0;
    return result;
}

s16 type_never_in_group(Object *o) {
    s16 type = o->type;
    s16 result;

    if (type_flags[type].acts_alone || type == TYPE_HEALTH_ORB || type == TYPE_DRUM_WITH_EYE
        || type == TYPE_DRUM || type == TYPE_DOTS_TRIGGER || type == TYPE_NUMBERED_ORB
        || type == TYPE_FIST_ABILITY || type == TYPE_FIST || type == TYPE_FIST_POWER_UP
        || type == TYPE_WALKER_REMEMBERED || type == TYPE_GROUP_WAKER || type == TYPE_PLANK
        || type == TYPE_LEVEL_CURTAIN || type == TYPE_WAVES_BACK || type == TYPE_WAVES_FRONT || type == TYPE_WALKER
        || type == TYPE_TING || type == TYPE_FAIRY_DUST || type == TYPE_LAVA || type == TYPE_SCROLL_SIGN
        || type == TYPE_MR_SAX_FEET || type == TYPE_START_AGAIN_SIGN || type == TYPE_START_POSITION
        || type == TYPE_SAUCER || type == TYPE_MIXED_VIKING || type == TYPE_MIXED_VIKING_2
        || type == TYPE_FIST_HOLDER || type == TYPE_JOE_BALL)
        result = 1;
    else
        result = 0;
    return result;
}

/* own_3E of the trigger keeps its successor in the ring, so groups_restore_triggers can put it back. That happens at a
   checkpoint: the groups are restored for saving and released again. */
void groups_release_triggers(void) {
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;
    s16 last;
    s16 next;

    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_GROUP_TRIGGER) {
            /* Walk around to the object that points to the trigger. */
            next = group_next[i];
            last = i;
            while (next != last && next != i) {
                if (o->flags & OBJ_ALIVE)
                    level_objects.list[next].flags &= ~OBJ_ALIVE;
                last = next;
                next = group_next[next];
            }
            if (next == i) {
                group_next[last] = group_next[i];
                if (group_next[last] == last)
                    level_objects.list[last].flags &= ~OBJ_LINKED;
                o->own_3E = group_next[i];
                group_next[i] = i;
                o->flags &= ~OBJ_LINKED;
            }
        }
    }
}

void object_leave_group(Object *o) {
    s16 start = o->id;
    s16 before = start;
    s16 next;

    while ((next = group_next[before]) != start)
        before = next;
    group_next[before] = group_next[o->id];
    if (group_next[before] == before)
        level_objects.list[before].flags &= ~OBJ_LINKED;
    group_next[o->id] = o->id;
    o->flags &= ~OBJ_LINKED;
}

void groups_check_types(void) {
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;

    for (i = 0; i < count; o++, i++) {
        if (group_next[i] != i) {
            if (type_never_in_group(o) || (type_needs_group_trigger(o) && !group_has_trigger(o)))
                object_leave_group(o);
            else
                OBJECT_FLAGS(o)->linked = 1;
        } else {
            OBJECT_FLAGS(o)->linked = 0;
        }
    }
}
