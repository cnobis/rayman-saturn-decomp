/* What a platform does about the player on top of it (player.link holds its id): springs, sinking platforms, clouds
   that dissolve. To get rid of him a platform puts a large value into own_40, because player_find_platform only
   considers objects at a small distance.

   timer, link, own_3C and own_3E are counters here and mean something different for each type. */
#include "common.h"
#include "friends.h"
#include "game.h"
#include "object_types.h"
#include "pad.h"
#include "platforms.h"
#include "player.h"
#include "script.h"

#define GIVES_WAY 11

#define CLOUD_SHOWN 20
#define CLOUD_DISSOLVES 7

/* player_start_jump needs a standing player. A charged fist is released on the way. */
#define PLAYER_STAND_READY() \
    switch (IN_STEP(player.state, player.step)) { \
    case IN_STEP(PLAYER_STANDING, FIST_WIND_UP): \
    case IN_STEP(PLAYER_STANDING, FIST_WOUND_UP): \
        fist_launch(); \
    } \
    object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);

/* 2 pixels per frame toward the side of the platform he is closer to */
#define PLAYER_JUMP_TO_NEAR_SIDE() \
    object_part_box(o, o->own_5E[1], &x, &y, &w, &h); \
    if (player.x + player.offset_x - x < w >> 1) \
        player_fine_speed_x = -512; \
    else \
        player_fine_speed_x = 512;

#define PLAYER_FALL(STEP) \
    object_set_state_and_step(&player, PLAYER_IN_AIR, STEP); \
    player_set_air_speeds(fast); \
    air_frames = 0; \
    player.own_3E = 0;

void object_update_as_platform(Object *o) {
    s16 x, y, w, h;
    s16 limit;
    u8 fast;
    u8 just_landed;

    if (player_abilities[1] & IS_SMALL)
        limit = 256;
    else
        limit = 512;
    fast = ABS(player_fine_speed_x) > limit;
    switch (o->type) {
    /* Springs. link is the delay in frames before the player is thrown. He goes a little higher than in a normal
       jump. */
    case TYPE_SPRING:
    case TYPE_SPRING_FLOWER:
    case TYPE_WALKING_DRUM:
    case TYPE_SPRING_STUMP:
    case TYPE_SPRING_PEN:
        if (player.link == o->id) {
            if (o->timer)
                o->timer--;
            if (o->timer == 0) {
                jump_button_phase = 1;
                PLAYER_STAND_READY()
                player_start_jump();
                o->own_40 = OUT_OF_REACH;
                player.speed_y -= 3;
                air_frames = 12;
                if (o->type == TYPE_SPRING_PEN)
                    object_set_state_and_step(o, STATE_AT_REST, 17);
                else if (o->type == TYPE_WALKING_DRUM) {
                    if (o->state != STATE_AT_REST || o->step != 2)
                        object_set_state_and_step(o, STATE_AT_REST, 1);
                    else
                        object_set_state_and_step(o, STATE_AT_REST, 3);
                } else if (o->type == TYPE_SPRING_STUMP && o->state == STATE_AT_REST && o->step == 0) {
                    fairy_dust_show_at_object(&player);
                    script_go_to_label(o, 1, 1);
                }
                PLAYER_JUMP_TO_NEAR_SIDE()
            }
        } else
            o->timer = o->link;
        break;
    /* Hurts him after the same delay. */
    case TYPE_HURTING_CLOUD:
        if (player.link == o->id) {
            if (o->timer)
                o->timer--;
            if (o->timer == 0) {
                object_part_box(o, o->own_5E[1], &x, &y, &w, &h);
                player_take_hit(0, 0);
                if (player.x + player.offset_x - x < w >> 1)
                    player.flags |= OBJ_FLIP;
                else
                    player.flags &= ~OBJ_FLIP;
            }
        } else
            o->timer = o->link;
        break;
    /* The viking's knives are springs in step 9. */
    case TYPE_KNIFE:
        if (player.link == o->id && o->state == STATE_AT_REST && o->step == 9) {
            if (o->timer)
                o->timer--;
            if (o->timer == 0) {
                jump_button_phase = 1;
                PLAYER_STAND_READY()
                player_start_jump();
                o->own_40 = OUT_OF_REACH;
                player.speed_y -= 4;
                air_frames = 12;
                object_set_state_and_step(o, STATE_AT_REST, 10);
                PLAYER_JUMP_TO_NEAR_SIDE()
            }
        } else
            o->timer = o->link;
        break;
    /* own_3E starts counting down from own_3C when the player steps on. */
    case TYPE_GIVING_WAY_PLATFORM:
    case TYPE_GIVING_WAY_PLATFORM_2:
        if (o->flags & OBJ_ALIVE) {
            if (player.link == o->id || o->own_3E != o->own_3C) {
                if (o->own_3E == o->own_3C) {
                    object_set_step(o, GIVES_WAY);
                    o->own_3E--;
                } else {
                    if (o->own_3E)
                        o->own_3E--;
                    if (o->own_3E == 0) {
                        object_reset(o);
                        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
                        if (player.link == o->id) {
                            player.link = -1;
                            o->own_40 = OUT_OF_REACH_NEAR;
                            PLAYER_FALL(AIR_FALL)
                        }
                    }
                }
            }
        } else
            o->own_40 = OUT_OF_REACH_NEAR;
        break;
    /* own_3E delays the start by 20 frames and own_3C is the time it takes to crumble. The player falls when own_3C
       reaches timer. In Dream Forest the cloud flickers meanwhile (layer 0 is not drawn), leaves play and enters again
       later. Everywhere else it grows back at the end of its animation. */
    case TYPE_CRUMBLING_CLOUD:
        if (o->own_3E) {
            if (player.link != o->id && o->own_3E == 20)
                break;
            if (--o->own_3E == 0)
                object_set_step(o, GIVES_WAY);
        } else if (o->own_3C) {
            o->own_3C--;
            if (current_world == WORLD_DREAM_FOREST) {
                if (frame_divider[2])
                    o->layer = 0;
                else
                    o->layer = 4;
            }
            if (o->own_3C > o->timer)
                break;
            if (player.link == o->id) {
                player.link = -1;
                PLAYER_FALL(AIR_TOP)
                o->own_40 = OUT_OF_REACH;
                player.speed_y = 0;
            }
            o->flags2 &= ~OBJ2_CARRIES;
        } else if (current_world != WORLD_DREAM_FOREST) {
            if (player.link == o->id) {
                player.link = -1;
                PLAYER_FALL(AIR_TOP)
                player.speed_y = 0;
                o->own_40 = OUT_OF_REACH;
            }
            if (o->step == 6 && OBJECT_ANIM_ENDS(o))
                object_reset(o);
            if (o->step == CLOUD_SHOWN)
                o->flags2 |= OBJ2_CARRIES;
        } else {
            o->flags &= ~OBJ_ACTIVE;
            o->entry_state = ENTRY_OUT_WITH_GROUP;
            o->flags2 |= OBJ2_CARRIES;
            o->layer = 4;
            if (player.link == o->id) {
                player.link = -1;
                PLAYER_FALL(AIR_TOP)
                player.speed_y = 0;
                o->own_40 = OUT_OF_REACH;
            }
        }
        break;
    /* Sinks at the speed of the player's landing, which player_find_platform has stored in link, then swings back up
       (all in STATE_IN_AIR) and throws him off at the top. If he jumps before that, he takes part of the platform's
       speed with him. */
    case TYPE_SPRINGY_PLATFORM:
        /* The jump button is ignored in the frame of the landing. */
        just_landed = 0;
        if (player.link == o->id) {
            if (o->state != STATE_IN_AIR && o->link != 0) {
                just_landed = 1;
                object_set_state_and_step(o, STATE_IN_AIR, 4);
                o->own_3E = 0;
                o->counts[0] = 0;
                o->counts[1] = 0;
                o->timer = o->link + 1;
                o->speed_y = o->timer;
                o->link = 0;
            } else if (o->timer == o->link + 1)
                just_landed = 1;
        }
        if (o->state != STATE_IN_AIR)
            break;
        if (o->speed_y < -o->timer) {
            object_set_state_and_step(o, STATE_AT_REST, 2);
            o->y = o->start_y;
            o->timer = 0;
            o->speed_y = 0;
            if (player.link == o->id) {
                /* Bug: this adds 0, since y has just been reset. TYPE_SPRINGY_CLOUD has the right order. */
                player.y += o->start_y - o->y;
                PLAYER_STAND_READY()
                jump_button_phase = 1;
                player_start_jump();
                o->own_40 = OUT_OF_REACH;
                air_frames = 12;
            }
        } else if (!just_landed && player.link == o->id && jump_button_phase % 2 == 1 && JUMP_HELD()) {
            player_start_jump();
            if (player.state == PLAYER_IN_AIR)
                o->own_40 = OUT_OF_REACH;
            if (o->speed_y >= -2 && o->speed_y <= 2)
                player.speed_y -= 2;
            else if (o->speed_y < -2)
                player.speed_y += o->speed_y - 2;
        }
        break;
    /* Like TYPE_SPRINGY_PLATFORM, but the early jump is limited to a speed of 7. */
    case TYPE_SPRINGY_CLOUD:
        just_landed = 0;
        if (player.link == o->id) {
            if (o->state != STATE_IN_AIR && o->link != 0) {
                just_landed = 1;
                object_set_state_and_step(o, STATE_IN_AIR, 3);
                o->own_3E = 0;
                o->counts[0] = 0;
                o->counts[1] = 0;
                o->timer = o->link + 1;
                o->speed_y = o->timer;
                o->link = 0;
            } else if (o->timer == o->link + 1)
                just_landed = 1;
        }
        if (o->state != STATE_IN_AIR)
            break;
        if (o->speed_y < -o->timer) {
            object_set_state_and_step(o, STATE_AT_REST, 24);
            o->timer = 0;
            o->speed_y = 0;
            if (player.link == o->id) {
                player.y += o->start_y - o->y;
                PLAYER_STAND_READY()
                jump_button_phase = 1;
                player_start_jump();
                o->own_40 = OUT_OF_REACH;
                air_frames = 12;
            }
            o->y = o->start_y;
        } else if (!just_landed && player.link == o->id && jump_button_phase % 2 == 1 && JUMP_HELD()) {
            player_start_jump();
            if (player.state == PLAYER_IN_AIR)
                o->own_40 = OUT_OF_REACH;
            if (o->speed_y >= -2 && o->speed_y <= 2)
                player.speed_y -= 2;
            else if (o->speed_y < -2) {
                player.speed_y += o->speed_y;
                if (player.speed_y < -7)
                    player.speed_y = -7;
            }
        }
        break;
    /* Appears and disappears every link frames. In Dream Forest this uses layer 0, elsewhere it dissolves. */
    case TYPE_BLINKING_CLOUD:
        if (o->step == CLOUD_SHOWN) {
            if (o->timer == 0) {
                o->timer = o->link;
                if (current_world != WORLD_DREAM_FOREST)
                    object_set_step(o, CLOUD_DISSOLVES);
                else if (o->layer)
                    o->layer = 0;
                else
                    o->layer = 3;
            } else
                o->timer--;
        }
        if ((current_world == WORLD_DREAM_FOREST && o->layer == 0) || (current_world != WORLD_DREAM_FOREST
            && o->step != CLOUD_SHOWN)) {
            if (player.link == o->id) {
                player.link = -1;
                PLAYER_FALL(AIR_FALL)
                player.speed_y = 0;
            }
            o->own_40 = OUT_OF_REACH_NEAR;
        }
        break;
    /* timer is the lifetime. own_3E is a shorter one that starts when the player steps on. */
    case TYPE_RAIN_CLOUD:
        if (o->step == CLOUD_DISSOLVES) {
            if (o->frame == o->anims[o->anim].frame_count - 1 && frame_divider[OBJECT_STEP(o).timing >> 4] == 0)
                o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            if (player.link == o->id) {
                player.link = -1;
                PLAYER_FALL(AIR_FALL)
                player.speed_y = 0;
            }
            o->own_40 = OUT_OF_REACH_NEAR;
        }
        if (o->step == CLOUD_SHOWN) {
            if (player.link == o->id || o->own_3E != o->own_3C)
                o->own_3E--;
            if (o->timer == 0 || o->own_3E == 0)
                object_set_step(o, CLOUD_DISSOLVES);
            else
                o->timer--;
        }
        break;
    }
}
