#include "common.h"
#include "arithmetic.h"
#include "boss.h"
#include "camera.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "object_types.h"
#include "pad.h"
#include "player.h"
#include "saves.h"
#include "world_map.h"

/* pixels */
#define FEET_BELOW_PLACE 8

/* ABS with the test reversed, which compiles differently */
#define MAGNITUDE(x) ((x) < 0 ? -(x) : (x))
/* along the longer axis of the path */
#define PIXELS_GONE own_6B

extern u8 *save_offer_text;
extern u8 *game_saved_text;
extern u8 *save_unavailable_text;

void map_set_save_place_texts(void);
void map_show_game_saved(s16 i);

void game_prepare_for_map(void) {
    current_world = 0;
    current_level = 0;
    world_exit_requested = 1;
    level_change_requested = 1;
    current_map_place = 0;
    map_camera_x = 0;
    map_camera_y = MAP_CAMERA_Y_MAX;
    map_player_flip = 1;
    last_place_finished = 0;
    game_over = 0;
    map_set_save_place_texts();
}

void player_use_map_sprites(void) {
    if (player.sprites != map_player_object.sprites) {
        player_form_scratch = player;
        player.sprites = map_player_object.sprites;
        player.unk_08 = map_player_object.unk_08;
        player.scale = SCALE_HALF;
    }
}

void player_restore_sprites(void) {
    player.sprites = player_form_scratch.sprites;
    player.unk_08 = player_form_scratch.unk_08;
    player.blank_sprite = player_form_scratch.blank_sprite;
    player.scale = 0;
}

void map_enter(void) {
    Object *o;
    MapPlace *place;
    u8 k;
    s16 i;

    screen_finished = 0;
    on_map_screen = 1;
    player_override = 0;
    if (!demo_playing) {
        world_exit_requested = 0;
        map_place = current_map_place;
    }
    map_start_place = map_place;
    player_use_map_sprites();
    object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
    player.x = map_places[map_place].x - player.offset_x;
    player.y = map_places[map_place].y - player.offset_y + FEET_BELOW_PLACE;
    player.speed_x = 0;
    player.speed_y = 0;
    scale_length_switch(0);
    map_opening_progress = 0;
    k = 0;
    cage_done_count = 0;
    o = map_place_objects;
    for (i = 0; i < PLACE_COUNT; i++) {
        o->type = TYPE_MAP_PLACE;
        place = &map_places[k];
        o->start_x = place->x - 78;
        o->start_y = place->y - 64;
        o->start_state = 5;
        if (((MapPlaceBits *)&place->flags)->opening & 1)
            o->start_step = PLACE_SHOWS_OPENING;
        else if (place->done_count) {
            cage_done_count += place->done_count;
            if (place->done_count == CAGES_PER_PLACE)
                o->start_step = PLACE_SHOWS_6_CAGES;
            else
                o->start_step = PLACE_SHOWS_1_CAGE;
        } else if (i == PLACE_CANDY_CHATEAU)
            o->start_step = o->step = PLACE_SHOWS_CANDY_CHATEAU;
        else
            o->start_step = PLACE_SHOWS_NO_CAGE;
        o->scale = 0;
        o->offset_x = 80;
        o->offset_y = 64;
        object_reset(o);
        map_object_update_screen_pos(o);
        /* out of step with each other */
        o->frame = i % o->anims[OBJECT_STEP(o).anim].frame_count;
        k++;
        if (k > PLACE_COUNT)
            k = PLACE_COUNT;
        o++;
    }
    if (!(map_places[PLACE_CANDY_CHATEAU].flags & PLACE_OPEN) && cage_done_count >= CAGE_COUNT)
        map_places[PLACE_CANDY_CHATEAU].flags |= PLACE_OPENING;
    level_camera_saved_x = camera_x;
    level_camera_saved_y = camera_y;
    camera_x = map_camera_x;
    camera_y = map_camera_y;
    arena_x_min = 0;
    arena_x_max = MAP_CAMERA_X_MAX;
    arena_y_min = 0;
    arena_y_max = MAP_CAMERA_Y_MAX;
    forced_scroll_x = -1;
    forced_scroll_y = -1;
    camera_rest_shift_right = 30;
    camera_rest_shift_left = 30;
    ((ObjectFlags *)&player.flags_base)->flip = map_player_flip;
    map_set_save_place_texts();
    map_init_texts();
    if (map_save_requested) {
        if (usable_save_count)
            UNDECLARED(save_write)(current_save_slot);
        map_save_requested = 0;
    }
}

void map_select_up(void) {
    map_place = map_places[map_place].neighbors[NEIGHBOR_UP];
}

void map_select_down(void) {
    map_place = map_places[map_place].neighbors[NEIGHBOR_DOWN];
}

void map_select_right(void) {
    map_place = map_places[map_place].neighbors[NEIGHBOR_RIGHT];
}

void map_select_left(void) {
    map_place = map_places[map_place].neighbors[NEIGHBOR_LEFT];
}

void map_move_player(void) {
    scroll_dx = player.speed_x;
    scroll_dy = player.speed_y;
    player.x += player.speed_x;
    player_fine_speed_x = player.speed_x;
    player.y += player.speed_y;
}

/* The player stands while map_place equals map_start_place. Choosing a direction puts the neighbor into map_place,
   and he walks there at one pixel per frame along the longer axis. A or C enters the level, or offers to save at a
   save place. */
void map_update_player(void) {
    s16 dx;
    s16 dy;
    s16 gone_x; /* distance covered (unsigned) */
    s16 gone_y;
    s16 off_x;  /* signed */
    s16 off_y;

    if (map_place == map_start_place) {
        if (pad_a_or_c()) {
            if (IS_SAVE_PLACE(map_place)) {
                if (usable_save_count != 0 && map_places[map_place].text == save_offer_text) {
                    UNDECLARED(fade_out_and_wait)();
                    UNDECLARED(fade_in_begin)();
                    UNDECLARED(vdp2_hide_nbg1)();
                    if ((u8)save_ask_write()) {
                        if (UNDECLARED(save_write)(current_save_slot)) {
                            UNDECLARED(save_check_after_failure)();
                            UNDECLARED(save_show_failed_message)();
                        } else
                            map_show_game_saved(map_place);
                        map_change_texts();
                    }
                    UNDECLARED(fade_out_and_wait)();
                    UNDECLARED(fade_in_begin)();
                    UNDECLARED(vdp2_nbg1_show_picture)(MAP_WIDTH, MAP_HEIGHT);
                }
            } else
                world_exit_requested = 1;
        } else if (pad_right(0))
            map_select_right();
        else if (pad_left(0))
            map_select_left();
        else if (pad_down(0))
            map_select_down();
        else if (pad_up(0))
            map_select_up();
        if (map_place != map_start_place) {
            if (map_places[map_place].flags >> 7) {
                player.PIXELS_GONE = 0;
                object_set_state_and_step(&player, PLAYER_WALKING, WALK_NORMAL);
                map_change_texts();
            } else
                map_place = map_start_place;
        }
    } else {
        dx = map_places[map_place].x - map_places[map_start_place].x;
        dy = map_places[map_place].y - map_places[map_start_place].y;
        if (dx < 0)
            ((ObjectFlags *)&player.flags_base)->flip = 0;
        else
            ((ObjectFlags *)&player.flags_base)->flip = 1;
        /* On a horizontal or vertical path one of the two is not initialized. That is harmless, since it is only
           multiplied by 0 and compared with 0. */
        if (dx != 0 && dy != 0) {
            if (MAGNITUDE(dy) > MAGNITUDE(dx)) {
                gone_y = player.PIXELS_GONE;
                gone_x = MAGNITUDE(player.PIXELS_GONE * dx / dy);
            } else {
                gone_x = player.PIXELS_GONE;
                gone_y = MAGNITUDE(player.PIXELS_GONE * dy / dx);
            }
        } else if (dx == 0)
            gone_y = player.PIXELS_GONE;
        else if (dy == 0)
            gone_x = player.PIXELS_GONE;
        player.PIXELS_GONE++;
        off_x = SIGN(dx) * gone_x;
        off_y = SIGN(dy) * gone_y;
        player.speed_x = off_x + map_places[map_start_place].x - player.offset_x - player.x;
        player.speed_y = off_y + map_places[map_start_place].y - player.offset_y + FEET_BELOW_PLACE - player.y;
        if (MAGNITUDE(gone_x) >= MAGNITUDE(dx) && MAGNITUDE(gone_y) >= MAGNITUDE(dy)) {
            map_start_place = map_place;
            if (player.state != PLAYER_STANDING) {
                object_set_state_and_step(&player, PLAYER_STANDING, STAND_REST);
                player.speed_x = 0;
                player.speed_y = 0;
                player.x = map_places[map_place].x - player.offset_x;
                player.y = map_places[map_place].y - player.offset_y + FEET_BELOW_PLACE;
            }
        }
    }
    map_move_player();
    map_object_update_screen_pos(&player);
    /* The two branches are the same. */
    if (((ObjectFlags *)&player.flags_base)->flip)
        scale_set_origin(player.screen_x + player.offset_x, player.screen_y + player.offset_y);
    else
        scale_set_origin(player.screen_x + player.offset_x, player.screen_y + player.offset_y);
    object_animate(&player);
}

void map_update(void) {
    frame_dividers_advance();
    map_update_player();
    map_update_places();
    camera_follow_player();
    map_move_camera(scroll_dx, scroll_dy);
    map_slide_texts();
}

#define SET_SAVE_PLACE_TEXTS(TEXT) \
    map_places[PLACE_FIRST_SAVE].text = TEXT; \
    map_places[PLACE_FIRST_SAVE + 1].text = map_places[PLACE_FIRST_SAVE].text; \
    map_places[PLACE_FIRST_SAVE + 2].text = map_places[PLACE_FIRST_SAVE].text; \
    map_places[PLACE_FIRST_SAVE + 3].text = map_places[PLACE_FIRST_SAVE].text; \
    map_places[PLACE_FIRST_SAVE + 4].text = map_places[PLACE_FIRST_SAVE].text; \
    map_places[PLACE_FIRST_SAVE + 5].text = map_places[PLACE_FIRST_SAVE].text

void map_set_save_place_texts(void) {
    if (usable_save_count) {
        SET_SAVE_PLACE_TEXTS(save_offer_text);
    } else {
        SET_SAVE_PLACE_TEXTS(save_unavailable_text);
    }
}

void map_show_game_saved(s16 i) {
    map_set_save_place_texts();
    map_places[i].text = game_saved_text;
}

void map_leave(void) {
    Object *o;

    map_camera_x = camera_x;
    map_camera_y = camera_y;
    camera_x = level_camera_saved_x;
    camera_y = level_camera_saved_y;
    o = &player;
    map_player_flip = ((ObjectFlags *)&o->flags_base)->flip;
    player_restore_sprites();
    map_set_save_place_texts();
    screen_finished = 0;
    if (o->hit_points == NO_HIT_POINTS_LEFT)
        o->hit_points = 0;
}

/* Once Joe has asked for help, level 3 of the caves is replaced by the dark level 4, which the player enters with the
   firefly. After Mr Dark's defeat, entering Candy Chateau ends the game at once. */
void map_choose_level(void) {
    current_map_place = map_place;
    if (demo_playing == 0) {
        requested_level = map_places[current_map_place].level;
        map_place = map_places[current_map_place].world;
    }
    if (map_place == WORLD_CAVES && requested_level == 3 && (progress_flags[1] & JOE_HAS_ASKED)) {
        requested_level++;
        player_abilities[1] |= HAS_FIREFLY;
    } else if (map_place == WORLD_CAVES && requested_level == 4 && (progress_flags[1] & JOE_HAS_ASKED)
               && demo_playing) {
        player_abilities[1] |= HAS_FIREFLY;
    } else if (map_place == WORLD_CANDY_CHATEAU && (progress_flags[0] & MR_DARK_DEFEATED)) {
        last_place_finished = 1;
        game_over = 1;
        game_completed = 1;
        world_exit_requested = 1;
    }
}
