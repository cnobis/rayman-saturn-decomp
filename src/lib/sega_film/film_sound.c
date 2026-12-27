/* Sound output through Sega's sound driver on the 68000. The driver loops over a ring in sound memory while the library
   writes ahead of it.

   Commands go through eight slots of 16 bytes in sound memory. The driver zeroes the first byte, the command number,
   when it has taken a command. The sender waits for that 0, fills in the rest and writes the number last. Interrupts
   are masked meanwhile. The functions that do so are in assembly.

   For each of its eight PCM slots the driver also reports which block of 4096 samples is playing. film_sound_poll
   compares these bytes every vblank and counts the changes, which drive the film's clock. */
#include "common.h"
#include "lib/sega_film.h"
#include "lib/sega_sound.h"

#define SLOT_COUNT 8

/* Offset of the memory shared with the driver. It starts with the command slots. */
#define DRIVER_SHARED_AREA (*(s32 *)0x25A00404)
#define SLOT_POSITIONS 0xA0

#define SLOT_POSITION(SLOT) (((u8 *)(SOUND_MEMORY + SLOT_POSITIONS))[(SLOT) * 2 + DRIVER_SHARED_AREA])

extern u8 sound_slot_bits[];      /* 1 << slot */
extern u8 sound_slot_positions[]; /* as of the last poll */

/* Index of the highest set bit for every byte value (counted from 1). Looked up with 44100 / (sample rate + 1), it
   gives the number of octaves below 44.1 kHz for the pitch parameter of the driver. */
INCLUDE_ASM(cpk, sound_octaves);

void delay_loop(s32 count) {
    while (--count > 0)
        ;
}

void film_count_sound_blocks(u8 changed_slots) {
    u32 i;
    Film *film;
    FilmWork *work;
    FilmState *state;

    for (i = 0; i < FILM_MAX; i++) {
        film = film_by_number(i);
        if (film) {
            work = film->work;
            state = &work->state;
            if (state->play_state == FILM_PLAYING && (sound_slot_bits[work->setup.sound_slot] & changed_slots)) {
                state->sound_block_count++;
                film_sound_note_block(film);
            }
        }
    }
}

void film_sound_keep_slot(s32 slot) {
    sound_slot_positions[slot] = SLOT_POSITION(slot);
}

void film_sound_poll(void) {
    u8 changed_slots = 0;
    s32 i;

    for (i = 0; i < SLOT_COUNT; i++) {
        if (sound_slot_positions[i] != SLOT_POSITION(i)) {
            sound_slot_positions[i] = SLOT_POSITION(i);
            changed_slots |= sound_slot_bits[i];
        }
    }
    if (changed_slots)
        film_count_sound_blocks(changed_slots);
}

/* Writes a command except for its first two bytes. Every byte is read back and rewritten until it sticks. */
void sound_memory_write_checked(u8 *to, u8 *from, s32 bytes) {
    to += 2;
    from += 2;
    bytes -= 2;
    while (--bytes >= 0) {
        while (*to = *from, *to != *from)
            delay_loop(256);
        to++;
        from++;
    }
}

/* volume -1 sends the film's own volume and pan. The driver command also includes the pitch. */
INCLUDE_ASM(cpk, film_sound_update_controls);

INCLUDE_ASM(cpk, film_sound_start);

INCLUDE_ASM(cpk, film_sound_stop);

/* Copies backwards. The last sample of the ring repeats the first one (as in film_sound_copy_step). */
void film_sound_copy_loop(FilmState *state, FilmWork *work, FilmHeader *header, u32 to, u32 from, s32 bytes) {
    s32 *target;
    s32 *source;
    s32 i;
    s32 longs;
    s32 ring_end;

    longs = bytes >> 2;
    source = (s32 *)from;
    target = (s32 *)to + longs;
    source += longs;
    for (i = longs; i > 0; i--)
        *--target = *--source;
    ring_end = to + state->sound_ring_size;
    if (to == work->setup.sound_ring_address || to == state->sound_ring_end) {
        if (header->sample_bits == 16)
            ((s16 *)ring_end)[-1] = *(s16 *)to;
        else
            ((u8 *)ring_end)[-1] = *(u8 *)to;
    }
}

/* Moves the byte at offset shift to the front of the ring. This takes several passes if the scratch memory is smaller
   than shift. */
void film_sound_rotate_ring(s32 spare, s32 room, s32 ring, s32 ring_size, s32 shift) {
    s32 step;

    if (spare & 3) {
        spare = (spare + 3) & ~3;
        room -= 4;
    }
    room &= ~3;
    while (shift > 0) {
        step = room;
        if (step > shift)
            step = shift;
        if (step & 3)
            rotate_bytes((u8 *)spare, (u8 *)ring, ring_size, step);
        else
            rotate_longs((s32 *)spare, (s32 *)ring, ring_size >> 2, step >> 2);
        shift -= step;
    }
}

/* first and second are the write addresses for the two channels. free exceeds the ring size after an underrun, when the
   driver has played past the written samples. */
void film_sound_room(Film *film, u32 *first, u32 *second, u32 *to_end, u32 *free) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;
    s32 played = state->samples_before_pause + state->sound_block_count * SOUND_BLOCK_SAMPLES;
    s32 ring_size = state->sound_ring_size;

    *free = ring_size
        - (header->sample_bits == 8 ? state->written_samples - played : (state->written_samples - played) * 2);
    if (*free == 0) {
        *second = *first = *to_end = 0;
    } else {
        if (state->sound_write_address + *free > state->sound_ring_end)
            *to_end = state->sound_ring_end - state->sound_write_address;
        else
            *to_end = *free;
        *first = state->sound_write_address;
        *second = WHOLE_HALFWORDS(state->sound_ring_size) + state->sound_write_address;
    }
}

/* bytes is per channel. */
void film_sound_note_written(Film *film, u32 bytes) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;

    state->written_samples += header->sample_bits == 8 ? bytes : bytes / 2;
    state->sound_write_address += WHOLE_HALFWORDS(bytes);
    if (state->sound_write_address >= state->sound_ring_end)
        state->sound_write_address -= WHOLE_HALFWORDS(state->sound_ring_size);
}
