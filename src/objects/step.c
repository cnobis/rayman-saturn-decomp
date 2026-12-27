#include "common.h"
#include "arithmetic.h"
#include "game.h"
#include "object.h"
#include "object_types.h"
#include "player.h"
#include "sound.h"

/* Protection that remains when the hit animation is over */
#define SAFE_FRAMES_AFTER_HIT 60

/* Returns 1 if a rule that counts frames changed the speed in this frame. The change is one pixel per frame, or 16/16
   for types with fine_speed_y. */
s16 object_apply_gravity(Object *o) {
    s16 was_due;
    s16 change;
    u8 rule;

    was_due = 0;
    change = 0;
    rule = OBJECT_STEP_BITS(o)->gravity;
    if (rule != GRAVITY_NONE) {
        if (o->type == TYPE_DRUM_WITH_EYE || o->type == TYPE_DRUM) {
            /* frames for which it still hangs in the air */
            if (o->own_69)
                o->own_69--;
            else if (!o->counts[0]) {
                o->speed_y++;
                was_due = 1;
            }
        } else {
            switch (rule) {
            case GRAVITY_EVERY_SECOND_FRAME:
                if (!frame_divider[2]) {
                    was_due = 1;
                    change = 1;
                }
                break;
            case GRAVITY_BY_FIRST_COUNT:
                if (!o->counts[0]) {
                    was_due = 1;
                    change = 1;
                }
                break;
            case GRAVITY_BY_SECOND_COUNT:
                if (!o->counts[1]) {
                    was_due = 1;
                    change = 1;
                }
                break;
            case GRAVITY_TOWARD_1:
                if (o->speed_y < 1)
                    change = 1;
                else if (o->speed_y > 1)
                    change = -1;
                break;
            case GRAVITY_TOWARD_MINUS_2:
                if (o->speed_y > -2)
                    change = -1;
                else if (o->speed_y < -2)
                    change = 1;
                break;
            case GRAVITY_UP_BY_FIRST_COUNT:
                if (!o->counts[0])
                    change = -1;
                break;
            case GRAVITY_BY_PERIOD:
                if (++o->counts[0] >= o->counts[1]) {
                    o->counts[0] = 0;
                    was_due = 1;
                    change = 1;
                }
                break;
            case GRAVITY_UP_BY_PERIOD:
                if (++o->counts[0] >= o->counts[1]) {
                    o->counts[0] = 0;
                    change = -1;
                    was_due = 1;
                }
                break;
            }
        }
        if (type_flags[o->type].fine_speed_y)
            change = signed_shift_left(change, 4);
        o->speed_y += change;
    }
    return was_due;
}

/* For a backward step n counts from the end, but the original is off by one: 0 gives the frame after the last. */
void object_set_frame(Object *o, u8 n) {
    s16 last = o->anims[o->anim].frame_count - 1;

    if (OBJECT_STEP(o).flags & STEP_BACKWARD)
        o->frame = last - MIN(last, n) + 1;
    else
        o->frame = MIN(last, n);
}

void object_animate(Object *o) {
    s16 old_anim;
    s16 old_frame;
    Step *step;
    Anim *old;
    Anim *anim;
    u8 changed;

    old_frame = o->frame;
    old_anim = o->anim;
    step = &OBJECT_STEP(o);
    old = &o->anims[old_anim];
    if (step->timing >> 4 && frame_divider[step->timing >> 4] == 0) {
        /* STEP_BACKWARD. The plain test gives different code. */
        if (!(step->flags >> 2 >> 1 & 1))
            o->frame++;
        else
            o->frame--;
    }
    o->anim = step->anim;
    anim = &o->anims[o->anim];
    switch (o->anim_change) {
    case 1:
        /* If the new step has the same animation, it continues. */
        if (o->anim != old_anim) {
            if (!(step->flags & STEP_BACKWARD))
                o->frame = 0;
            else
                o->frame = anim->frame_count - 1;
        }
        object_play_sound(OBJECT_STEP(o).sound, o->id);
        break;
    case 2:
        if (!(step->flags & STEP_BACKWARD))
            o->frame = 0;
        else
            o->frame = anim->frame_count - 1;
        object_play_sound(OBJECT_STEP(o).sound, o->id);
        break;
    }
    /* 255 is one before the first frame. */
    if (o->frame >= anim->frame_count || o->frame == 255) {
        o->step = step->next_step;
        o->state = step->next_state;
        step = &OBJECT_STEP(o);
        o->anim = step->anim;
        anim = &o->anims[o->anim];
        /* The player gets up after a hit. The second half of the condition lacks the test for TYPE_PLAYER, so any
           object whose animation ends in that frame triggers it too. */
        if ((o->type == TYPE_PLAYER && player_prev_step == AIR_HIT
             && (player_prev_state == PLAYER_IN_AIR || player_prev_state == PLAYER_FLYING) && o->step != AIR_HIT)
            || (player_prev_step == STAND_HIT_LYING && player_prev_state == PLAYER_STANDING
                && o->step != STAND_HIT_LYING)) {
            if (player.timer > SAFE_FRAMES_AFTER_HIT) {
                if (!(player_abilities[2] & IS_CHANGED_BY_DRUMSTICK))
                    player.timer = SAFE_FRAMES_AFTER_HIT;
            }
        }
        o->frame = step->flags & STEP_BACKWARD ? anim->frame_count - 1 : 0;
        object_play_sound(OBJECT_STEP(o).sound, o->id);
    }
    o->anim_change = 0;
    if (o->flags2 & OBJ2_CARRIES)
        object_track_part(o, anim, old, old_frame);
    changed = old_frame != o->frame || old_anim != o->anim;
    OBJECT_FLAGS2(o)->anim_changed = changed;
}
