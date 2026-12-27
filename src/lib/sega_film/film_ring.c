/* The loader writes to this ring and the decoder reads from it. An entry has to be contiguous to be decoded. If it
   wraps around, film_ring_join_ends copies the wrapped part from the start of the ring to the join area behind
   ring_end. */
#include "common.h"
#include "lib/sega_film.h"

/* to_end is the contiguous free space at *address. Until the header has been read the ring does not have its final
   size, and the write address is left at the end instead of wrapping. */
void film_ring_free_space(Film *film, s32 *address, s32 *to_end, s32 *free) {
    FilmState *state = &film->work->state;

    if (state->write_address >= state->ring_end && state->play_state > FILM_BEGUN)
        state->write_address -= state->ring_size;
    *free = state->ring_size + state->consumed_bytes - state->written_bytes;
    if (*free <= 0) {
        *to_end = 0;
        *address = 0;
    } else {
        if (state->write_address >= state->read_address)
            *to_end = state->ring_end - state->write_address;
        else
            *to_end = *free;
        *address = state->write_address;
    }
}

void film_ring_note_written(Film *film, s32 bytes) {
    FilmState *state = &film->work->state;

    state->written_bytes += bytes;
    state->write_address += bytes;
    if (state->write_address >= state->ring_end && state->play_state > FILM_BEGUN)
        state->write_address -= state->ring_size;
}

void film_ring_join_ends(Film *film, u32 address, u32 size) {
    FilmState *state = &film->work->state;

    if (address + size > state->ring_end)
        copy_longs_down((s32 *)state->ring_end, (s32 *)state->ring_start, (address + size - state->ring_end + 3) >> 2);
}

void film_ring_consume(Film *film, s32 bytes) {
    FilmState *state = &film->work->state;

    state->consumed_bytes += bytes;
    state->read_address += bytes;
    if (state->read_address >= state->ring_end)
        state->read_address -= state->ring_size;
}

/* For data behind a sound entry that the DMA is still copying. It is released together with that entry, since the ring
   can only be freed in order. */
void film_ring_consume_later(Film *film, s32 bytes) {
    FilmState *state = &film->work->state;

    if (state->sound_copy_busy == 0)
        film_ring_consume(film, bytes);
    else
        state->bytes_to_consume += bytes;
}
