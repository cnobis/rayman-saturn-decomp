/* The play states run from FILM_BEGUN through FILM_HEADER_READ and FILM_PLAYING to FILM_ENDED. A queued film inherits
   the sound ring of its predecessor, including the write position, so the sound continues without a gap. */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_dma.h"
#include "lib/sega_film.h"

/* Four letters at the start of a film file */
extern char film_file_tag[6];

/* tag and header_size */
#define HEADER_START_BYTES 8

FilmWork *film_get_work(Film *film) {
    return film->work;
}

FilmState *film_get_state_record(Film *film) {
    return &film->work->state;
}

FilmHeader *film_get_header_record(Film *film) {
    return film->work->header;
}

void film_begin(Film *film) {
    film->work->state.play_state = FILM_BEGUN;
}

/* Polls the sound DMA and starts the next part. When the last part is done, the sound counts as written and its data is
   released from the ring buffer. */
void film_sound_copy_step(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 target;
    s32 target_end;

    if (state->sound_copy_mode == FILM_COPY_BY_LOOP)
        return;
    if (state->sound_copy_busy == 0)
        return;
    switch (cpu_dma_copy_state()) {
    case DMA_DONE:
        break;
    case DMA_FAILED:
        film_report_error(FILM_ERROR_SOUND_DMA_FAILED);
        break;
    case DMA_RUNNING:
        return;
    }
    /* The last sample of the ring repeats the first one. */
    target = state->sound_copy_parts[state->sound_copy_index].target;
    target_end = target + state->sound_ring_size;
    if (target == work->setup.sound_ring_address || target == state->sound_ring_end) {
        if (header->sample_bits == 16)
            ((s16 *)target_end)[-1] = *(s16 *)target;
        else
            ((u8 *)target_end)[-1] = *(u8 *)target;
    }
    if (state->sound_copy_index == 0) {
        film_sound_note_written(film, state->sound_copy_bytes);
        film_ring_consume(film, state->bytes_to_consume);
        state->sound_copy_bytes = 0;
        state->bytes_to_consume = 0;
        state->sound_copy_busy = 0;
        film_sound_dma_busy = 0;
    } else {
        state->sound_copy_index--;
        cpu_dma_copy_start(state->sound_copy_parts[state->sound_copy_index].target,
                             state->sound_copy_parts[state->sound_copy_index].source,
                             state->sound_copy_parts[state->sound_copy_index].count);
    }
}

void film_sound_copy_finish(Film *film) {
    FilmState *state = &film->work->state;

    while (state->sound_copy_busy)
        film_sound_copy_step(film);
}

void film_end(Film *film) {
    FilmState *state = &film->work->state;

    film_sound_copy_finish(film);
    if (state->play_state == FILM_PLAYING)
        film_sound_stop(film);
    state->play_state = FILM_ENDED;
}

/* The driver can only start a sound at the beginning of its ring. The ring is therefore rotated until the first
   unplayed sample is at the front. The join area behind the ring buffer is the scratch memory for that. */
void film_pause(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 unplayed;
    s32 shift;
    s32 start;
    s32 write_address;
    u32 spare_bytes;

    film_sound_copy_finish(film);
    state->pause_vblank = film_vblank_count;
    if (state->has_sound) {
        film_sound_stop(film);
        state->samples_before_pause += film_sound_samples_played(film);
        unplayed = state->written_samples - state->samples_before_pause;
        start = work->setup.sound_ring_address;
        write_address = state->sound_write_address;
        shift = write_address - (header->sample_bits == 8 ? unplayed : unplayed * 2);
        /* The added 256 rings keep the dividend positive. */
        shift = (shift - start + (state->sound_ring_size << 8)) % state->sound_ring_size;
        spare_bytes = state->join_area_size & ~3;
        if (header->sound_channels == 1)
            film_sound_rotate_ring(state->ring_end, spare_bytes, work->setup.sound_ring_address,
                                   state->sound_ring_size, shift);
        else {
            film_sound_rotate_ring(state->ring_end, spare_bytes, work->setup.sound_ring_address,
                                   state->sound_ring_size, shift);
            film_sound_rotate_ring(state->ring_end, spare_bytes, state->sound_ring_end, state->sound_ring_size, shift);
        }
        state->sound_write_address -= (shift >> 1) * 2;
        if (state->sound_write_address < (u32)work->setup.sound_ring_address)
            state->sound_write_address += WHOLE_HALFWORDS(state->sound_ring_size);
    }
    state->play_state = FILM_PAUSED;
}

/* Masks interrupts, recomputes the timer rate, restarts the sound and advances start_vblank by the length of the
   pause. */
INCLUDE_ASM(cpk, film_resume);

void film_pause_or_resume(Film *film, s32 command) {
    FilmState *state = &film->work->state;

    switch (state->play_state) {
    case FILM_PLAYING:
        if (command == FILM_COMMAND_PAUSE)
            film_pause(film);
        else if (command == FILM_COMMAND_PAUSE_AT_KEY_FRAME)
            state->pause_at_key_frame = 1;
        break;
    case FILM_PAUSED:
        if (command == FILM_COMMAND_RESUME)
            film_resume(film);
        break;
    default:
        film_report_error(FILM_ERROR_NOT_PLAYING);
        break;
    }
}

/* The decoder indexes these tables with signed bytes, so the pointers are to the middle of each row. A code has four
   pixels. */
void film_point_code_tables(Film *film, s32 depth) {
    FilmWork *work = film->work;
    s32 shift;
    u32 i;

    work->code_tables[0] = &work->code_table_entries[0][128];
    work->code_tables[1] = &work->code_table_entries[1][128];
    work->code_tables[2] = &work->code_table_entries[2][128];
    work->code_tables[3] = &work->code_table_entries[3][128];
    shift = depth == 24 ? 2 : 1;
    for (i = 0; i < 256; i++) {
        work->code_tables[0][(s8)i] = &work->block_colors[i << shift];
        work->code_tables[1][(s8)i] = &work->block_colors[(i + 256) << shift];
        work->code_tables[2][(s8)i] = &work->block_colors[(i + 512) << shift];
        work->code_tables[3][(s8)i] = &work->block_colors[(i + 768) << shift];
    }
}

INCLUDE_ASM(cpk, film_file_tag);

/* Returns -1 while the header is incomplete, and also on errors.

   Once the header is known, the buffer is divided into the header area, the ring and a join area no larger than the
   biggest entry needs. */
s32 film_read_header(Film *film) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 largest;
    u32 i;
    u32 fewest_samples;

    if (state->written_bytes < HEADER_START_BYTES)
        return -1;
    if (libc_strncmp((char *)work->setup.buffer_address, film_file_tag, 4)) {
        film_report_error(FILM_ERROR_NOT_A_FILM);
        return -1;
    }
    state->header_size = header->header_size;
    if (state->header_size > state->ring_size) {
        film_report_error(FILM_ERROR_HEADER_TOO_LARGE);
        return -1;
    }
    if (state->written_bytes < state->header_size)
        return -1;
    state->header_area_size = (state->header_size + SECTOR_BYTES - 1) & ~(SECTOR_BYTES - 1);
    if (header->sample_rate == 0)
        state->has_sound = 0;
    else
        state->has_sound = work->setup.sound_enabled;
    state->no_frames = header->frame_format == 0;
    state->no_sound = state->has_sound == 0;
    /* Entry 0 starts right after the header and never wraps around, so it does not count here. */
    largest = 0;
    for (i = 1; i < header->entry_count; i++) {
        if (largest < header->entries[i].size)
            largest = header->entries[i].size;
    }
    if (state->join_area_size < largest) {
        film_report_error(FILM_ERROR_ENTRY_TOO_LARGE);
        return -1;
    }
    state->join_area_size -= (state->join_area_size - largest) & ~(SECTOR_BYTES - 1);
    if (work->setup.buffer_size < state->join_area_size + state->header_area_size
        + MAX(header->entries[0].size, largest)) {
        film_report_error(FILM_ERROR_HEADER_TOO_LARGE);
        return -1;
    }
    state->ring_size = work->setup.buffer_size - (state->join_area_size + state->header_area_size);
    state->ring_start = work->setup.buffer_address + state->header_area_size;
    state->ring_end = state->ring_start + state->ring_size;
    if (state->color_depth == 0) {
        state->color_depth = header->color_depth;
        film_point_code_tables(film, state->color_depth);
    }
    state->sample_rate = (u32)header->sample_rate >> 16;
    if (state->has_sound) {
        fewest_samples = state->sample_rate * 750 / 1000;
        if (work->setup.sound_ring_samples < fewest_samples) {
            film_report_error(FILM_ERROR_SOUND_RING_TOO_SHORT);
            return -1;
        }
        if (work->setup.sound_ring_samples & (SOUND_BLOCK_SAMPLES - 1)) {
            film_report_error(FILM_ERROR_SOUND_RING_SIZE);
            return -1;
        }
        if (work->setup.sound_ring_samples / SOUND_BLOCK_SAMPLES < 2
            || work->setup.sound_ring_samples / SOUND_BLOCK_SAMPLES > 16) {
            film_report_error(FILM_ERROR_SOUND_RING_SIZE);
            return -1;
        }
    }
    state->sound_ring_size = header->sample_bits == 8 ? work->setup.sound_ring_samples
                                                      : work->setup.sound_ring_samples * 2;
    state->sound_ring_end = WHOLE_HALFWORDS(state->sound_ring_size) + work->setup.sound_ring_address;
    state->consumed_bytes += state->header_size;
    state->read_address += state->header_size;
    state->play_state = FILM_HEADER_READ;
    return 0;
}

/* Does nothing until FilmSetup.bytes_before_start is reached. Then, with interrupts masked, it derives the timer rate
   from the TV standard and the CPU clock, starts the sound and records the vblank count. */
INCLUDE_ASM(cpk, film_begin_playing);

/* Never called. */
void film_set_decode_on_time(Film *film, s32 on) {
    FilmState *state = &film->work->state;

    if (on == 1)
        state->decode_on_time = 1;
    else
        state->decode_on_time = 0;
}

void film_apply_color_depth(Film *film, s32 depth) {
    FilmState *state = &film->work->state;

    state->color_depth = depth;
    film_point_code_tables(film, depth);
}

/* -1 stands for the values in setup. */
void film_apply_sound_pan(Film *film, s32 pan) {
    FilmWork *work = film->work;

    work->setup.sound_pan = pan;
    if (work->state.play_state == FILM_PLAYING)
        film_sound_update_controls(film, -1, -1);
}

void film_apply_volume(Film *film, s32 volume) {
    FilmWork *work = film->work;

    work->setup.sound_volume = volume;
    if (work->state.play_state == FILM_PLAYING)
        film_sound_update_controls(film, -1, -1);
}

void film_apply_transparency_limit(Film *film, s32 limit) {
    film->work->state.transparency_limit = limit;
}

/* Never called. */
void film_set_keep_all_frames(Film *film, s32 on) {
    film->work->state.keep_all_frames = on;
}

/* Returns 0 on success. Both films must have the same sound format, sound ring and time rate. */
s32 film_continue_into_next(Film *film, Film *next) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    FilmWork *next_work = next->work;
    FilmState *next_state = &next_work->state;
    FilmHeader *next_header = next_work->header;

    if (next_work->state.play_state) {
        film_report_error(FILM_ERROR_NEXT_HAS_BEGUN);
        return -1;
    }
    film_begin(next);
    if (film_read_header(next))
        return -1;
    if (next_state->has_sound == 0)
        return -1;
    if (work->setup.sound_slot != next_work->setup.sound_slot
        || work->setup.sound_ring_address != next_work->setup.sound_ring_address
        || work->setup.sound_ring_samples != next_work->setup.sound_ring_samples
        || header->sound_channels != next_header->sound_channels || header->sample_bits != next_header->sample_bits
        || state->sample_rate != next_state->sample_rate) {
        film_report_error(FILM_ERROR_NEXT_SOUND_DIFFERS);
        return -1;
    }
    if (header->time_rate != next_header->time_rate) {
        film_report_error(FILM_ERROR_NEXT_TIME_RATE_DIFFERS);
        return -1;
    }
    next_work->setup.sound_pan = work->setup.sound_pan;
    next_work->setup.sound_volume = work->setup.sound_volume;
    next_state->sound_write_address = state->sound_write_address;
    next_state->written_samples = state->written_samples;
    next_state->samples_before_pause = state->samples_before_pause;
    next_state->start_sample = next_state->written_samples;
    next_state->start_vblank = film_vblank_count;
    next_state->sound_block_count = state->sound_block_count;
    next_state->block_start_count = state->block_start_count;
    next_state->timer_rate = state->timer_rate;
    next_state->play_state = FILM_PLAYING;
    return 0;
}

void film_next_set(Film *film) {
    film_waiting_next = film;
}

Film *film_next_get(void) {
    return film_waiting_next;
}

s32 film_next_state(void) {
    FilmWork *work;
    FilmState *state;
    FilmHeader *header;

    if (film_waiting_next == 0)
        return FILM_NEXT_MISSING;
    work = film_waiting_next->work;
    state = &work->state;
    header = work->header;
    if (state->written_bytes < HEADER_START_BYTES)
        return FILM_NEXT_LOADING;
    state->header_size = header->header_size;
    if (state->header_size > state->ring_size)
        return FILM_NEXT_HEADER_TOO_LARGE;
    if (state->written_bytes < state->header_size)
        return FILM_NEXT_LOADING;
    if (state->written_bytes >= state->header_size + header->entries[0].size)
        return FILM_NEXT_READY;
    return FILM_NEXT_LOADING;
}

void film_next_start(Film *film) {
    if (film)
        film_end(film);
    film_begin(film_waiting_next);
    film_waiting_next = 0;
}

Film *film_by_number(s32 number) {
    if (films_in_use & film_number_bits[number])
        return &film_handles[number];
    return 0;
}
