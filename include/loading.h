/* Sprites are loaded into VDP1 memory, tiles and backgrounds into VDP2 memory, and the objects and the map of a level
   into work RAM low. A picture that still has to be processed goes to work_buffer. */
#ifndef LOADING_H
#define LOADING_H

#include "lib/sega_file.h"
#include "types.h"

#define LOW_RAM_AT(ADDRESS) ((u8 *)(ADDRESS))

/* The files contain absolute pointers and only work at these addresses. World 1 is the only one with an object file for
   the whole world. The objects of its levels are loaded behind that file. */
#define WORLD1_OBJECTS_FILE LOW_RAM_AT(0x0024B000)
#define WORLD1_OBJECTS_BYTES 0x9000
#define WORLD1_LEVEL_OBJECTS_FILE LOW_RAM_AT(0x0024B000 + WORLD1_OBJECTS_BYTES)
#define LEVEL_OBJECTS_FILE LOW_RAM_AT(0x0024B000)
#define LEVEL_MAP_FILE LOW_RAM_AT(0x002B0000)

/* Size limit for file_load. Every full-screen picture is smaller. */
#define PICTURE_BYTES_MAX 500000

extern u8 work_buffer[];        /* work RAM high (behind the program) */
extern u8 common_load_buffer[]; /* objects that all levels share (at the start of work RAM low) */

extern s16 in_subdirectory; /* 0 while the root is the current directory */
extern const char picture_parent_directory[4];
extern const char world1_directory_name[4];
extern const char world2_directory_name[4];
extern const char world3_directory_name[4];
extern const char world4_directory_name[4];
extern const char world5_directory_name[4];
extern const char world6_directory_name[4];

/* Used by file_start_load and by the ending */
extern FileRecord *started_file;

/* The picture in work_buffer (in pixels) */
extern s16 picture_width;
extern s16 picture_height;

extern u16 tile_palette_colors[7][256]; /* from the world's .PAL file */
extern u16 world1_level6_9_colors_2[256];

extern u8 screen_step_number; /* of the hidden code on the continue screen, or the page in text/screens.c */

/* loading/sprite_palettes.c */
void sprite_palettes_load(void);

/* loading/disc_files.c */
void level_files_open(const char *dta_name, const char *img_name, const char *xmp_name);
void level_files_read(s16 world);
u8 file_system_start(void);
u8 file_enter_directory(const char *name);
s32 file_load(const char *name, void *target, u32 size);

/* loading/world_files.c */
void world_load_tiles(s16 world);
void world5_level_toggle_update(s16 world, s16 level);
void world_load_common_files(s16 world);
void vignette_load(s16 world);
void level_load(s16 world, s16 level);
void background_load_page(s16 world, s16 level, s16 page);
void common_files_load(void);
void sega_picture_load(void);

/* loading/still_pictures.c */
void title_pictures_load(void);
s32 game_over_load_picture(void);
void level_load_own_picture(void);
void ending_picture_lay_out(void);

/* loading/enter_world.c */
void world_enter(void);
void level_enter(void);
void save_erase_slot(void);
void start_screen_update(void);
void game_begin_hook(void);
void level_begin_hook(void);
void game_end_hook(void);
void world_end_hook(void);
void level_fade_out(void);
void start_screen_load_files(void);

/* loading/level_data.c */
void *common_objects_unpack(void);
void level_take_map(void);

#endif
