/* Sound effects. The steps of an object name its sounds, and object_play_sound starts them. Most are single notes from
   the sound bank of the world and are listed in sound_table. Volume and pan depend on where the object is. Two start a
   sequence of the driver. */
#include "common.h"
#include "game.h"
#include "level.h"
#include "lib/sega_cd.h"
#include "object_types.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "world_map.h"

#define FULL_VOLUME 127
#define MIDDLE 64

/* object_update_sound cuts off anything quieter */
#define VOLUME_TO_STOP 40

/* sound_note_on never picks the two reserved channels on its own. Sounds that share one of them cut each other off. */
enum {
    ANY_CHANNEL = -1,
    CHANNEL_RESERVED_1 = 14, /* the player's run, the helicopter, the winding up of the fist */
    CHANNEL_RESERVED_2 = 15  /* SOUND_ROCK_LANDS and SOUND_FLASH */
};

/* The code stops these notes without looking up their rows. */
enum {
    KEY_OF_HELICOPTER = 5,
    KEY_OF_RUN = 47,
    KEY_OF_FLASH = 52
};

extern u8 sound_start_values[256];     /* passed to sound_note_on, which ignores it */
extern u8 sound_delays[256];           /* in frames */
extern s16 sound_follow_ups[256];      /* for sounds with a delay (-1 if nothing follows) */
extern u8 sound_follow_up_delays[256]; /* with 0 the follow-up is never played */

#define IS_VEHICLE(id) ((id) == vehicle_object_id && vehicle_object_id != -1)

#define TAKE_NOTE(number)               \
    end = sound_table[number].note_end; \
    holds = sound_table[number].holds;  \
    key = sound_table[number].key

/* An object cannot repeat its last sound unless repeats is set for it in sound_table. A last sound with
   stops_before_next is cut off first. */
void object_play_sound(s16 sound, s16 object_id) {
    s16 pan;
    u8 volume;
    s16 channel;
    s16 playing;
    s16 key, end, holds;
    s16 voice;
    s16 i;

    /* The shrunken player and whatever the player rides share the player's id. */
    channel = ANY_CHANNEL;
    if (player.scale && object_id == small_form_object_id)
        object_id = SOUND_OF_PLAYER;
    if (object_id == vehicle_object_id)
        object_id = SOUND_OF_PLAYER;
    if (object_id == SOUND_OF_PLAYER && sound != SOUND_PLAYER_RESTS)
        sound15_ask_count = 0;
    playing = object_last_sound(object_id);
    if (sound != playing && sound_table[playing].stops_before_next) {
        sound_waiting_remove(object_id);
        voice = sound_voice_find_by_either(object_id, playing);
        if (voice >= 0) {
            sound_note_off(voice, sound_table[sound_voices[voice].sound].holds,
                           sound_table[sound_voices[voice].sound].key);
            sound_voices[voice].object_id = SOUND_OF_NOBODY;
            sound_voices[voice].sound = NO_SOUND;
        }
    }
    if (!on_map_screen && sound != 0 && (playing != sound || sound_table[sound].repeats)) {
        /* The sounds listed here have full volume at any distance. */
        if (object_id == SOUND_OF_PLAYER || IS_VEHICLE(object_id)) {
            pan = object_sound_pan(&player);
            volume = object_sound_volume(&player);
        } else {
            pan = object_sound_pan(&level_objects.list[object_id]);
            if (sound == SOUND_OBJECT_APPEARS || (sound >= SOUND_SEAL_1 && sound <= SOUND_SEAL_2)
                || sound == SOUND_ROCK_BREAKS)
                volume = FULL_VOLUME;
            else
                volume = object_sound_volume(&level_objects.list[object_id]);
            if (sound == 73)
                pan = MIDDLE;
            if (sound == 201 || sound == SOUND_MR_SAX_HIT || sound == SOUND_MR_SAX_BLOWS
                || sound == SOUND_NOTE_BOMB_BURSTS || sound == SOUND_NOTE_BOMB_LANDS)
                volume = FULL_VOLUME;
        }

        /* Row 0 has no note, so note_end is -1. That is what remains if the switch skips the request. */
        end = sound_table[0].note_end;
        holds = sound_table[0].holds;
        switch (sound) {
        case SOUND_SPLASH:
            if (current_world != WORLD_CAVES) {
                TAKE_NOTE(SOUND_SPLASH);
            } else {
                TAKE_NOTE(SOUND_SPLASH_IN_CAVES);
            }
            break;
        case SOUND_PLAYER_RESTS:
            /* Every fourth request plays. */
            if (sound15_ask_count++ > 2) {
                TAKE_NOTE(SOUND_PLAYER_RESTS);
                sound15_ask_count = 0;
            }
            sound_waiting_remove(SOUND_OF_PLAYER);
            break;
        case SOUND_SEED:
            /* Every third request plays. */
            if (sound80_ask_count++ > 1) {
                TAKE_NOTE(SOUND_SEED);
                sound80_ask_count = 0;
            }
            break;
        case SOUND_TING_TAKEN:
            end = sound_table[SOUND_TING_TAKEN].note_end;
            holds = sound_table[SOUND_TING_TAKEN].holds;
            key = ting_notes[level_objects.list[object_id].step - FIRST_TING_STEP];
            break;
        case 53:
            /* The steps of TYPE_TEXT_RUNNER name this sound as well, but it stays silent. */
            if (level_objects.list[object_id].type != TYPE_TEXT_RUNNER) {
                TAKE_NOTE(53);
            } else {
                key = sound_table[0].key;
            }
            break;
        case SOUND_PLAYER_RUNS:
            TAKE_NOTE(SOUND_PLAYER_RUNS);
            channel = CHANNEL_RESERVED_1;
            break;
        case SOUND_FIST_WOUND_UP:
            TAKE_NOTE(SOUND_FIST_WOUND_UP);
            channel = CHANNEL_RESERVED_1;
            break;
        case SOUND_HELICOPTER:
            TAKE_NOTE(SOUND_HELICOPTER);
            channel = CHANNEL_RESERVED_1;
            break;
        case SOUND_SEQUENCE_0_STARTS:
            end = -1;
            DRIVER_SEND(DRIVER_SEQUENCE_VOLUME, 0, sound_volume, 0, 0);
            DRIVER_SEND(DRIVER_SEQUENCE_START, 0, 0, 1, 0);
            sound_sequence0_on = 1;
            break;
        case SOUND_SEQUENCE_0_STOPS:
            end = -1;
            DRIVER_SEND(DRIVER_SEQUENCE_STOP, 0, 0, 0, 0);
            sound_sequence0_on = 0;
            break;
        case SOUND_SEQUENCE_1_STARTS:
            end = -1;
            if (!sound_sequence1_on) {
                if (sound_volume) {
                    if (sound_volume <= 111)
                        DRIVER_SEND(DRIVER_SEQUENCE_VOLUME, 1, sound_volume + 15, 0, 0);
                    else
                        DRIVER_SEND(DRIVER_SEQUENCE_VOLUME, 1, 127, 0, 0);
                } else {
                    DRIVER_SEND(DRIVER_SEQUENCE_VOLUME, 1, 0, 0, 0);
                }
                DRIVER_SEND(DRIVER_SEQUENCE_START, 1, 0, 2, 0);
                sound_sequence1_on = 1;
                sound_sequence1_object = object_id;
            }
            break;
        case SOUND_ROCK_LANDS:
            TAKE_NOTE(SOUND_ROCK_LANDS);
            channel = CHANNEL_RESERVED_2;
            break;
        case SOUND_LANDING:
            DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, CHANNEL_RESERVED_1, KEY_OF_HELICOPTER, 0);
            DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, CHANNEL_RESERVED_1, KEY_OF_RUN, 0);
            TAKE_NOTE(SOUND_LANDING);
            break;
        case SOUND_LANDING_BY_WORLD:
            DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, CHANNEL_RESERVED_1, KEY_OF_HELICOPTER, 0);
            DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, CHANNEL_RESERVED_1, KEY_OF_RUN, 0);
            TAKE_NOTE(SOUND_LANDING_BY_WORLD);
            break;
        default:
            TAKE_NOTE(sound);
            break;
        }

        if (end != -1) {
            sound_waiting_remove(object_id);
            if (!sound_delays[sound]) {
                if (button_config.stereo)
                    voice = sound_note_on(sound_start_values[sound], end, holds, key, channel,
                                          (sound_volume * volume * sound_table[sound].volume) >> 14, pan);
                else
                    voice = sound_note_on(sound_start_values[sound], end, holds, key, channel,
                                          (sound_volume * volume * sound_table[sound].volume) >> 14, MIDDLE);
                if (voice != -1) {
                    sound_voice_release_object(object_id);
                    sound_voices[voice].object_id = object_id;
                    sound_voices[voice].volume = volume;
                    sound_voices[voice].pan = pan;
                    sound_voices[voice].sound = sound;
                }
            } else {
                sound_waiting_drop_late();
                sound_waiting_remove(object_id);
                waiting_sounds[waiting_sound_count].object_id = object_id;
                waiting_sounds[waiting_sound_count].sound = sound;
                waiting_sounds[waiting_sound_count].note_end = end;
                waiting_sounds[waiting_sound_count].holds = holds;
                waiting_sounds[waiting_sound_count].key = key;
                waiting_sounds[waiting_sound_count].base_volume = sound_table[sound].volume;
                waiting_sounds[waiting_sound_count].volume = volume;
                waiting_sounds[waiting_sound_count].pan = pan;
                waiting_sounds[waiting_sound_count].due_frame = sound_delays[sound] + level_frame_count;
                if (sound_follow_ups[sound])
                    waiting_sounds[waiting_sound_count].has_follow_up = 1;
                else
                    waiting_sounds[waiting_sound_count].has_follow_up = 0;
                if (waiting_sound_count <= 28)
                    waiting_sound_count++;
            }
        }
        if (sound == SOUND_MOSKITO_FALLS || sound == SOUND_MR_STONE_DEFEATED || sound == SOUND_MR_SAX_DEFEATED
            || sound == SOUND_SPACE_MAMA_DEFEATED || sound == SOUND_MR_SKOPS_DEFEATED)
            music_play_boss_defeated();
    }

    /* If the list of last sounds is full, an entry whose object is inactive is replaced. */
    i = 0;
    while (last_sound_objects[i] != object_id) {
        if (last_sound_objects[i] == SOUND_OF_NOBODY)
            break;
        i++;
        if (i == 30)
            break;
    }
    if (i == 30) {
        if (sound == 0)
            return;
        do
            i--;
        while (i != -1 && (level_objects.list[last_sound_objects[i]].flags & OBJ_ACTIVE));
        if (i == -1)
            i = 0;
        last_sound_objects[i] = object_id;
        last_sounds[i] = sound;
    } else {
        last_sound_objects[i] = object_id;
        last_sounds[i] = sound;
    }
}

/* For menus and other sounds without an object. They are centered. */
void sound_play(s16 id) {
    s16 channel;
    SoundRow *sound;
    s16 voice;

    channel = ANY_CHANNEL;
    if (id == SOUND_FLASH)
        channel = CHANNEL_RESERVED_2;
    /* The branches are the same in the original. */
    if (button_config.stereo) {
        sound = &sound_table[id];
        voice = sound_note_on(sound_start_values[id], sound->note_end, sound->holds, sound->key, channel,
                              (sound_volume * sound->volume) >> 7, MIDDLE);
    } else {
        sound = &sound_table[id];
        voice = sound_note_on(sound_start_values[id], sound->note_end, sound->holds, sound->key, channel,
                              (sound_volume * sound->volume) >> 7, MIDDLE);
    }
    if (voice != -1) {
        sound_voices[voice].sound = id;
        sound_voices[voice].object_id = SOUND_OF_NOBODY;
        sound_voices[voice].volume = 64;
        sound_voices[voice].pan = MIDDLE;
    }
}

/* Runs once per frame for every active object, and with SOUND_OF_PLAYER for the player. A voice of volume 0 was
   silenced by sound_mute_held and is played again. A follow-up sound reuses the queue entry of the sound before it. */
void object_update_sound(s16 id) {
    s16 voice;
    s16 j;
    s16 i;
    WaitingSound *entry;
    s16 n;
    s32 volume;
    s32 pan;
    u8 vol;
    s32 now;
    s16 channel;
    SoundVoice *slot;

    channel = ANY_CHANNEL;
    if (master_volume_is_dipped) {
        master_volume_is_dipped = 0;
        sound_driver_set_volume(127);
        sound_driver_send_pending();
    }
    if (master_volume_dip_requested) {
        master_volume_dip_requested = 0;
        master_volume_is_dipped = 1;
        sound_driver_set_volume(60);
        sound_driver_send_pending();
    }
    voice = sound_voice_find_by_object(id);
    if (voice != -1) {
        if (id == SOUND_OF_PLAYER || IS_VEHICLE(id))
            vol = object_sound_volume(&player);
        else if (sound_voices[voice].sound == SOUND_OBJECT_APPEARS)
            vol = FULL_VOLUME;
        else
            vol = object_sound_volume(&level_objects.list[id]);
        j = sound_voices[voice].pan;
        if (sound_voices[voice].volume == 0) {
            sound_voices[voice].volume = vol;
            if (button_config.stereo)
                sound_note_on(0, 0, sound_table[sound_voices[voice].sound].holds,
                              sound_table[sound_voices[voice].sound].key, voice,
                              sound_volume * vol * sound_table[sound_voices[voice].sound].volume >> 14, j);
            else
                sound_note_on(0, 0, sound_table[sound_voices[voice].sound].holds,
                              sound_table[sound_voices[voice].sound].key, voice,
                              sound_volume * vol * sound_table[sound_voices[voice].sound].volume >> 14, MIDDLE);
        }
    }
    if (id == sound_sequence1_object && sound_sequence1_on) {
        j = object_sound_pan(&level_objects.list[id]);
        vol = object_sound_volume(&level_objects.list[id]);
        if (vol > 10) {
            /* This has no effect. The entry behind the last waiting sound is unused. */
            waiting_sounds[waiting_sound_count].volume = vol;
            waiting_sounds[waiting_sound_count].pan = j;
            waiting_sounds[waiting_sound_count].due_frame = level_frame_count + 10;
        } else {
            DRIVER_SEND(DRIVER_SEQUENCE_STOP, 1, 0, 0, 0);
            sound_sequence1_on = 0;
        }
    }
    if (player.scale && id == small_form_object_id)
        id = SOUND_OF_PLAYER;
    if (id == vehicle_object_id)
        id = SOUND_OF_PLAYER;
    j = sound_waiting_find(id);
    if (j != -1) {
        if (id == SOUND_OF_PLAYER || IS_VEHICLE(id)) {
            vol = object_sound_volume(&player);
        } else {
            if (waiting_sounds[j].sound == SOUND_OBJECT_APPEARS || waiting_sounds[j].sound == SOUND_SEAL_1
                || waiting_sounds[j].sound == SOUND_SEAL_2 || waiting_sounds[j].sound == SOUND_ROCK_BREAKS)
                vol = FULL_VOLUME;
            else
                vol = object_sound_volume(&level_objects.list[id]);
            if (waiting_sounds[j].sound == 201 || waiting_sounds[j].sound == SOUND_MR_SAX_HIT
                || waiting_sounds[j].sound == SOUND_MR_SAX_BLOWS
                || waiting_sounds[j].sound == SOUND_NOTE_BOMB_BURSTS
                || waiting_sounds[j].sound == SOUND_NOTE_BOMB_LANDS)
                vol = FULL_VOLUME;
        }
        waiting_sounds[j].volume = vol;
        entry = &waiting_sounds[j];
        now = level_frame_count;
        if (entry->due_frame == now) {
            if (button_config.stereo) {
                volume = sound_volume * vol * entry->base_volume >> 14;
                pan = entry->pan;
                voice = sound_note_on(sound_start_values[entry->sound], entry->note_end, entry->holds, entry->key,
                                      channel, sound_volume * vol * entry->base_volume >> 14, pan);
            } else {
                voice = sound_note_on(sound_start_values[entry->sound], entry->note_end, entry->holds, entry->key,
                                      channel, sound_volume * vol * entry->base_volume >> 14, MIDDLE);
            }
            if (voice != -1) {
                sound_voice_release_object(id);
                sound_voices[voice].object_id = id;
                sound_voices[voice].volume = vol;
                sound_voices[voice].pan = waiting_sounds[j].pan;
                sound_voices[voice].sound = waiting_sounds[j].sound;
            }
            if (waiting_sounds[j].has_follow_up) {
                waiting_sounds[j].due_frame = sound_follow_up_delays[waiting_sounds[j].sound] + now;
                waiting_sounds[j].sound = sound_follow_ups[waiting_sounds[j].sound];
                waiting_sounds[j].note_end = sound_table[waiting_sounds[j].sound].note_end;
                waiting_sounds[j].holds = sound_table[waiting_sounds[j].sound].holds;
                waiting_sounds[j].key = sound_table[waiting_sounds[j].sound].key;
                waiting_sounds[j].base_volume = sound_table[waiting_sounds[j].sound].volume;
                waiting_sounds[j].has_follow_up = 0;
            } else {
                for (i = j; i < waiting_sound_count; i++) {
                    WAITING_SOUND_MOVE_UP(i)
                }
                if (waiting_sound_count > 0)
                    waiting_sound_count--;
            }
        }
    }
    voice = sound_voice_find_by_object(id);
    if (voice != -1) {
        if (id == SOUND_OF_PLAYER || IS_VEHICLE(id))
            vol = object_sound_volume(&player);
        else if (sound_voices[voice].sound == SOUND_OBJECT_APPEARS)
            vol = FULL_VOLUME;
        else
            vol = object_sound_volume(&level_objects.list[id]);
        slot = &sound_voices[voice];
        slot->volume = vol;
        /* identical branches again */
        if (button_config.stereo) {
            if (vol < VOLUME_TO_STOP) {
                sound_note_off(voice, (n = sound_table[sound_voices[voice].sound].holds),
                               sound_table[sound_voices[voice].sound].key);
                sound_voices[voice].object_id = SOUND_OF_NOBODY;
                sound_voices[voice].sound = NO_SOUND;
            }
        } else {
            if (vol < VOLUME_TO_STOP) {
                sound_note_off(voice, (n = sound_table[sound_voices[voice].sound].holds),
                               sound_table[sound_voices[voice].sound].key);
                sound_voices[voice].object_id = SOUND_OF_NOBODY;
                sound_voices[voice].sound = NO_SOUND;
            }
        }
    }
}

/* The new pan only reaches delayed sounds. The driver gets no message, so a note that is already playing stays where it
   started. */
void object_update_sound_pan(s16 id) {
    s16 voice;
    s16 entry;
    u8 pan;

    if (player.scale && id == small_form_object_id)
        id = SOUND_OF_PLAYER;
    voice = sound_voice_find_by_object(id);
    if (voice != -1) {
        if (id == SOUND_OF_PLAYER)
            pan = object_sound_pan(&player);
        else
            pan = object_sound_pan(&level_objects.list[id]);
        sound_voices[voice].pan = pan;
    } else {
        if (id == SOUND_OF_PLAYER)
            pan = object_sound_pan(&player);
        else
            pan = object_sound_pan(&level_objects.list[id]);
        entry = sound_waiting_find(id);
        if (entry != -1)
            waiting_sounds[entry].pan = pan;
    }
}

/* Never called. */
void sound_stub_10(void) {
}

/* Never called. */
void sound_stub_11(void) {
}

/* Called once per frame. Of the sounds whose object is inactive or gone, only the ten listed below are stopped. The
   object's last sound is cleared with them, so that it can start again. The loop runs one entry past the end of
   sound_voices. */
void sound_stop_inactive_objects(void) {
    s16 *voice_sound;
    s16 *voice_object;
    s16 i;
    s16 entry;
    s16 value;

    if (sound_sequence1_on && !(level_objects.list[sound_sequence1_object].flags & OBJ_ACTIVE)) {
        DRIVER_SEND(DRIVER_SEQUENCE_STOP, 1, 0, 0, 0);
        sound_sequence1_on = 0;
    }
    voice_sound = &sound_voices[0].sound;
    voice_object = &sound_voices[0].object_id;
    for (i = 0; i <= 32; i++, voice_sound += sizeof(SoundVoice) / sizeof(s16),
                              voice_object += sizeof(SoundVoice) / sizeof(s16)) {
        value = *voice_object;
        if (value < 0 || level_objects.list[value].flags & OBJ_ACTIVE) {
            if (value != SOUND_OF_NOBODY)
                continue;
            if (*voice_sound == NO_SOUND)
                continue;
        }
        value = *voice_sound;
        if (value == SOUND_INSECT || value == 201 || value == 128 || value == SOUND_LIGHTNING_SENT || value == 99
            || value == SOUND_SPARK_SHOT || value == 48 || value == SOUND_MR_STONE_FIRES || value == SOUND_SPACE_POT
            || value == SOUND_SAUCER_FLIES) {
            sound_note_off(i, sound_table[*voice_sound].holds, sound_table[*voice_sound].key);
            value = *voice_object;
            for (entry = 0; entry != 30; entry++)
                if (last_sound_objects[entry] == value)
                    break;
            if (entry <= 29)
                last_sounds[entry] = NO_SOUND;
            *voice_object = SOUND_OF_NOBODY;
            *voice_sound = NO_SOUND;
        }
    }
}

/* Never called. */
void sound_stub_12(void) {
}

/* text_pairs_run calls this without a pause, and then it only mutes the held sounds. A seek without a position pauses
   the CD. */
void sound_pause(void) {
    struct {
        s32 type;
        s32 position;
    } seek;

    sound_mute_held();
    if (sound_sequence1_on && game_paused)
        DRIVER_SEND(DRIVER_SEQUENCE_PAUSE, 1, 0, 0, 0);
    if (sound_sequence0_on && game_paused)
        DRIVER_SEND(DRIVER_SEQUENCE_PAUSE, 0, 0, 0, 0);
    if (game_paused) {
        seek.type = CD_POSITION_UNCHANGED;
        cd_command_seek((void *)&seek);
        music_is_paused = 1;
        DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, CHANNEL_RESERVED_2, KEY_OF_FLASH, 0);
    }
}

/* The held sounds come back in object_update_sound. */
void sound_resume(void) {
    if (sound_sequence1_on)
        DRIVER_SEND(DRIVER_SEQUENCE_RESUME, 1, 0, 0, 0);
    if (sound_sequence0_on)
        DRIVER_SEND(DRIVER_SEQUENCE_RESUME, 0, 0, 0, 0);
    if (music_is_paused) {
        track_play_request.start_mode = CD_POSITION_UNCHANGED;
        track_play_request.end_mode = CD_POSITION_UNCHANGED;
        track_play_request.repeat = CD_REPEAT_UNCHANGED;
        cd_command_play(&track_play_request);
        music_is_paused = 0;
    }
}

/* Returns the channel, or -1 if ANY_CHANNEL finds none free. With holds set, the channel stays taken until
   sound_note_off. start and end are ignored. */
s16 sound_note_on(s32 start, s32 end, s16 holds, s16 key, s16 channel, s16 volume, s16 pan) {
    s32 tries;

    if (channel == ANY_CHANNEL) {
        tries = 1;
        do {
            sound_last_channel++;
            if (sound_last_channel > 30)
                sound_last_channel = 1;
            tries++;
            if (tries > 30)
                return -1;
        } while (sound_channel_held[sound_last_channel] == 1 || sound_last_channel == CHANNEL_RESERVED_1
                 || sound_last_channel == CHANNEL_RESERVED_2);
        DRIVER_SEND(DRIVER_MIDI, MIDI_CONTROL, sound_last_channel, MIDI_CONTROL_PAN, pan);
        DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_ON, sound_last_channel, key, volume);
        if (holds == 1)
            sound_channel_held[sound_last_channel] = 1;
        return sound_last_channel;
    }
    DRIVER_SEND(DRIVER_MIDI, MIDI_CONTROL, channel, MIDI_CONTROL_PAN, pan);
    DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_ON, channel, key, volume);
    if (holds == 1)
        sound_channel_held[channel] = 1;
    return channel;
}

/* Repeats the message until the driver accepts it. holds is ignored. */
s32 sound_note_off(s16 channel, s16 holds, s16 key) {
    s32 result;

    if ((s8)DRIVER_SEND(DRIVER_MIDI, MIDI_NOTE_OFF, (u8)channel, key, 0) >= 0) {
        sound_channel_held[channel] = 0;
        result = 0;
    } else {
        result = sound_note_off(channel, holds, key);
    }
    return result;
}
