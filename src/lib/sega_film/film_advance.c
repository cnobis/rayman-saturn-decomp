/* Each call of film_advance handles at most one sound entry and one frame, and only if the entry is completely loaded.

   A decoded frame is held back until the clock reaches its time. If the clock has passed a frame altogether and the
   next entry is a key frame, the late one is skipped, which is how the picture keeps up with the sound. */
#include "common.h"
#include "lib/sega_dma.h"
#include "lib/sega_film.h"

#define SET_SOUND_COPY_PART(NUMBER, TARGET, SOURCE, BYTES) \
    { \
        state->sound_copy_parts[NUMBER].target = TARGET; \
        state->sound_copy_parts[NUMBER].source = SOURCE; \
        state->sound_copy_parts[NUMBER].count = (BYTES) >> 2; \
    }

/* Converts a file offset to an address in the buffer. The header area in front of the ring is a whole number of
   sectors, so it can also contain the start of the data. Those offsets map to addresses below ring_start. */
static __inline__ u32 film_address_in_ring(FilmState *state, u32 offset) {
    if (offset < state->ring_size)
        return state->ring_start + (offset - state->header_area_size);
    else {
        u32 start = state->ring_start;
        s32 distance = offset - state->header_area_size;

        if (distance >= 0)
            return start + (u32)distance % state->ring_size;
        else
            return start - (state->header_area_size - offset) % state->ring_size;
    }
}

void film_offer_decoded(FilmState *state, s32 now) {
    if (state->longest_delay < now - state->decoded_time) {
        state->longest_delay = now - state->decoded_time;
        state->longest_delay_frame = state->frame_count - 1;
    }
    state->shown_end_time = state->decoded_time + state->decoded_duration;
    state->shown_is_key = state->decoded_is_key;
    state->frame_ready = 1;
    state->frame_waiting = 0;
}

/* Decodes one frame regardless of its time. film_read_header is called again here, which sets the film back to
   FILM_HEADER_READ. */
void film_decode_entry(Film *film, s32 index) {
    FilmWork *work = film->work;
    FilmSetup *setup = &work->setup;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 error_before = film_error_code;
    u32 offset;
    u32 address;
    u32 size;
    s32 time;
    s32 is_key;
    s32 error;

    if (film_read_header(film)) {
        if (error_before == film_error_code)
            film_report_error(FILM_ERROR_ENTRY_NOT_LOADED);
        return;
    }
    offset = state->header_size + header->entries[index].offset;
    address = film_address_in_ring(state, offset);
    size = header->entries[index].size;
    time = header->entries[index].time;
    if (time == ENTRY_IS_SOUND) {
        film_report_error(FILM_ERROR_ENTRY_IS_SOUND);
        return;
    }
    is_key = IS_KEY_FRAME(time);
    if (offset + size > state->written_bytes) {
        film_report_error(FILM_ERROR_ENTRY_NOT_LOADED);
        return;
    }
    film_ring_join_ends(film, address, size);
    error = film_decode_cinepak((u8 *)address, setup->frame_target, setup->frame_pitch, (u8 *)work->block_colors,
                                header->color_depth, state->color_depth, work->code_tables, header->transparent_color,
                                state->transparency_limit);
    if (error)
        film_report_error(error);
    state->shown_is_key = is_key;
    state->frame_ready = 1;
}

/* Never called. Meant to decode a delta frame by starting from the last key frame before it. The search for that key
   frame is broken: it tests the same entry on every iteration, so it either stops at once or runs past entry 0. */
INCLUDE_ASM(cpk, film_decode_up_to_entry);

/* Returns -1 if the entry is not loaded yet, a copy is still running or the sound ring is full.

   In a stereo entry the first half goes to the second ring and the second half to the first. Each half is split again
   when it wraps around in the ring, so the DMA gets one, two or four parts. film_sound_copy_step starts them in
   descending order. */
s32 film_load_sound(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    u32 first;
    u32 second;
    u32 to_end;
    u32 free;
    u32 offset;
    u32 address;
    s32 size;
    s32 channel_bytes;
    s32 rest;

    offset = state->header_size + header->entries[state->entry_index].offset;
    address = film_address_in_ring(state, offset);
    size = header->entries[state->entry_index].size;
    if (offset + size > state->written_bytes) {
        state->missing_data_count++;
        return -1;
    }
    if (state->has_sound) {
        if ((state->sound_copy_mode == FILM_COPY_BY_CPU_DMA && film_sound_dma_busy)
            || (state->sound_copy_mode == FILM_COPY_BY_SCU_DMA && film_sound_scu_dma_busy)) {
            state->wait_count++;
            return -1;
        }
        switch (header->sound_channels) {
        case 1:
            channel_bytes = size;
            break;
        case 2:
            channel_bytes = size >> 1;
            break;
        }
        film_sound_room(film, &first, &second, &to_end, &free);
        if (free < channel_bytes) {
            state->wait_count++;
            return -1;
        }
        if (free > state->sound_ring_size)
            state->sound_underrun_count++;
        film_ring_join_ends(film, address, size);
        if (state->sound_copy_mode == FILM_COPY_BY_CPU_DMA) {
            if (channel_bytes <= to_end) {
                if (header->sound_channels == 1) {
                    state->sound_copy_index = 0;
                    SET_SOUND_COPY_PART(0, first, address, channel_bytes);
                } else {
                    state->sound_copy_index = 1;
                    SET_SOUND_COPY_PART(1, second, address, channel_bytes);
                    SET_SOUND_COPY_PART(0, first, address + channel_bytes, channel_bytes);
                }
            } else {
                if (header->sound_channels == 1) {
                    state->sound_copy_index = 1;
                    SET_SOUND_COPY_PART(1, first, address, to_end);
                } else {
                    state->sound_copy_index = 3;
                    SET_SOUND_COPY_PART(3, second, address, to_end);
                    SET_SOUND_COPY_PART(2, first, address + channel_bytes, to_end);
                }
                rest = channel_bytes - to_end;
                address += to_end;
                first = work->setup.sound_ring_address;
                second = WHOLE_HALFWORDS(state->sound_ring_size) + first;
                if (header->sound_channels == 1) {
                    SET_SOUND_COPY_PART(0, first, address, rest);
                } else {
                    SET_SOUND_COPY_PART(1, second, address, rest);
                    SET_SOUND_COPY_PART(0, first, address + channel_bytes, rest);
                }
            }
            state->sound_copy_bytes = channel_bytes;
            state->bytes_to_consume = size;
            state->sound_copy_busy = 1;
            film_sound_dma_busy = 1;
            cpu_dma_copy_start(state->sound_copy_parts[state->sound_copy_index].target,
                                 state->sound_copy_parts[state->sound_copy_index].source,
                                 state->sound_copy_parts[state->sound_copy_index].count);
            return 0;
        }
        if (channel_bytes <= to_end) {
            if (header->sound_channels == 1)
                film_sound_copy_loop(state, work, header, first, address, channel_bytes);
            else {
                film_sound_copy_loop(state, work, header, second, address, channel_bytes);
                film_sound_copy_loop(state, work, header, first, address + channel_bytes, channel_bytes);
            }
            film_sound_note_written(film, channel_bytes);
        } else {
            if (header->sound_channels == 1)
                film_sound_copy_loop(state, work, header, first, address, to_end);
            else {
                film_sound_copy_loop(state, work, header, second, address, to_end);
                film_sound_copy_loop(state, work, header, first, address + channel_bytes, to_end);
            }
            film_sound_note_written(film, to_end);
            rest = channel_bytes - to_end;
            address += to_end;
            film_sound_room(film, &first, &second, &to_end, &free);
            if (header->sound_channels == 1)
                film_sound_copy_loop(state, work, header, first, address, rest);
            else {
                film_sound_copy_loop(state, work, header, second, address, rest);
                film_sound_copy_loop(state, work, header, first, address + channel_bytes, rest);
            }
            film_sound_note_written(film, rest);
        }
    }
    film_ring_consume(film, size);
    return 0;
}

/* The driver keeps looping over the ring until the film is stopped. 1/15 second of silence after the last sample keeps
   it from replaying old sound. */
void film_sound_append_silence(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    u32 first;
    u32 second;
    u32 to_end;
    u32 free;
    u32 bytes_a_second;
    s32 silence;
    s32 rest;

    if (state->has_sound == 0)
        return;
    if (state->silence_appended)
        return;
    bytes_a_second = header->sample_bits == 8 ? state->sample_rate : state->sample_rate * 2;
    silence = bytes_a_second / 15 & ~3;
    film_sound_room(film, &first, &second, &to_end, &free);
    if (free < silence)
        return;
    state->silence_appended = 1;
    if (silence <= to_end) {
        if (header->sound_channels == 1)
            fill_halfwords_down((s16 *)first, 0, silence >> 1);
        else {
            fill_halfwords_down((s16 *)second, 0, silence >> 1);
            fill_halfwords_down((s16 *)first, 0, silence >> 1);
        }
    } else {
        if (header->sound_channels == 1)
            fill_halfwords_down((s16 *)first, 0, to_end >> 1);
        else {
            fill_halfwords_down((s16 *)second, 0, to_end >> 1);
            fill_halfwords_down((s16 *)first, 0, to_end >> 1);
        }
        rest = silence - to_end;
        first = work->setup.sound_ring_address;
        second = WHOLE_HALFWORDS(state->sound_ring_size) + work->setup.sound_ring_address;
        if (header->sound_channels == 1)
            fill_halfwords_down((s16 *)first, 0, rest >> 1);
        else {
            fill_halfwords_down((s16 *)second, 0, rest >> 1);
            fill_halfwords_down((s16 *)first, 0, rest >> 1);
        }
    }
}

s32 film_can_skip_frame(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    u32 i;
    u32 offset;
    u32 size;
    s32 time;
    s32 is_key;

    if (state->keep_all_frames)
        return 0;
    i = state->entry_index + 1;
    if (i >= header->entry_count)
        return 0;
    offset = state->header_size + header->entries[i].offset;
    size = header->entries[i].size;
    time = header->entries[i].time;
    is_key = IS_KEY_FRAME(time);
    if (time == ENTRY_IS_SOUND)
        return 0;
    if (is_key == 0)
        return 0;
    if (offset + size > state->written_bytes)
        return 0;
    return 1;
}

/* Returns -1 if the frame cannot be decoded yet. The previous frame must have been shown first, because all frames are
   decoded to the same address. */
s32 film_decode_next(Film *film) {
    FilmWork *work = film->work;
    FilmSetup *setup = &work->setup;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 now;
    s32 count;
    u32 offset;
    u32 address;
    u32 size;
    s32 time;
    s32 is_key;
    s32 duration;
    s32 error;

    if (state->frame_ready == 1 || state->frame_waiting) {
        state->wait_count++;
        return -1;
    }
    offset = state->header_size + header->entries[state->entry_index].offset;
    address = film_address_in_ring(state, offset);
    size = header->entries[state->entry_index].size;
    time = header->entries[state->entry_index].time;
    duration = header->entries[state->entry_index].duration;
    is_key = IS_KEY_FRAME(time);
    time &= TIME_MASK;
    if (offset + size > state->written_bytes) {
        state->missing_data_count++;
        return -1;
    }
    film_current_time(film, &now, &count);
    if (state->decode_on_time && time > now) {
        state->wait_count++;
        return -1;
    }
    if (time + duration < now && film_can_skip_frame(film)) {
        film_ring_consume_later(film, size);
        state->skipped_frame_count++;
        state->frame_count++;
        state->entry_index++;
        offset = state->header_size + header->entries[state->entry_index].offset;
        address = film_address_in_ring(state, offset);
        size = header->entries[state->entry_index].size;
        time = header->entries[state->entry_index].time;
        duration = header->entries[state->entry_index].duration;
        is_key = IS_KEY_FRAME(time);
        time &= TIME_MASK;
    }
    film_ring_join_ends(film, address, size);
    error = film_decode_cinepak((u8 *)address, setup->frame_target, setup->frame_pitch, (u8 *)work->block_colors,
                                header->color_depth, state->color_depth, work->code_tables, header->transparent_color,
                                state->transparency_limit);
    if (error)
        film_report_error(error);
    state->frame_waiting = 1;
    state->decoded_is_key = is_key;
    state->decoded_time = time;
    state->decoded_duration = duration;
    film_sound_copy_step(film);
    film_ring_consume_later(film, size);
    state->frame_count++;
    return 0;
}

/* After the last entry a film goes on until its last frame has been shown for its full duration, or without video until
   the sound has been played. With another film queued it hands over immediately. */
void film_advance(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 now;
    s32 count;

    state->step_count++;
    film_sound_copy_step(film);
    if (state->play_state < FILM_BEGUN || state->play_state > FILM_PLAYING)
        return;
    if (state->play_state == FILM_BEGUN && film_read_header(film))
        return;
    if (state->pause_at_key_frame && state->shown_is_key && state->frame_ready == 0) {
        film_pause(film);
        state->pause_at_key_frame = 0;
        return;
    }
    if (state->entry_index >= header->entry_count) {
        film_sound_copy_finish(film);
        film_sound_append_silence(film);
        if (state->frame_waiting) {
            film_current_time(film, &now, &count);
            if (state->decoded_time > (u32)now)
                state->wait_count++;
            else
                film_offer_decoded(state, now);
            return;
        }
        film_sound_copy_finish(film);
        if (film_waiting_next == 0) {
            if (state->no_frames) {
                film_sound_time(film, &now, &count);
                if (count < state->written_samples)
                    return;
            } else {
                film_current_time(film, &now, &count);
                if (now < state->shown_end_time)
                    return;
            }
        }
        if (film_waiting_next == 0 || film_continue_into_next(film, film_waiting_next))
            film_sound_stop(film);
        state->play_state = FILM_ENDED;
        film_waiting_next = 0;
        return;
    }
    if (header->entries[state->entry_index].time == ENTRY_IS_SOUND && film_load_sound(film) == 0)
        state->entry_index++;
    if (state->entry_index < header->entry_count && header->entries[state->entry_index].time != ENTRY_IS_SOUND
        && film_decode_next(film) == 0)
        state->entry_index++;
    if (state->entry_index == header->entry_count) {
        film_sound_copy_finish(film);
        film_sound_append_silence(film);
    }
    if (state->frame_waiting) {
        film_current_time(film, &now, &count);
        if (state->decoded_time > (u32)now)
            state->wait_count++;
        else
            film_offer_decoded(state, now);
    }
    if (state->play_state == FILM_HEADER_READ && state->entry_index) {
        film_sound_copy_finish(film);
        film_begin_playing(film);
    }
}
