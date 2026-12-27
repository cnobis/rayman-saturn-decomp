/* The public functions of the film library. Most only check their arguments and call the inner files.

   The movie player calls the ones with a prototype in lib/sega_film.h. The others are never called, and neither are the
   callbacks for films from memory: every film of the game comes from a stream (see film_stream.c).

   film_step, film_frame_is_ready and film_frame_was_shown take 0 to mean all films. */
#include "common.h"
#include "lib/sega_film.h"

s32 film_memory_preload(void);
void film_memory_set_load_size(void);
void film_memory_set_load_mode(void);

s32 film_library_init(void) {
    film_stream_loader_ready = 0;
    film_work_init();
    return 1;
}

void film_library_finish(void) {
    film_destroy_all();
}

/* The caller loads the data itself, to the address from film_get_free_space, and reports it to
   film_note_loaded_bytes. */
Film *film_create_from_memory(FilmMemory *memory) {
    FilmSetup setup;
    Film *film;

    if (memory == 0 || memory->work == 0 || memory->work_size == 0 || memory->buffer_address == 0
        || memory->buffer_size == 0 || memory->sound_ring_address == 0 || memory->sound_ring_samples == 0) {
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
        return 0;
    }
    setup.buffer_address = memory->buffer_address;
    setup.buffer_size = memory->buffer_size;
    setup.bytes_before_start = 0;
    setup.frame_target = 0;
    setup.frame_pitch = 0;
    setup.sound_enabled = 1;
    setup.sound_command_entry = 0;
    setup.sound_slot = 0;
    setup.sound_ring_address = memory->sound_ring_address;
    setup.sound_ring_samples = memory->sound_ring_samples;
    setup.sound_pan = 0;
    setup.sound_volume = 7;
    film = film_create(memory->work, memory->work_size, &setup);
    film->work->source_type = FILM_FROM_MEMORY;
    film->work->start_routine = film_begin;
    film->work->step_routine = film_advance;
    film->work->preload_routine = film_memory_preload;
    film->work->load_size_routine = film_memory_set_load_size;
    film->work->load_mode_routine = film_memory_set_load_mode;
    return film;
}

void film_destroy(Film *film) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else {
        if (film->work->source_type)
            film_report_error(FILM_ERROR_OTHER_SOURCE);
        film_release(film);
    }
}

void film_step(Film *film) {
    s32 i;

    if (film == 0) {
        for (i = 0; i < FILM_MAX; i++) {
            film = film_by_number(i);
            if (film)
                film->work->step_routine(film);
        }
    } else
        film->work->step_routine(film);
}

/* Called from the vblank interrupt. */
void film_count_vblank(void) {
    film_vblank_tick();
}

void film_start(Film *film) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film->work->start_routine(film);
}

void film_stop(Film *film) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_end(film);
}

void film_set_pause(Film *film, s32 command) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_pause_or_resume(film, command);
}

/* In time units of the header. The result stops at the end of the frame on screen when the next one is late. */
s32 film_get_time(Film *film) {
    s32 time;
    s32 count;
    s32 shown_end;

    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return 0;
    }
    film_current_time(film, &time, &count);
    shown_end = film_get_state_record(film)->shown_end_time;
    if (shown_end < time)
        time = shown_end;
    if (time < 0)
        return 0;
    return time;
}

void film_set_sound_command_entry(Film *film, u32 entry) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (entry > 7)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else
        film_get_work(film)->setup.sound_command_entry = entry;
}

void film_set_sound_slot(Film *film, u32 slot) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (slot > 7)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else
        film_get_work(film)->setup.sound_slot = slot;
}

void film_set_sound_pan(Film *film, s32 pan) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_apply_sound_pan(film, pan);
}

void film_set_volume(Film *film, s32 volume) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_apply_volume(film, volume);
}

void film_set_next(Film *film) {
    film_next_set(film);
}

/* Works for a single running film. It ends the first one it finds that is not the queued one. */
void film_switch_now(void) {
    Film *next = film_next_get();
    Film *film;
    s32 i;

    for (i = 0; i < FILM_MAX; i++) {
        film = film_by_number(i);
        if (film != next && film)
            break;
    }
    switch (film_next_state()) {
    case FILM_NEXT_READY:
    case FILM_NEXT_LOADING:
        film_next_start(film);
        break;
    case FILM_NEXT_HEADER_TOO_LARGE:
        film_report_error(FILM_ERROR_HEADER_TOO_LARGE);
        break;
    case FILM_NEXT_MISSING:
        film_report_error(FILM_ERROR_NO_NEXT_FILM);
        break;
    }
}

s32 film_get_next_state(void) {
    return film_next_state();
}

void film_set_frame_target(Film *film, s32 target, s32 pitch) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (pitch <= 0)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else {
        FilmSetup *setup = &film_get_work(film)->setup;

        setup->frame_target = target;
        setup->frame_pitch = pitch;
    }
}

void film_set_load_size(Film *film, s32 sectors) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (sectors <= 0)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else
        film->work->load_size_routine(film, sectors);
}

s32 film_get_time_rate(Film *film) {
    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return 0;
    }
    return film_get_state_record(film)->play_state > FILM_BEGUN ? film_get_header_record(film)->time_rate : 0;
}

s32 film_get_state(Film *film) {
    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return FILM_NONE;
    }
    return film_get_state_record(film)->play_state;
}

FilmHeader *film_get_header(Film *film) {
    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return 0;
    }
    return film_get_header_record(film);
}

s32 film_frame_is_ready(Film *film) {
    s32 i;

    if (film == 0) {
        for (i = 0; i < FILM_MAX; i++) {
            film = film_by_number(i);
            if (film && film_get_state_record(film)->frame_ready == 1)
                return 1;
        }
        return 0;
    }
    return film_get_state_record(film)->frame_ready;
}

void film_frame_was_shown(Film *film) {
    s32 i;

    if (film == 0) {
        for (i = 0; i < FILM_MAX; i++) {
            film = film_by_number(i);
            if (film)
                film_get_state_record(film)->frame_ready = 0;
        }
    } else
        film_get_state_record(film)->frame_ready = 0;
}

s32 film_last_error(void) {
    return film_error_get();
}

/* The callback gets this argument and the error code. */
void film_set_error_callback(void (*routine)(), s32 argument) {
    film_error_set_callback(routine, argument);
}

s32 film_get_free_space(Film *film, s32 *to_end, s32 *free) {
    s32 address;

    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return 0;
    }
    film_ring_free_space(film, &address, to_end, free);
    return address;
}

void film_note_loaded_bytes(Film *film, s32 bytes) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (bytes < 0)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else
        film_ring_note_written(film, bytes);
}

/* Returns the number of bytes loaded. */
s32 film_preload(Film *film, s32 bytes) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else if (bytes <= 0)
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
    else
        return film->work->preload_routine(film, bytes);
    return 0;
}

s32 film_memory_preload(void) {
    return 0;
}

void film_memory_set_load_size(void) {
}

/* Loads the first sector, then the rest of the header. The shift by 4 is a bug: header_size is in bytes, as
   film_read_header uses it, so most of a header longer than one sector is not preloaded. */
s32 film_preload_header(Film *film) {
    s32 bytes;
    s32 loaded;

    if (film == 0) {
        film_report_error(FILM_ERROR_NO_FILM);
        return 0;
    }
    bytes = SECTOR_BYTES;
    loaded = film->work->preload_routine(film, bytes);
    if (loaded <= 0)
        return loaded;
    bytes = (film_get_header_record(film)->header_size >> 4) - bytes;
    bytes = (bytes + SECTOR_BYTES - 1) / SECTOR_BYTES * SECTOR_BYTES;
    loaded += film->work->preload_routine(film, bytes);
    return loaded;
}

void film_set_color_depth(Film *film, s32 depth) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_apply_color_depth(film, depth);
}

void film_decode_frame(Film *film, s32 index) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_decode_entry(film, index);
}

void film_set_transparency_limit(Film *film, s32 limit) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_apply_transparency_limit(film, limit);
}

void film_set_sound_copy_mode(Film *film, s32 mode) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film_apply_sound_copy_mode(film, mode);
}

void film_set_load_mode(Film *film, s32 mode) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else
        film->work->load_mode_routine(film, mode);
}

void film_memory_set_load_mode(void) {
}
