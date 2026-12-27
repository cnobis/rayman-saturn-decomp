/* Sega's sound driver on the 68000 plays the sound effects as single MIDI notes or as whole sequences. The music is CD
   audio. */
#ifndef SOUND_H
#define SOUND_H

#include "lib/sega_cd.h"
#include "object.h"
#include "sounds.h"
#include "types.h"

/* The command argument of sound_driver_command. Only the driver's sequences 0 and 1 are used. */
enum {
    DRIVER_SEQUENCE_START = 1, /* sequence 0 or 1, bank, song in the bank, priority */
    DRIVER_SEQUENCE_STOP = 2,
    DRIVER_SEQUENCE_PAUSE = 3,
    DRIVER_SEQUENCE_RESUME = 4,
    DRIVER_SEQUENCE_VOLUME = 5,
    DRIVER_MIDI = 9            /* message, channel and two data bytes */
};

/* Bits 0 to 2 are the type of the message, bits 3 to 7 its priority. The two LATE messages have the lowest one. */
enum {
    MIDI_LATE_CONTROL = 3,
    MIDI_LATE_PROGRAM = 4,
    MIDI_NOTE_OFF = 248,
    MIDI_NOTE_ON = 249,
    MIDI_CONTROL = 251
};

enum {
    MIDI_CONTROL_PAN = 10,
    MIDI_CONTROL_BANK = 32
};

/* Used in place of an object's id */
enum {
    SOUND_OF_PLAYER = -1,
    SOUND_OF_NOBODY = -2
};

#define NO_SOUND -1

/* The third argument of cd_track_play. The first two are a track and a column of the volume tables, except with
   PLAY_LEVEL_TRACK, where they are the world and the level. */
enum {
    PLAY_ONCE = 0,
    PLAY_ENDLESSLY = 1,
    PLAY_LEVEL_TRACK = 15
};

/* cd_track_wait_protected lets these finish. */
enum {
    TRACK_FIRST_PICTURE = 16,
    TRACK_LEVEL_DONE = 26,
    TRACK_DEATH = 27
};

/* music_frames_left of a track that does not fade out */
#define MUSIC_NO_COUNT 2010

typedef struct {
    s16 key;               /* MIDI note */
    s16 note_end;          /* end of the note's range in its instrument (-1 if the row has no note) */
    s16 holds;             /* plays until it is stopped */
    s16 volume;
    s16 unk_8;
    s16 unk_A;
    s16 repeats;           /* starts again even if it is the object's last sound */
    s16 stops_before_next; /* is cut off by the object's next sound */
} SoundRow;

/* What a channel of the driver plays */
typedef struct {
    s16 object_id;
    s16 volume;
    s16 pan;
    s16 sound;
    s16 unk_8;
    s16 unk_A;
} SoundVoice;

/* A sound with a start delay */
typedef struct {
    s16 object_id;
    s16 sound;
    s16 note_end;
    s16 holds;
    s16 key;
    s16 base_volume;
    s16 volume;
    s16 pan;
    u32 due_frame;     /* in level_frame_count */
    s16 has_follow_up; /* see sound_follow_ups in sound/play.c */
} WaitingSound;

extern SoundRow sound_table[256];
extern s16 sound_volume;           /* 0 to 127 */
extern SoundVoice sound_voices[32];
extern s16 sound_channel_held[33]; /* 1 while a sound that holds is playing on it */
extern s16 sound_last_channel;     /* where the last search for a free one ended */
extern WaitingSound waiting_sounds[30];
extern s16 waiting_sound_count;

#define WAITING_SOUND_MOVE_UP(i) \
    waiting_sounds[i].object_id = waiting_sounds[(i) + 1].object_id; \
    waiting_sounds[i].sound = waiting_sounds[(i) + 1].sound; \
    waiting_sounds[i].note_end = waiting_sounds[(i) + 1].note_end; \
    waiting_sounds[i].holds = waiting_sounds[(i) + 1].holds; \
    waiting_sounds[i].key = waiting_sounds[(i) + 1].key; \
    waiting_sounds[i].base_volume = waiting_sounds[(i) + 1].base_volume; \
    waiting_sounds[i].volume = waiting_sounds[(i) + 1].volume; \
    waiting_sounds[i].pan = waiting_sounds[(i) + 1].pan; \
    waiting_sounds[i].due_frame = waiting_sounds[(i) + 1].due_frame; \
    waiting_sounds[i].has_follow_up = waiting_sounds[(i) + 1].has_follow_up;

extern s16 last_sound_objects[30]; /* the owners of the entries in last_sounds */
extern s16 last_sounds[30];
extern s16 sound15_ask_count;      /* sounds 15 and 80 play only on every few requests */
extern s16 sound80_ask_count;

extern s16 sound_sequence0_on;
extern s16 sound_sequence1_on;
extern s16 sound_sequence1_object;
extern s16 keep_sequence_once; /* the next sound_stop_all spares sequence 1 */

/* A new track mutes the driver. The next call of object_update_sound brings it back to 60, and the one after that to
   127. */
extern s16 master_volume_dip_requested;
extern s16 master_volume_is_dipped;
extern u16 sound_fade_count;

/* A Ting has one of the steps 24 to 31. Each has its own note. */
#define FIRST_TING_STEP 24
extern u8 ting_notes[8];

extern u8 sound_command_first_text[4];
extern u8 sound_command_second_text[6];

#define DRIVER_SEND(COMMAND, A, B, C, D) \
    sound_driver_command(sound_command_first_text, 0, 0, 0, sound_command_second_text, COMMAND, A, B, C, D)

extern s16 music_volume;      /* 0 to 127 */
extern s16 music_is_paused;
extern s16 music_frames_left; /* until the end of the fade out, or MUSIC_NO_COUNT */
extern s16 track_set_number;  /* 0 or 1 (changes with every new track in a level) */
extern CdPlay track_play_request;
extern s16 next_track_requested;
extern s8 planting_music_started;

/* sound/music_pieces.c */
void music_play_planting_once(void);
void music_play_flight_fast(void);
void music_play_flight_slowed(void);
void music_play_boss_defeated(void);
void music_play_press_start(void);
void music_play_level_done(void);
void music_play_death(void);
void music_play_world_4_intro(void);
void music_play_picture_story(void);
void music_play_menu(void);
void music_play_countdown(void);
void music_play_countdown_end(void);
void music_play_first_picture(void);
void music_play_arena_closed(void);
void music_play_nothing(void);

/* sound/cd_music.c */
void cd_music_set_full_volume(void);
void sound_load_world_bank(u16 world);
void cd_track_wait_protected(void);
void cd_track_play_after_wait(u16 number, u16 level, u16 repeat);
s8 cd_track_play(u16 number, u16 level, u16 repeat);
void cd_track_set_fade_countdown(u16 world, u16 level);
void cd_music_set_volume(u8 volume);
s16 sound_fade_frame(void);

/* sound/voices.c */
void sound_stub_king(void);
void sound_stop_all(void);
void sound_mute_held(void);
s16 object_sound_pan(Object *o);
u8 object_sound_volume(Object *o);
void sound_apply_volume_setting(s16 setting);
void music_apply_volume_setting(s16 volume);
void sound_apply_stereo_setting(s16 stereo);
s16 object_last_sound(s16 id);
s16 sound_waiting_find(s16 id);
s16 sound_voice_find_by_object(s16 id);
s16 sound_voice_find_by_either(s16 id, s16 sound);
void sound_waiting_remove(s16 id);
void sound_waiting_drop_late(void);
void sound_voice_release_object(s16 id);

/* sound/play.c */
void object_play_sound(s16 sound, s16 object_id);
void sound_play(s16 id);
void object_update_sound(s16 id);
void object_update_sound_pan(s16 id);
void sound_stop_inactive_objects(void);
void sound_pause(void);
void sound_resume(void);
s16 sound_note_on(s32 start, s32 end, s16 holds, s16 key, s16 channel, s16 volume, s16 pan);
s32 sound_note_off(s16 channel, s16 holds, s16 key);

/* assembly */
s32 sound_driver_stop_sequences();
s32 sound_driver_command(u8 *a, s32 b, s32 c, s32 d, u8 *e, s32 command, s32 p1, s32 p2, s32 p3, s32 p4);
s32 sound_driver_set_volume(s32 volume);
s32 sound_driver_send_pending(void);
s32 cd_audio_set_volume(u8 left, u8 right, s8 left_pan, s8 right_pan);

#endif
