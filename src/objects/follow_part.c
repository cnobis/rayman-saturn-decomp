#include "common.h"
#include "game.h"
#include "level.h"
#include "object.h"

/* Closes the distance in jumps of 16 pixels. Less than 16 stay in `distance`. */
#define CLOSE_IN(coordinate, distance)                                       \
    while (ABS(distance) > 15) {                                             \
        coordinate += (distance) < 0 ? -16 : (distance) > 0 ? 16 : 0;        \
        distance += (distance) < 0 ? 16 : (distance) > 0 ? -16 : 0;          \
    }

/* fine_speed of the follower + 2 * fine_speed of the leader */
enum {
    BOTH_IN_PIXELS = 0,
    FOLLOWER_IN_SIXTEENTHS = 1,
    LEADER_IN_SIXTEENTHS = 2,
    BOTH_IN_SIXTEENTHS = 3
};

/* Keeps the follower at a fixed offset from one part of the leader, such as a pirate on the mast of his ship. The
   target is where the part will be in the leader's next animation frame. The follower jumps there in steps of 16
   pixels, and the rest is added to the leader's speed to give the follower's speed.

   If both count in 1/16 pixel, the leader's speed is converted to whole pixels before it is added. That looks like a
   bug. */
void object_follow_part(Object *follower, Object *leader, u8 part, s16 off_x, s16 off_y) {
    Step *step;
    s16 frame;
    u8 frame_count;
    u8 period;
    s16 follower_fine;
    s16 leader_fine;
    s16 anim;
    s16 dx;
    s16 dy;
    s16 saved_frame;
    s16 saved_anim;
    s16 box[4];

    step = &OBJECT_STEP(leader);
    period = step->timing >> 4;
    anim = step->anim;
    frame = leader->frame;
    /* The leader is about to show its next frame. */
    if (frame_divider[period] == 0) {
        /* Indexing with anim after the cast gives different code. */
        s32 number = anim;

        anim = (u8)anim;
        frame_count = leader->anims[number].frame_count;
        frame += step->flags & STEP_BACKWARD ? -1 : 1;
        if (frame < 0 || frame > frame_count - 1) {
            Step *next_step = &leader->states[step->next_state][step->next_step];
            s32 next_number;

            anim = next_step->anim;
            next_number = anim;
            anim = (u8)anim;
            frame_count = leader->anims[next_number].frame_count;
            if (next_step->flags & STEP_BACKWARD)
                frame = frame_count - 1;
            else
                frame = 0;
        }
    }
    /* object_part_box works on the current frame, so the leader is switched to the next one for the call. */
    saved_frame = leader->frame;
    saved_anim = leader->anim;
    leader->frame = frame;
    leader->anim = anim;
    object_part_box(leader, part, &box[0], &box[1], &box[2], &box[3]);
    leader->anim = saved_anim;
    leader->frame = saved_frame;
    dx = off_x + box[0] - follower->x;
    CLOSE_IN(follower->x, dx);
    dy = off_y + box[1] - follower->y;
    CLOSE_IN(follower->y, dy);
    if (dx != 0) {
        follower_fine = type_flags[follower->type].fine_speed_x;
        leader_fine = type_flags[leader->type].fine_speed_x;
        switch (follower_fine + leader_fine * 2) {
        case BOTH_IN_PIXELS:
            dx = leader->speed_x + dx;
            break;
        case BOTH_IN_SIXTEENTHS:
            dx = speed_to_frame_pixels(leader->speed_x) + dx * 16;
            break;
        case FOLLOWER_IN_SIXTEENTHS:
            dx = (leader->speed_x + dx) * 16;
            break;
        case LEADER_IN_SIXTEENTHS:
            dx = dx + speed_to_frame_pixels(leader->speed_x);
            break;
        }
    }
    if (dy != 0) {
        follower_fine = type_flags[follower->type].fine_speed_y;
        leader_fine = type_flags[leader->type].fine_speed_y;
        switch (follower_fine + leader_fine * 2) {
        case BOTH_IN_PIXELS:
            dy = leader->speed_y + dy;
            break;
        case BOTH_IN_SIXTEENTHS:
            dy = speed_to_frame_pixels(leader->speed_y) + dy * 16;
            break;
        case FOLLOWER_IN_SIXTEENTHS:
            dy = (leader->speed_y + dy) * 16;
            break;
        case LEADER_IN_SIXTEENTHS:
            dy = dy + speed_to_frame_pixels(leader->speed_y);
            break;
        }
    }
    follower->speed_x = dx;
    follower->speed_y = dy;
}

/* Returns the address behind the list if the level has no such object. */
Object *level_find_type(s32 type) {
    Object *o;
    u8 count;
    s16 i;

    o = level_objects.list;
    i = 0;
    count = level_objects.count;
    while (i < count) {
        if (o->type == (u8)type)
            break;
        o++;
        i++;
    }
    return o;
}

/* Idle means not in play. Fails like level_find_type. */
Object *level_find_idle_type(u8 type) {
    Object *o = level_objects.list;
    s16 i;

    for (i = 0; i < level_objects.count; o++, i++) {
        if (o->type == type && !(o->flags & OBJ_ACTIVE))
            break;
    }
    return o;
}
