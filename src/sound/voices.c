/* Volume settings and the lists behind play.c: voices, delayed sounds and the last sound of each object. Entry n of
   sound_voices is channel n of the sound driver. */
#include "common.h"
#include "level.h"
#include "object.h"
#include "pad.h"
#include "player.h"
#include "sound.h"
#include "transitions.h"

/* never read */
extern s16 ting_note_rows[8][8];
extern s16 D_060BC1E0;
extern s16 D_060BC2D0;

/* assembly */
void sound_driver_set_stereo();

/* Empty. Only sound_stub_king is called, when the player touches the king. */
void sound_stub_1(void) {
}

void sound_stub_2(void) {
}

void sound_stub_king(void) {
}

void sound_stub_3(void) {
}

void sound_stub_4(void) {
}

void sound_stub_5(void) {
}

void sound_stub_6(void) {
}

void sound_stub_7(void) {
}

void sound_set_volume(s16 volume) {
    sound_volume = volume;
}

void sound_set_stereo(void) {
    sound_driver_set_stereo(1);
}

void sound_set_mono(void) {
    sound_driver_set_stereo(0);
}

INCLUDE_ASM(main, sound_command_first_text);

/* Stops the held sounds, and sequence 1 as well unless keep_sequence_once is set. All other notes end on their own. */
void sound_stop_all(void) {
    s32 channel;

    for (channel = 1; channel <= 32; ++channel) {
        if (sound_channel_held[channel] == 1) {
            SoundRow *sound = &sound_table[sound_voices[channel].sound];

            sound_note_off(channel, sound->holds, sound->key);
        }
    }

    for (channel = 0; channel < 32; ++channel) {
        sound_voices[channel].object_id = SOUND_OF_NOBODY;
        sound_voices[channel].sound = NO_SOUND;
    }
    sound_last_channel = 0;
    if (sound_sequence1_on && !keep_sequence_once) {
        DRIVER_SEND(DRIVER_SEQUENCE_STOP, 1, 0, 0, 0);
        sound_sequence1_on = 0;
    }
    keep_sequence_once = 0;
}

/* Plays every held note again at volume 0. object_update_sound finds the 0 in the voice and restores the volume. */
void sound_mute_held(void) {
    s16 channel;

    for (channel = 1; channel <= 32; ++channel) {
        if (sound_channel_held[channel] == 1) {
            SoundVoice *voice = &sound_voices[channel];
            SoundRow *sound = &sound_table[voice->sound];

            sound_note_on(0, 0, sound->holds, sound->key, channel, 0, 0);
            voice->volume = 0;
        }
    }
}

/* Never called. */
void sound_stop_six(void) {
    s16 i;
    s16 sound;

    for (i = 0; i < 32; i++) {
        sound = sound_voices[i].sound;
        if (sound == SOUND_HELICOPTER || sound == SOUND_PLAYER_RUNS || sound == SOUND_FIST_WOUND_UP || sound == 128
            || sound == SOUND_LIGHTNING_SENT || sound == SOUND_INSECT)
            sound_note_off(i, sound_table[sound_voices[i].sound].holds, sound_table[sound_voices[i].sound].key);
    }
}

/* From 0 on the left to 127 on the right, over a range that extends 96 pixels past both edges of the screen */
s16 object_sound_pan(Object *o) {
    s16 middle = o->screen_x + o->offset_x;
    s16 pan = 0;

    if (middle >= -96) {
        if (middle > 320 + 96)
            pan = 127;
        else
            pan = (u32)(middle + 96) >> 2;
    }
    if (pan > 127)
        pan = 127;
    return pan;
}

/* The volume falls by 1 for every 8 pixels (x plus y) from a point 40 pixels above the player's feet. It is rounded
   down to a multiple of 8. */
u8 object_sound_volume(Object *o) {
    s16 x, y, w, h;
    s16 dx, dy, volume;
    s32 signed_dx, signed_dy;

    object_frame_box(o, &x, &y, &w, &h);
    signed_dx = x + (w >> 1) - (player.x + player.offset_x);
    dx = ABS(signed_dx);
    signed_dy = y + (h >> 1) - (player.y + player.offset_y - 40);
    dy = ABS(signed_dy);
    volume = 127 - ((dx + dy) >> 3);
    if (volume < 0)
        volume = 0;
    return volume & 120;
}

void sound_apply_volume_setting(s16 setting) {
    s16 volume = setting;

    if (volume != 0) {
        volume += 3;
        if (volume > 15)
            volume = 15;
    }
    sound_set_volume(volume << 3);
}

/* The sounds of the transitions depend on the music setting. They are off while it is close to 0. */
void music_apply_volume_setting(s16 volume) {
    s16 value = volume;

    if (value != 0) {
        value += 5;
        if (value > 15)
            value = 15;
    }

    if (button_config.stereo) {
        u8 gain = value * (127 * 127) / (127 * 16);

        cd_audio_set_volume(gain, gain, -127, 127);
    } else {
        u8 gain = value * (127 * 127) / (127 * 16);

        cd_audio_set_volume(gain, gain, 0, 0);
    }

    music_volume = value * 127 / 16;
    if (music_volume <= 9)
        transition_sound_volume = 0;
    else
        transition_sound_volume = 112;
}

void sound_apply_stereo_setting(s16 stereo) {
    if (stereo)
        sound_set_stereo();
    else
        sound_set_mono();
}

/* The loop ends at 30, the length of the other two lists, so the last three entries of sound_channel_held are not
   reset. */
void sound_reset(void) {
    s32 i;
    s32 none;

    for (i = 0; i < 30; i++) {
        last_sounds[i] = 0;
        last_sound_objects[i] = SOUND_OF_NOBODY;
        sound_channel_held[i] = 0;
    }
    waiting_sound_count = 0;
    D_060BC2D0 = 0;
    sound15_ask_count = 0;
    sound80_ask_count = 2;
    for (i = 0; i < 8; i++) {
        ting_note_rows[i][0] = ting_notes[i];
        /* must be assigned inside the loop to compile the same */
        none = -1;
        ting_note_rows[i][1] = none;
        ting_note_rows[i][2] = 0;
        ting_note_rows[i][3] = 0;
    }
    for (i = 0; i < 32; i++)
        sound_voices[i].object_id = SOUND_OF_NOBODY;
    master_volume_dip_requested = 0;
    master_volume_is_dipped = 0;
    sound_sequence0_on = 0;
    sound_sequence1_on = 0;
    music_is_paused = 0;
    sound_fade_count = 0;
    D_060BC1E0 = 0;
    sound_sequence1_object = SOUND_OF_NOBODY;
    keep_sequence_once = 0;
}

/* Never called. */
void sound_stop_sequences(void) {
    sound_driver_stop_sequences();
}

/* An object that is not listed gets 0. If no entry holds a 0, it gets the sound of the first entry instead. */
s16 object_last_sound(s16 id) {
    s16 i;
    s16 sound;

    for (i = 0; i != 30; i++)
        if (last_sound_objects[i] == id)
            break;
    if (i == 30) {
        do
            i--;
        while (i != -1 && last_sounds[i] != 0);
        if (i == -1)
            i = 0;
    }
    if (i == -1)
        sound = NO_SOUND;
    else
        sound = last_sounds[i];
    return sound;
}

/* This and the next three return -1 if they find nothing. */
s16 sound_waiting_find(s16 id) {
    WaitingSound *entry;
    s16 i = -1;

    if (waiting_sound_count != 0) {
        entry = waiting_sounds;
        i = 0;
        while (entry->object_id != id && i < waiting_sound_count) {
            entry++;
            i++;
        }
        if (i == waiting_sound_count)
            i = -1;
    }
    return i;
}

s16 sound_voice_find_by_object(s16 id) {
    SoundVoice *voice = sound_voices;
    s16 i = 0;

    while (voice->object_id != id && i < 32) {
        voice++;
        i++;
    }
    if (i == 32)
        i = -1;
    return i;
}

/* Never called. */
s16 sound_voice_find_by_sound(s16 sound) {
    SoundVoice *voice = sound_voices;
    s16 i = 0;

    while (voice->sound != sound && i < 32) {
        voice++;
        i++;
    }
    if (i == 32)
        i = -1;
    return i;
}

s16 sound_voice_find_by_either(s16 id, s16 sound) {
    s16 *voice_sound = &sound_voices[0].sound;
    s16 *voice_object = &sound_voices[0].object_id;
    s16 i = 0;

    while (*voice_sound != sound && *voice_object != id && i < 32) {
        i++;
        voice_sound += sizeof(SoundVoice) / sizeof(s16);
        voice_object += sizeof(SoundVoice) / sizeof(s16);
    }
    if (i == 32)
        i = -1;
    return i;
}

void sound_waiting_remove(s16 id) {
    s16 i;
    s16 found = sound_waiting_find(id);

    if (found == -1)
        return;
    for (i = found; i < waiting_sound_count; i++) {
        WAITING_SOUND_MOVE_UP(i)
    }
    if (waiting_sound_count > 0)
        waiting_sound_count--;
}

/* A sound is late if object_update_sound was not called for its object in the frame it was due. */
void sound_waiting_drop_late(void) {
    s16 i;
    s16 j;

    i = 0;
    while (i < waiting_sound_count) {
        if (waiting_sounds[i].due_frame < (u32)level_frame_count && waiting_sounds[i].due_frame != 0) {
            for (j = i; j < waiting_sound_count; j++) {
                WAITING_SOUND_MOVE_UP(j)
            }
            if (waiting_sound_count > 0)
                waiting_sound_count--;
        } else {
            i++;
        }
    }
}

/* The sound keeps playing without an owner. */
void sound_voice_release_object(s16 id) {
    SoundVoice *voice = sound_voices;
    s16 i = 0;

    while (voice->object_id != id && i < 32) {
        voice++;
        i++;
    }
    if (i != 32)
        voice->object_id = SOUND_OF_NOBODY;
}

/* Never called. */
s16 sound_waiting_has(s16 sound) {
    WaitingSound *entry;
    s16 i = 0;
    s32 count;

    count = waiting_sound_count;
    if (count != 0) {
        entry = waiting_sounds;
        for (; entry->sound != sound; entry++, i++) {
            if (i >= count)
                break;
        }
        i = i != waiting_sound_count;
    }
    return i;
}

/* Never called. */
void sound_stub_8(void) {
}

/* Never called. */
void sound_stub_9(void) {
}
