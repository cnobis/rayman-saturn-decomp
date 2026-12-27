/* Boulders, stone caps, cloud shots and sparks. Sending one takes the first inactive object of its type. */
#include "common.h"
#include "camera.h"
#include "effects.h"
#include "enemies.h"
#include "level.h"
#include "mr_stone.h"
#include "object_types.h"
#include "player.h"
#include "script.h"
#include "sound.h"
#include "sounds.h"

#define BOULDER_WAY(o) (o)->own_3C

/* After that he holds one as part of his own sprite. */
#define FRAMES_TO_MR_STONE 38

#define LET_PLAYER_FALL(o) \
    if (player.link == (o)->id) { \
        player.link = -1; \
        (o)->own_40 = OUT_OF_REACH_NEAR; \
        object_set_state_and_step(&player, PLAYER_IN_AIR, AIR_FALL); \
    }

extern s16 D_060B2160; /* never read */

void boulder_burst(Object *o) {
    sound_play(SOUND_ROCK_BREAKS);
    o->x += 20;
    o->speed_x = -1;
    object_throw_rock_pieces(o);
    o->x -= 40;
    o->speed_x = 1;
    object_throw_rock_pieces(o);
    o->x += 20;
    object_show_burst(o);
}

/* For BOULDER_IN_PLACE this also sets where Mr Stone walks, which depends on the side he strikes from. */
void boulder_land(Object *o) {
    object_play_sound(SOUND_ROCK_LANDS, o->id);
    switch (BOULDER_WAY(o)) {
    case BOULDER_LOBBED:
        o->speed_y = -5;
        o->counts[0] = 3 - o->counts[0];
        break;
    case BOULDER_IN_PLACE:
        o->speed_y = -5;
        o->counts[0] = 3 - o->counts[0];
        mr_stone_walk_target_x = o->x + (o->flags & OBJ_FLIP ? -130 : 25);
        break;
    case BOULDER_ON_PLAYER:
        boulder_burst(o);
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        LET_PLAYER_FALL(o);
        boulder_count--;
        break;
    }
    object_put_on_ground(o);
}

/* They alternate between the left and the right edge. */
void stone_cap_send(Object *sender) {
    Object *o = level_objects.list;
    s16 count = level_objects.count;
    s16 i;
    s16 x;

    for (i = 0; i < count; i++) {
        if (o->type == TYPE_STONE_CAP_SENT && !(o->flags & OBJ_ACTIVE)) {
            if (!((((sender->flags >> 1) & 1) + stone_caps_left_to_send) & 1)) {
                x = -20;
                o->flags |= OBJ_FLIP;
            } else {
                x = 260;
                o->flags &= ~OBJ_FLIP;
            }
            object_reset(o);
            o->script_pos = -1;
            o->x = x;
            o->y = sender->y - 20;
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o->speed_x = 0;
            o->speed_y = 0;
            o->state = 2;
            o->flags2 &= ~OBJ2_SPLASHED;
            o->step = 2;
            if (o->flags & OBJ_FLIP)
                script_go_to_label(o, 1, 1);
            else
                script_go_to_label(o, 0, 1);
            object_update_screen_pos(o);
            if (mr_stone_is_harder == 0)
                o->hit_points = 1;
            o++;
            break;
        }
        o++;
    }
}

/* Every boulder but the one he catches is entered in boulder_ids. */
void boulder_send(Object *sender, s16 way) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *o;
    s16 count;
    s16 i;
    s16 part;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type != TYPE_BOULDER || (o->flags & OBJ_ACTIVE))
            continue;
        if (way == BOULDER_ON_PLAYER)
            o->flags2 &= ~OBJ2_CARRIES;
        else
            o->flags2 |= OBJ2_CARRIES;
        /* where the boulder is in his own sprite: above his head for a throw, at his feet when he loses it */
        part = way != BOULDER_LOBBED ? 8 : 9;
        o->flags &= ~OBJ_FLIP;
        object_part_box(sender, part, &x, &y, &w, &h);
        if (way == BOULDER_THROWN) {
            o->x = x - o->offset_x + (w >> 1) + (sender->flags & OBJ_FLIP ? 64 : -64);
            o->y = y - 40;
            o->speed_x = sender->flags & OBJ_FLIP ? 12 : -12;
            o->speed_y = 0;
            o->flags = (sender->flags & OBJ_FLIP) | (o->flags & ~OBJ_FLIP);
        } else if (way == BOULDER_LOBBED) {
            o->x = x - o->offset_x + (w >> 1) + (sender->flags & OBJ_FLIP ? 9 : -9);
            o->y = y - 40;
            o->speed_x = sender->flags & OBJ_FLIP ? 2 : -2;
            o->speed_y = -5;
            o->flags = (sender->flags & OBJ_FLIP) | (o->flags & ~OBJ_FLIP);
        } else {
            if (way == BOULDER_TO_MR_STONE) {
                o->x = sender->x + (sender->flags & OBJ_FLIP ? 120 : -36);
                o->y = sender->y - 185;
                o->speed_y = 4;
            } else {
                if (way < BOULDER_IN_ROW) {
                    o->x = player.x;
                    if (o->x < 40)
                        o->x = 40;
                    if (o->x > 200)
                        o->x = 200;
                } else {
                    if (sender->flags & OBJ_FLIP)
                        o->x = 240 - fight_record.fight.next_slot * 50;
                    else
                        o->x = fight_record.fight.next_slot * 50 - 20;
                }
                o->y = sender->y - 200;
                o->speed_y = 0;
            }
            o->speed_x = 0;
        }
        o->timer = FRAMES_TO_MR_STONE;
        if (way != BOULDER_TO_MR_STONE)
            o->counts[1] = 10;
        else
            o->counts[1] = 7;
        if (way == BOULDER_LOBBED)
            o->counts[1] = 3;
        o->state = 2;
        o->step = 6;
        script_go_to_label(o, 1, 1);
        object_update_screen_pos(o);
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->counts[0] = 0;
        if (way < BOULDER_IN_ROW)
            BOULDER_WAY(o) = way;
        else
            BOULDER_WAY(o) = BOULDER_ON_PLAYER;
        if (way != BOULDER_TO_MR_STONE) {
            boulder_ids[boulder_count] = o->id;
            boulder_count++;
        }
        return;
    }
}

/* It comes down at the left end of the level and waits there until Mr Stone's first hit sends him to it. */
void boulder_send_from_left(void) {
    Object *o;
    s16 count;
    s16 i;
    u8 flags;

    i = 0;
    o = level_objects.list;
    count = level_objects.count;
    for (; i < count; o++, i++) {
        if (o->type != TYPE_BOULDER || (o->flags & OBJ_ACTIVE))
            continue;
        o->x = -40;
        mr_stone_walk_target_x = -15;
        o->y = 160;
        o->speed_x = 0;
        o->speed_y = 0;
        flags = o->flags; /* compiles differently without the local */
        o->flags = flags & ~OBJ_FLIP;
        o->timer = FRAMES_TO_MR_STONE;
        o->counts[1] = 3;
        o->state = 2;
        o->step = 6;
        script_go_to_label(o, 1, 1);
        object_update_screen_pos(o);
        o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
        o->flags2 |= OBJ2_CARRIES;
        o->counts[0] = 0;
        BOULDER_WAY(o) = BOULDER_IN_PLACE;
        boulder_ids[boulder_count] = o->id;
        boulder_count++;
        return;
    }
}

/* Used by the fight and by the walking and jumping types. */
void mr_stone_reset(Object *o) {
    object_update_screen_pos(o);
    o->flags = (o->flags | OBJ_ALIVE) & ~OBJ_ACTIVE;
    o->own_3C = 0;
    o->counts[1] = 10;
    fight_phase = 0;
    fight_started = 0;
    fight_action_count = 10;
    mr_stone_walk_target_x = NO_WALK_TARGET;
    mr_stone_strike_lands = 0;
    mr_stone_action_row = 0;
    mr_stone_action_index = 0;
    D_060B2160 = 0;
    fight_record.walk.countdown = WAITS_FOR_PLAYER;
    fight_record.walk.pace = 0;
    fight_record.walk.pushes_camera = 0;
    fight_record.fight.hit_phase = BLOW_NONE;
    fight_record.fight.next_slot = 1;
    stone_caps_left_to_send = 0;
    camera_shake_x_step = 0;
}

/* mr_stone_strike_lands breaks whichever boulder is updated first. A thrown boulder gets 1 pixel per frame faster at
   each wall and breaks at the fourth. */
void boulder_update(Object *o) {
    s16 ahead;
    s16 cell;

    if (mr_stone_strike_lands) {
        boulder_burst(o);
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
        LET_PLAYER_FALL(o);
        mr_stone_strike_lands = 0;
        boulder_count--;
        mr_stone_walk_target_x = NO_WALK_TARGET;
    }
    if (BOULDER_WAY(o) == BOULDER_TO_MR_STONE && --o->timer == 0)
        o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
    ahead = o->speed_x < 0 ? -20 : 20;
    cell = ((o->x + o->offset_x + ahead) >> 4) + level_map.w * ((o->y + 40) >> 4);
    if (!tile_flags[level_map.map[cell * 4 + 2]].is_block)
        return;
    switch (BOULDER_WAY(o)) {
    case BOULDER_THROWN:
        object_play_sound(SOUND_ROCK_LANDS, o->id);
        if (ABS(o->speed_x) == 12) {
            o->speed_x = o->speed_x > 0 ? -13 : 13;
            o->speed_y = 0;
        } else if (ABS(o->speed_x) == 13) {
            o->speed_x = o->speed_x > 0 ? -14 : 14;
            o->speed_y = 0;
        } else if (ABS(o->speed_x) == 14) {
            o->speed_x = o->speed_x > 0 ? -15 : 15;
            o->speed_y = 0;
        } else if (ABS(o->speed_x) == 15) {
            boulder_burst(o);
            o->flags &= ~(OBJ_ACTIVE | OBJ_ALIVE);
            LET_PLAYER_FALL(o);
            boulder_count--;
        }
        break;
    case BOULDER_LOBBED:
        object_play_sound(SOUND_ROCK_LANDS, o->id);
        o->speed_x = 0;
        BOULDER_WAY(o) = BOULDER_IN_PLACE;
        break;
    }
}

/* cloud_shot_update turns it into a rain cloud. It starts at part 10 (the fist that has just struck). */
void cloud_shot_send(Object *sender) {
    Object *o;
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    s16 count;
    s16 i;

    o = level_objects.list;
    i = 0;
    count = level_objects.count;
    for (; i < count; o++, i++) {
        if (o->type == TYPE_CLOUD_SHOT && !(o->flags & OBJ_ACTIVE)) {
            ((ObjectFlags *)&o->flags_base)->flip = ((ObjectFlags *)&sender->flags_base)->flip;
            o->speed_y = 0;
            if (!(o->flags & OBJ_FLIP))
                o->speed_x = OBJECT_STEP(o).speed_left;
            else
                o->speed_x = OBJECT_STEP(o).speed_right;
            object_part_box(sender, 10, &x, &y, &w, &h);
            o->x = x + w - o->offset_x + (sender->flags & OBJ_FLIP ? 16 : -16);
            o->y = y;
            o->start_x = o->x;
            o->start_y = o->y;
            script_go_to_label(o, (o->flags >> 1) & 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_show_burst(o);
            return;
        }
    }
}

/* One spark comes from part 3 and one from part 2. They use two consecutive objects. The speeds set here have the wrong
   sign, which never shows: object_follow_command replaces them with the speed of the step before the first move. */
void spark_shot_send_pair(Object *sender) {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
    Object *o;
    s16 count;
    s16 i;

    o = level_objects.list;
    count = level_objects.count;
    for (i = 0; i < count; o++, i++) {
        if (o->type == TYPE_SPARK_SHOT_PAIR && !(o->flags & OBJ_ACTIVE)) {
            o->flags = (sender->flags & OBJ_FLIP) | (o->flags & ~OBJ_FLIP);
            o->speed_y = 0;
            if (!(o->flags & OBJ_FLIP))
                o->speed_x = 7;
            else
                o->speed_x = -7;
            object_part_box(sender, 3, &x, &y, &w, &h);
            if (!(sender->flags & OBJ_FLIP))
                w = 0;
            o->x = x + w - o->offset_x;
            o->y = y - 8;
            o->start_x = o->x;
            o->start_y = o->y;
            script_go_to_label(o, (o->flags >> 1) & 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            o++;
            o->flags = (sender->flags & OBJ_FLIP) | (o->flags & ~OBJ_FLIP);
            o->speed_y = 0;
            if (!(o->flags & OBJ_FLIP))
                o->speed_x = 7;
            else
                o->speed_x = -7;
            object_part_box(sender, 2, &x, &y, &w, &h);
            if (!(sender->flags & OBJ_FLIP))
                w = 0;
            o->x = x + w - o->offset_x;
            o->y = y - 8;
            o->start_x = o->x;
            o->start_y = o->y;
            script_go_to_label(o, (o->flags >> 1) & 1, 1);
            object_update_screen_pos(o);
            o->flags |= OBJ_ACTIVE | OBJ_ALIVE;
            object_show_burst(o);
            return;
        }
    }
}

/* Never called. */
void boulder_send_straight(Object *sender) {
    boulder_send(sender, BOULDER_THROWN);
}

/* Never called. */
void boulder_send_lobbed(Object *sender) {
    boulder_send(sender, BOULDER_LOBBED);
}
