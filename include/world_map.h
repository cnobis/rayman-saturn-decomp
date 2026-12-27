#ifndef WORLD_MAP_H
#define WORLD_MAP_H

#include "calls.h"
#include "object.h"
#include "types.h"

#define PLACE_COUNT 24
#define PLACE_CANDY_CHATEAU 17 /* opens once all cages are open */
#define PLACE_FIRST_SAVE 18    /* this place and the five after it have no level, only the offer to save */
#define WORLD_OF_SAVE_PLACES 7

#define CAGES_PER_PLACE 6
#define CAGE_COUNT 102 /* 17 places * CAGES_PER_PLACE */

/* Screen position of the map's window */
#define MAP_LEFT 44
#define MAP_TOP 47

/* The whole picture in pixels */
#define MAP_WIDTH 384
#define MAP_HEIGHT 288

#define MAP_CAMERA_X_MAX 156
#define MAP_CAMERA_Y_MAX 158

typedef struct {
    s16 x;
    s16 y;
    u8 neighbors[4]; /* index of the place in each direction (its own index for none) */
    u8 flags;
    u8 done_count;   /* open cages */
    u8 world;        /* the level it leads to */
    u8 level;
    u8 text_color;
    u8 unk_D[3];
    u8 *text;        /* name */
} MapPlace;

enum {
    PLACE_OPENING = 32,     /* the path to it is growing, and the place opens when the path is complete */
    PLACE_PATHS_DRAWN = 64, /* this frame, so that a path is not drawn again from its other end */
    PLACE_OPEN = 128
};

/* The code reads the flags as fields and also by mask or shift. The two compile differently. */
typedef struct {
    u8 open : 1;
    u8 paths_drawn : 1;
    u8 opening : 1;
    u8 rest : 5;
} MapPlaceBits;

#define IS_SAVE_PLACE(place) \
    ((place) == PLACE_FIRST_SAVE || (place) == PLACE_FIRST_SAVE + 1 || (place) == PLACE_FIRST_SAVE + 2 \
     || (place) == PLACE_FIRST_SAVE + 3 || (place) == PLACE_FIRST_SAVE + 4 || (place) == PLACE_FIRST_SAVE + 5)

/* Animation steps of map_place_objects */
enum {
    PLACE_SHOWS_NO_CAGE = 39,
    PLACE_SHOWS_OPENING = 46,
    PLACE_SHOWS_1_CAGE = 47,
    PLACE_SHOWS_2_CAGES,
    PLACE_SHOWS_3_CAGES,
    PLACE_SHOWS_4_CAGES,
    PLACE_SHOWS_5_CAGES,
    PLACE_SHOWS_6_CAGES,
    PLACE_SHOWS_SAVE = 58,
    PLACE_SHOWS_CANDY_CHATEAU = 59
};

/* Indices into text_lines. The old lines slide out while the new ones slide in. */
enum {
    MAP_LINE_PLACE,
    MAP_LINE_OLD_PLACE,
    MAP_LINE_WORLD,
    MAP_LINE_OLD_WORLD
};

/* Indices into MapPlace.neighbors */
enum {
    NEIGHBOR_UP,
    NEIGHBOR_DOWN,
    NEIGHBOR_LEFT,
    NEIGHBOR_RIGHT
};

extern MapPlace map_places[PLACE_COUNT];
extern Object *map_place_objects; /* one per place and a 25th with the sprites of the frame */
extern s16 map_place;             /* where the player is or is walking to, but the world while a level runs */
extern u8 map_start_place;        /* where he comes from (equal to map_place when he stands) */
extern u8 map_opening_progress;   /* in percent (for all paths with PLACE_OPENING) */

extern u8 on_map_screen;
extern Object map_player_object; /* supplies the player's small sprites for the map */
extern u8 map_save_requested;    /* save as soon as the map opens */

extern s16 map_camera_x;
extern s16 map_camera_y;
extern u8 map_player_flip;
extern s16 map_last_camera_x; /* in the previous frame (-1 at the start) */

/* world_map/dotted_path.c */
void map_path_draw(s16 x, s16 y, s16 x2, s16 y2, s16 percent);

/* world_map/frame.c */
void map_frame_draw(void);
void menu_stub(void);

/* world_map/screen.c */
void map_screen_run(void);

/* world_map/background.c */
void map_scroll_background(s32 unused_x, s32 unused_y, s16 x, s16 y);

/* world_map/places.c */
void map_object_update_screen_pos(Object *o);
void map_move_camera(s16 dx, s16 dy);
void map_draw_all_paths(void);
void map_draw_places(void);
void map_update_places(void);

/* world_map/place_names.c */
void map_init_texts(void);
void map_change_texts(void);
void map_slide_texts(void);

/* world_map/walk.c */
void game_prepare_for_map(void);
void player_restore_sprites(void);
void map_enter(void);
void map_update(void);
void map_leave(void);
void map_choose_level(void);

#endif
