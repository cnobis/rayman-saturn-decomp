/* The music outside the levels' own tracks. The first argument is the CD track, the second picks its volume from row 0
   of the tables in cd_music.c. */
#include "common.h"
#include "game.h"
#include "sound.h"

/* The music starts with the first seed and is not restarted by others. After a death or the end of a level it can start
   again. */
void music_play_planting_once(void) {
    if (planting_music_started == 0) {
        cd_track_play_after_wait(9, 1, PLAY_ENDLESSLY);
        planting_music_started = 1;
    }
}

/* Riding the Moskito */
void music_play_flight_fast(void) {
    cd_track_play_after_wait(28, 2, PLAY_ENDLESSLY);
}

void music_play_flight_slowed(void) {
    cd_track_play_after_wait(25, 3, PLAY_ENDLESSLY);
}

/* object_play_sound starts it with the sounds of the defeated Mr Sax, Mr Stone, Mr Skops and Space Mama. The falling
   Moskito starts it too, and its sound also occurs in a step of the magician. */
void music_play_boss_defeated(void) {
    cd_track_play_after_wait(49, 4, PLAY_ENDLESSLY);
}

void music_play_press_start(void) {
    cd_track_play_after_wait(4, 5, PLAY_ONCE);
}

void music_play_level_done(void) {
    flashes_allowed = 0;
    cd_track_play_after_wait(TRACK_LEVEL_DONE, 6, PLAY_ONCE);
    planting_music_started = 0;
}

/* keep_sequence_once has no lasting effect. cd_track_play_after_wait calls sound_stop_all again, and that ends the
   sequence. */
void music_play_death(void) {
    flashes_allowed = 0;
    keep_sequence_once = 1;
    UNDECLARED(sound_stop_all)();
    cd_track_play_after_wait(TRACK_DEATH, 7, PLAY_ONCE);
    planting_music_started = 0;
}

void music_play_world_4_intro(void) {
    cd_track_play_after_wait(51, 8, PLAY_ENDLESSLY);
}

void music_play_picture_story(void) {
    cd_track_play_after_wait(4, 9, PLAY_ENDLESSLY);
}

/* also on the world map and in the ending */
void music_play_menu(void) {
    cd_track_play_after_wait(49, 10, PLAY_ENDLESSLY);
}

/* The continue screen, and the moment the player decides to go on */
void music_play_countdown(void) {
    cd_track_play_after_wait(12, 11, PLAY_ENDLESSLY);
}

void music_play_countdown_end(void) {
    cd_track_play_after_wait(50, 12, PLAY_ENDLESSLY);
}

/* Never called. */
void music_play_uncalled_once(void) {
    cd_track_play_after_wait(49, 13, PLAY_ONCE);
}

/* Never called. */
void music_play_uncalled_loop(void) {
    cd_track_play_after_wait(49, 14, PLAY_ENDLESSLY);
}

void music_play_first_picture(void) {
    cd_track_play_after_wait(TRACK_FIRST_PICTURE, 15, PLAY_ONCE);
}

void music_play_arena_closed(void) {
    cd_track_play_after_wait(29, 16, PLAY_ENDLESSLY);
}

/* Called at the end of two screens. */
void music_play_nothing(void) {
}
