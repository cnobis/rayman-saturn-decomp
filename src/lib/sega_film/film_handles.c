/* Startup, errors and the 32 film handles. A handle points to a work area that the caller allocated.

   film_library_text records whether the library is running. It holds a copy of one of two strings, and film_create
   compares it with strcmp. */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_film.h"

typedef struct {
    char characters[27];
} LibraryText;

extern LibraryText film_library_text;
extern LibraryText film_text_running;
extern LibraryText film_text_closed;

/* Four letters each */
extern s32 film_state_tag;
extern s32 film_counts_tag;

extern void (*film_error_callback)(); /* 0 for none */
extern s32 film_error_argument;

void film_error_clear(void) {
    film_error_code = 0;
    film_error_callback = 0;
    film_error_argument = 0;
}

void film_report_error(s32 error) {
    film_error_code = error;
    if (film_error_callback)
        film_error_callback(film_error_argument, error);
}

s32 film_error_get(void) {
    return film_error_code;
}

void film_error_set_callback(void (*routine)(), s32 argument) {
    film_error_callback = routine;
    film_error_argument = argument;
}

void film_init_nothing(void) {
}

/* The SCU mode is stored even though it is an error. */
void film_apply_sound_copy_mode(Film *film, s32 mode) {
    FilmState *state = &film->work->state;

    if (mode == FILM_COPY_BY_SCU_DMA)
        film_report_error(FILM_ERROR_MODE_NOT_SUPPORTED);
    state->sound_copy_mode = mode;
}

INCLUDE_ASM(cpk, film_text_running);

void film_work_init(void) {
    films_in_use = 0;
    film_vblank_count = 0;
    film_waiting_next = 0;
    film_sound_dma_busy = 0;
    film_sound_scu_dma_busy = 0;
    film_timer_init();
    film_build_clamp_tables();
    film_init_nothing();
    film_error_clear();
    film_library_text = film_text_running;
}

INCLUDE_ASM(cpk, film_text_closed);

void film_destroy_all(void) {
    u32 i;

    for (i = 0; i < FILM_MAX; i++) {
        if (films_in_use & film_number_bits[i])
            film_release(&film_handles[i]);
    }
    films_in_use = 0;
    film_library_text = film_text_closed;
}

/* Runs with interrupts masked and does nothing if the library is closed. Counts the vblank, reads the timer often
   enough that no wraparound is missed, and calls film_sound_poll. */
INCLUDE_ASM(cpk, film_vblank_tick);

INCLUDE_ASM(cpk, film_state_tag);

/* size is not checked. The join area starts out as 22 sectors plus whatever the buffer has beyond a whole sector.
   film_read_header shrinks it once the largest entry is known. */
Film *film_create(FilmWork *memory, s32 size, FilmSetup *setup) {
    FilmWork *work = memory; /* affects code generation */
    FilmState *state = &work->state;
    Film *film;
    u32 i;

    if (libc_strcmp(film_library_text.characters, film_text_running.characters)) {
        film_report_error(FILM_ERROR_LIBRARY_NOT_STARTED);
        return 0;
    }
    for (i = 0; i < FILM_MAX && (films_in_use & film_number_bits[i]); i++)
        ;
    if (i == FILM_MAX) {
        film_report_error(FILM_ERROR_NO_FREE_HANDLE);
        return 0;
    }
    work->setup = *setup;
    work->header = (FilmHeader *)setup->buffer_address;
    state->tag = film_state_tag;
    state->counts_tag = film_counts_tag;
    state->play_state = FILM_CREATED;
    state->written_bytes = 0;
    state->consumed_bytes = 0;
    state->write_address = setup->buffer_address;
    state->read_address = setup->buffer_address;
    state->join_area_size = (setup->buffer_size & (SECTOR_BYTES - 1)) + 22 * SECTOR_BYTES;
    if (setup->buffer_size <= state->join_area_size + SECTOR_BYTES) {
        film_report_error(FILM_ERROR_BUFFER_TOO_SMALL);
        return 0;
    }
    state->ring_size = setup->buffer_size - state->join_area_size;
    state->ring_start = setup->buffer_address;
    state->ring_end = state->ring_start + state->ring_size;
    state->frame_ready = 0;
    state->entry_index = 0;
    state->frame_count = 0;
    state->skipped_frame_count = 0;
    state->sound_underrun_count = 0;
    state->step_count = 0;
    state->wait_count = 0;
    state->missing_data_count = 0;
    state->longest_delay = 0;
    state->longest_delay_frame = 0;
    state->shown_is_key = 0;
    state->decoded_is_key = 0;
    state->frame_waiting = 0;
    state->color_depth = 0;
    state->pause_at_key_frame = 0;
    state->decode_on_time = 0;
    state->shown_end_time = 0;
    state->sound_copy_mode = FILM_COPY_BY_CPU_DMA;
    state->sound_copy_busy = 0;
    state->transparency_limit = 21;
    state->sound_write_address = setup->sound_ring_address;
    state->sound_block_count = 0;
    state->silence_appended = 0;
    state->written_samples = 0;
    state->start_sample = 0;
    state->samples_before_pause = 0;
    state->keep_all_frames = 0;
    films_in_use |= film_number_bits[i];
    film = &film_handles[i];
    film->work = work;
    return film;
}

void film_release(Film *film) {
    s32 i = film - film_handles;

    if (!(films_in_use & film_number_bits[i]))
        film_report_error(FILM_ERROR_NOT_IN_USE);
    else {
        film_end(film);
        films_in_use &= ~film_number_bits[i];
        if (films_in_use == 0)
            film_vblank_count = 0;
    }
}
