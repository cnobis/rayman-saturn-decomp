#ifndef LEVEL_H
#define LEVEL_H

#include "object.h"
#include "types.h"

typedef struct {
    s16 tile; /* index of its graphics */
    u8 type;  /* TILE_* */
    u8 unk_3;
} MapCell;

typedef struct {
    s16 w;     /* in tiles */
    s16 h;
    s32 count; /* w * h */
    u8 *map;   /* array of MapCell */
} LevelMap;

/* Adding 16 to one of the slopes or to TILE_GROUND gives the slippery version. */
enum {
    TILE_EMPTY = 0,
    TILE_TURN_MARK = 1, /* walking objects turn around here */
    TILE_STEEP_1 = 2,   /* rises to the right, 1:1 */
    TILE_STEEP_2 = 3,
    TILE_GENTLE_1 = 4,  /* left and right half of a rise of 8 pixels per tile */
    TILE_GENTLE_2 = 5,
    TILE_GENTLE_3 = 6,  /* the same falling */
    TILE_GENTLE_4 = 7,
    TILE_HURTS = 8,
    TILE_THROWS_UP = 9,
    TILE_WATER = 10,
    TILE_CLIMB = 12,
    TILE_GROUND = 14,   /* can be entered from below */
    TILE_BLOCK = 15,
    TILE_SLIPPERY_STEEP_1 = 18,
    TILE_SLIPPERY_STEEP_2 = 19,
    TILE_SLIPPERY_GENTLE_1 = 20,
    TILE_SLIPPERY_GENTLE_2 = 21,
    TILE_SLIPPERY_GENTLE_3 = 22,
    TILE_SLIPPERY_GENTLE_4 = 23,
    TILE_SLIPPERY_FIRST = TILE_SLIPPERY_STEEP_1,
    TILE_SLIPPERY_LAST = TILE_SLIPPERY_GENTLE_4,
    TILE_KILLS = 24,
    TILE_PLUNGE = 25,
    TILE_SLIPPERY_GROUND = 30
};

#define CELL_SIZE 16 /* pixels */

typedef struct {
    u8 is_wall : 1;  /* blocks horizontal movement */
    u8 is_ground : 1;
    u8 hurts : 1;
    u8 is_slippery : 1;
    u8 is_block : 1; /* solid from every side */
    u8 is_turn_mark : 1;
    u8 is_slope : 1;
    u8 bit0 : 1;
} TileFlags;

typedef struct {
    Object *list;
    u8 count;
} LevelObjectList;

typedef struct {
    u32 alive_bits[8];   /* by object index. Only TYPE_DOTS_TRIGGER and TYPE_GROUP_TRIGGER keep theirs */
    s16 depth_counts[8]; /* drifting dots per depth layer */
    s16 dots_speed_x;
    s16 dots_speed_y;
    s16 camera_x;
    s16 camera_y;
    s16 play_frames;
    s16 player_x;
    s16 player_y;
    s16 screen_x;
    s16 screen_y;
    s16 flip;
    s16 toucher_id;      /* the photographer (-1 at the start of the level) */
    s16 toucher_x;
    s16 toucher_y;
    u8 group_links[256]; /* copy of group_next */
    u8 toucher_noticed;
    u8 toucher_marked;
    u8 tiles[5];         /* player.tile to player.tile_below */
    u8 anim;
    u8 frame;
    u8 state;
    u8 step;
    u8 fist_power;
    u8 swapped_sides;
    u8 can_super_helicopter;
    u8 can_attack;
    u8 death_countdown;
    u8 is_set;
    u8 ting_count;
} Checkpoint;

extern LevelMap level_map;
extern s16 level_map_height;     /* the field h of level_map */
extern TileFlags tile_flags[32]; /* by tile type */

extern LevelObjectList level_objects;
extern s16 active_ids[100]; /* terminated by -1 */
extern s16 active_count;
extern u8 *group_next;      /* circular lists of object ids, an object without a group points to itself */

extern s16 level_change_requested; /* leaves the loops of the current level */
extern s16 level_entered_anew;     /* 0 on the way back from a side level */
extern u8 level_ending;            /* a boss is defeated and the player does MOVE_WORLD_DONE */
extern u8 last_place_finished;     /* starts the ending */
extern u8 skip_level_fade_out;     /* one time only */

extern s32 level_frame_count;
extern s16 screen_frame_count; /* negative while a won timed level waits for its result screen */
extern u8 play_frame_count;

extern Checkpoint level_start_record;
extern Checkpoint checkpoint_record;
extern s16 return_camera_x;      /* position before a side level */
extern s16 return_camera_y;
extern s16 return_player_x;
extern s16 return_player_y;
extern s16 level_camera_saved_x; /* while the map or the continue screen is up */
extern s16 level_camera_saved_y;

#define NO_TIME_LIMIT (-2)
#define FRAMES_BEFORE_CLOCK 120
extern s16 level_has_time_limit;
extern s16 level_time_limits[192];   /* seconds (32 entries per world) */
extern s32 level_time_left;          /* frames */
extern u8 timed_tings_left;
extern s32 tings_before_timed_level; /* ting_count is borrowed for the level's own Tings */
extern u8 timed_level_won_bits[24];  /* 32 bits per world */
extern u8 pending_ting_count;        /* won in a side level, not yet added to ting_count */

/* The Moskito the player rides */
extern s16 vehicle_object_id; /* -1 if the level has none */
extern u8 vehicle_requested;

extern u8 level_has_texts;
extern u8 level_text_first_index; /* lines of text_lines (255 for none) */
extern u8 level_text_second_index;

extern s16 level_background;             /* index of the background file within the world */
extern u8 level_background_pages[7][25]; /* [world][level - 1] */
extern s8 level_background_types[][25];  /* [world][level] */

/* Types 0, 1 and 3 have sprite panels that scroll horizontally. */
enum {
    BACKGROUND_WHOLE = 0,     /* scrolls like BACKGROUND_BANDS, but transitions show it in one piece */
    BACKGROUND_BANDS = 1,     /* horizontal bands with a speed each */
    BACKGROUND_VERTICAL = 2,  /* scrolls vertically in three groups of columns and has single sprites */
    BACKGROUND_STILL = 3,
    BACKGROUND_WITHOUT_SPRITES = 4,
    BACKGROUND_LAST_FIGHT = 5 /* breaks into shards */
};

extern s16 level_color_offset_red; /* in effect whenever no fade runs */
extern s16 level_color_offset_green;
extern s16 level_color_offset_blue;

/* A shuffled list of transitions between levels, of which the first ten are used. None repeats until all were shown. */
extern u8 level_transition_numbers[12];
extern u8 level_transitions_left; /* not shown yet */
extern u8 level_transition_count; /* what level_transitions_left restarts from */
extern u8 level_transition_drawn; /* index of the last draw */

/* level/saved_objects.c */
void objects_save_alive_flags(void);
void objects_restore_alive_flags(void);

/* level/clock.c */
void frame_dividers_clear(void);
void frame_dividers_advance(void);
void level_fill_time_limits(void);
s16 level_get_time_limit(void);
void level_run_time_limit(void);
void level_run_fades(void);

/* level/time_result.c */
s32 time_result_screen_update(void);

/* level/begin_and_end.c */
void game_init_new(void);
void level_request_start(void);
void level_begin(u8 new_level);
void groups_restore_triggers(void);
void level_loop_end(void);
void level_restart_after_death(void);
void player_mount_moskito(u8 *flag);

/* level/checkpoint.c */
void checkpoint_clear(void);
void checkpoint_clear_at_level_end(void);
void checkpoint_save(Object *toucher, Checkpoint *record);
void checkpoint_restore(Checkpoint *record);
void checkpoint_update_objects(void);

/* level/timed_level.c */
u8 timed_level_is_won(s32 world, s32 level);
void timed_level_set_won(s32 world, s32 level);
void timed_level_update_win(void);
void player_add_pending_tings(void);
void timed_levels_clear_won(void);

/* level/exits.c */
void level_choose_next(Object *o);
void player_end_level_move(void);

/* level/finish.c */
void level_finish(void);

#endif
