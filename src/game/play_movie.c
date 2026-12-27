/* The movie player is a separate program (CPK.BIN on the disc). It is loaded over work RAM low and called with the name
   of the movie, a flag that lets A, B, C or Start skip it, and the movie directory. It reprograms video and sound, so
   machine_init has to run again after every movie. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "lib/sega_vdp.h"
#include "loading.h"
#include "progress.h"
#include "sound.h"

#define MOVIE_PLAYER 0x0024B000
#define CALL_MOVIE_PLAYER(MOVIE, CAN_SKIP) ((void (*)())MOVIE_PLAYER)(MOVIE, CAN_SKIP, movie_directory_name)

extern const char movie_player_file_name[8];
extern const char movie_directory_name[4];
extern const char game_start_movie_name[6];
extern const char startup_movie_name[6];
extern const char ending_movie_name[10];

INCLUDE_ASM(main, movie_player_file_name);

void movie_play_game_start(void) {
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    frame_change_wait();
    file_load(movie_player_file_name, (u8 *)MOVIE_PLAYER, 150000);
    CALL_MOVIE_PLAYER(game_start_movie_name, 1);
    vdp1_init_drawing(&vdp1_memory_address);
    machine_init();
    UNDECLARED(cd_music_set_full_volume)();
    UNDECLARED(sound_load_world_bank)(WORLD_DREAM_FOREST);
    UNDECLARED(fade_in_begin)();
}

INCLUDE_ASM(main, startup_movie_name);

void movie_play_startup(void) {
    file_load(movie_player_file_name, (u8 *)MOVIE_PLAYER, 123700);
    UNDECLARED(fade_out_and_wait)();
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    CALL_MOVIE_PLAYER(startup_movie_name, 0);
    machine_init();
    UNDECLARED(cd_music_set_full_volume)();
    UNDECLARED(fade_in_begin)();
}

INCLUDE_ASM(main, ending_movie_name);

void movie_play_ending(void) {
    UNDECLARED(draw_list_begin)();
    draw_list_end();
    frame_change_wait();
    file_system_start();
    file_load(movie_player_file_name, (u8 *)MOVIE_PLAYER, 123700);
    CALL_MOVIE_PLAYER(ending_movie_name, 0);
    machine_init();
    UNDECLARED(cd_music_set_full_volume)();
    UNDECLARED(fade_in_begin)();
}
