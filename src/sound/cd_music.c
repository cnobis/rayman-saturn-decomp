/* CD music, and the sound bank of each world.

   Every level has two tracks, one in each set of tables, and level_frame changes the set whenever it starts a new
   track. Row 0 of the volume tables belongs to no world. It has the volumes for the pieces in music_pieces.c. */
#include "common.h"
#include "game.h"
#include "graphics.h"
#include "level.h"
#include "lib/sega_cd.h"
#include "loading.h"
#include "pad.h"
#include "sound.h"

#define DRIVER_PROGRAM_BYTES 23520

/* in sound RAM */
#define SOUND_BANK ((u8 *)0x25A0B000)

#define LAST_INDEX 99

#define STEREO_PAN 16

extern const char sound_parent_directory[];
extern const char sound_file_name_world_1[];
extern const char sound_directory_world_1[];
extern const char sound_file_name_world_2[];
extern const char sound_directory_world_2[];
extern const char sound_file_name_world_3[];
extern const char sound_directory_world_3[];
extern const char sound_file_name_world_4[];
extern const char sound_directory_world_4[];
extern const char sound_file_name_world_5[];
extern const char sound_directory_world_5[];
extern const char sound_file_name_world_6[];
extern const char sound_directory_world_6[];

extern u8 sound_driver_program[DRIVER_PROGRAM_BYTES]; /* for the 68000 */
extern u8 sound_area_map[20];                         /* layout of the banks and sequences in sound RAM */
extern s32 sound_area_map_size;

/* [world][level] */
extern s16 first_track_numbers[7][25];
extern s16 first_track_volumes[7][25];
extern s16 second_track_numbers[7][25];
extern s16 second_track_volumes[7][25];
extern s16 second_track_fades[7][25]; /* 1 = fades out after 20 seconds */

extern u16 playing_track;

extern u8 track_command_first_text[4];
extern u8 track_command_second_text[6];

/* assembly */
void sound_driver_load(u8 *driver, s32 size, u8 *map, s32 map_size);
s32 cd_audio_silence(void);

void sound_driver_start(void) {
    sound_driver_load(sound_driver_program, DRIVER_PROGRAM_BYTES, sound_area_map, sound_area_map_size);
    track_set_number = 0;
    next_track_requested = 0;
    second_track_started = 0;
    planting_music_started = 0;
}

/* The command is sent four times in the original. */
void cd_music_set_full_volume(void) {
    cd_audio_set_volume(127, 127, 0, 0);
    cd_audio_set_volume(127, 127, 0, 0);
    cd_audio_set_volume(127, 127, 0, 0);
    cd_audio_set_volume(127, 127, 0, 0);
}

INCLUDE_ASM(main, sound_parent_directory);

/* The banks are in the root directory. The world's own directory is the current one afterwards. */
void sound_load_world_bank(u16 world) {
    if (in_subdirectory)
        file_enter_directory(sound_parent_directory);
    switch (world) {
    case WORLD_DREAM_FOREST:
        file_load(sound_file_name_world_1, SOUND_BANK, 453904);
        file_enter_directory(sound_directory_world_1);
        break;
    case WORLD_BAND_LAND:
        file_load(sound_file_name_world_2, SOUND_BANK, 461000);
        file_enter_directory(sound_directory_world_2);
        break;
    case WORLD_BLUE_MOUNTAINS:
        file_load(sound_file_name_world_3, SOUND_BANK, 479118);
        file_enter_directory(sound_directory_world_3);
        break;
    case WORLD_PICTURE_CITY:
        file_load(sound_file_name_world_4, SOUND_BANK, 454006);
        file_enter_directory(sound_directory_world_4);
        break;
    case WORLD_CAVES:
        file_load(sound_file_name_world_5, SOUND_BANK, 434366);
        file_enter_directory(sound_directory_world_5);
        break;
    case WORLD_CANDY_CHATEAU:
        file_load(sound_file_name_world_6, SOUND_BANK, 456814);
        file_enter_directory(sound_directory_world_6);
        break;
    }
    in_subdirectory = 1;
}

/* Waits for the drive if one of the pieces that must not be cut short is playing. */
void cd_track_wait_protected(void) {
    CdStatus status;

    if (playing_track == TRACK_LEVEL_DONE || playing_track == TRACK_DEATH || playing_track == TRACK_FIRST_PICTURE) {
        do {
            cd_command_get_status(&status);
        } while (status.status == CD_STATUS_PLAY || status.status == CD_STATUS_SEEK
                 || status.status == CD_STATUS_BUSY);
    }
}

INCLUDE_ASM(main, track_command_first_text);

#define PAN_CHANNELS()          \
    if (button_config.stereo) { \
        left_pan = -STEREO_PAN; \
        right_pan = STEREO_PAN; \
    } else {                    \
        right_pan = 0;          \
    }

void cd_track_play_after_wait(u16 number, u16 level, u16 repeat) {
    s8 left_pan = 0;
    s8 right_pan;
    s32 volume;
    u16 i;

    cd_track_wait_protected();
    UNDECLARED(sound_stop_all)();
    cd_audio_silence();
    sound_driver_set_volume(127);
    if (track_set_number == 0) {
        if (repeat == PLAY_LEVEL_TRACK) {
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[number][level] / 127;
            repeat = PLAY_ONCE;
            number = first_track_numbers[number][level];
        } else if (repeat == PLAY_ENDLESSLY) {
            repeat = CD_REPEAT_ENDLESSLY;
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[0][level] / 127;
        } else {
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[0][level] / 127;
        }
    } else {
        if (repeat == PLAY_LEVEL_TRACK) {
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[number][level] / 127;
            repeat = PLAY_ONCE;
            number = second_track_numbers[number][level];
        } else if (repeat == PLAY_ENDLESSLY) {
            repeat = CD_REPEAT_ENDLESSLY;
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[0][level] / 127;
        } else {
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[0][level] / 127;
        }
    }
    playing_track = number;
    track_play_request.start_mode = CD_POSITION_TRACK;
    track_play_request.start_track = number;
    track_play_request.start_index = 1;
    track_play_request.end_mode = CD_POSITION_TRACK;
    track_play_request.end_track = number;
    track_play_request.end_index = LAST_INDEX;
    track_play_request.repeat = repeat;
    cd_command_play(&track_play_request);
    cd_audio_set_volume(volume, volume, left_pan, right_pan);
    /* Reset the channels to bank 0, instrument 0. */
    for (i = 1; i < 32; i++) {
        sound_driver_command(track_command_first_text, 0, 0, 0, track_command_second_text, DRIVER_MIDI,
                             MIDI_LATE_CONTROL, i, MIDI_CONTROL_BANK, 0);
        sound_driver_command(track_command_first_text, 0, 0, 0, track_command_second_text, DRIVER_MIDI,
                             MIDI_LATE_PROGRAM, i, 0, 0);
    }
    music_frames_left = MUSIC_NO_COUNT;
    next_track_requested = 0;
}

/* For a running level. Unlike cd_track_play_after_wait it does not wait or touch the voices. It returns the volume. */
s8 cd_track_play(u16 number, u16 level, u16 repeat) {
    s8 volume, right_pan;
    s8 left_pan = 0;

    cd_audio_silence();
    sound_driver_set_volume(0);
    sound_driver_send_pending();
    if (track_set_number == 0) {
        if (repeat == PLAY_LEVEL_TRACK) {
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[number][level] / 127;
            number = first_track_numbers[number][level];
            repeat = PLAY_ONCE;
        } else if (repeat == PLAY_ENDLESSLY) {
            repeat = CD_REPEAT_ENDLESSLY;
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[0][level] / 127;
        } else {
            PAN_CHANNELS()
            volume = music_volume * first_track_volumes[0][level] / 127;
        }
    } else {
        if (repeat == PLAY_LEVEL_TRACK) {
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[number][level] / 127;
            number = second_track_numbers[number][level];
            repeat = PLAY_ONCE;
        } else if (repeat == PLAY_ENDLESSLY) {
            repeat = CD_REPEAT_ENDLESSLY;
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[0][level] / 127;
        } else {
            PAN_CHANNELS()
            volume = music_volume * second_track_volumes[0][level] / 127;
        }
    }
    playing_track = number;
    track_play_request.start_mode = CD_POSITION_TRACK;
    track_play_request.start_track = number;
    track_play_request.start_index = 1;
    track_play_request.end_mode = CD_POSITION_TRACK;
    track_play_request.end_track = number;
    track_play_request.end_index = LAST_INDEX;
    track_play_request.repeat = repeat;
    cd_audio_set_volume(volume, volume, left_pan, right_pan);
    sound_driver_send_pending();
    /* The driver was muted above. object_update_sound turns it up again. */
    master_volume_dip_requested = 1;
    cd_command_play(&track_play_request);
    sound_driver_send_pending();
    return volume;
}

/* Tracks of the first set never fade. An unmarked track of the second set leaves music_frames_left as it is. */
void cd_track_set_fade_countdown(u16 world, u16 level) {
    if (track_set_number == 0) {
        music_frames_left = MUSIC_NO_COUNT;
        return;
    }
    if ((s8)second_track_fades[world][level] == 1)
        music_frames_left = 20 * 60;
}

/* Used during the fade out. In stereo this pans the channels fully apart, although the track started with
   STEREO_PAN. */
void cd_music_set_volume(u8 volume) {
    if (button_config.stereo)
        cd_audio_set_volume(volume, volume, -127, 127);
    else
        cd_audio_set_volume(volume, volume, 0, 0);
}

/* Never called. */
void sound_driver_stop_all(void) {
    sound_driver_stop_sequences();
}

/* Never called. */
void cd_music_stub(void) {
}

#define SET_VOLUME(volume)               \
    {                                    \
        sound_driver_set_volume(volume); \
        sound_driver_send_pending();     \
    }

/* A run_screen callback that fades the sound of the start screen over about 200 frames. It returns 1 at the end of the
   fade, or as soon as a game is requested. */
s16 sound_fade_frame(void) {
    CdStatus status;

    sound_fade_count += 2;
    cd_command_get_status(&status);
    UNDECLARED(frame_dividers_advance)();
    UNDECLARED(title_object_draw)();
    UNDECLARED(start_screen_update)();
    if (game_requested)
        return 1;
    if (sound_fade_count > 400) {
        SET_VOLUME(0)
        return 1;
    }
    if (sound_fade_count > 350)
        SET_VOLUME(16)
    else if (sound_fade_count > 300)
        SET_VOLUME(32)
    else if (sound_fade_count > 250)
        SET_VOLUME(48)
    else if (sound_fade_count > 200)
        SET_VOLUME(64)
    else if (sound_fade_count > 150)
        SET_VOLUME(80)
    else if (sound_fade_count > 100)
        SET_VOLUME(96)
    else if (sound_fade_count > 50)
        SET_VOLUME(127)
    return 0;
}
