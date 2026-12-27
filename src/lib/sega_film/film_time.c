/* A film with sound takes its time from the sound driver, which only reports when it reaches the next block of 4096
   samples. The position within a block is interpolated with the CPU's free-running timer. Films without sound count
   vblanks. */
#include "common.h"
#include "lib/sega_film.h"

/* The free-running timer's control register. The low two bits select the clock. */
#define TIMER_CONTROL (*(u8 *)0xFFFFFE16)

/* Screen status of the VDP2 (bit 0 set for PAL) */
#define TVSTAT (*(u16 *)0x25F80004)

/* Fields per second times 64: 50 or 49.92 for PAL, 59.94 or 59.83 for NTSC. The first of each pair is for interlaced
   screens. The test for those looks at bits of TVMD in the wrong register, TVSTAT, where they are always 0, so the
   second value is always used. */
#define FIELDS_IN_64_SECONDS (TVSTAT & 1 ? (TVSTAT & 0xC0 ? 3200 : 3195) : (TVSTAT & 0xC0 ? 3836 : 3829))

/* VALUE * RATE / BASE without overflowing 32 bits */
#define SCALE(VALUE, RATE, BASE) \
    ((VALUE) / (BASE) * (RATE) \
     + ((RATE) / (BASE) * ((VALUE) % (BASE)) + (RATE) % (BASE) * ((VALUE) % (BASE)) / (BASE)))

extern s32 film_timer_wrap_counts; /* 256 per wraparound of the timer */
extern u16 film_timer_last;

s32 film_sound_time_in_block(Film *film);

void film_timer_init(void) {
    TIMER_CONTROL = (TIMER_CONTROL & 0xFC) | 2; /* CPU clock / 128 */
    film_timer_wrap_counts = 0;
    film_timer_last = 0;
}

/* In units of 256 timer counts. A wraparound is detected by a value below the last one, so the timer has to be read
   about every 0.3 seconds or more often. film_vblank_tick does that. */
INCLUDE_ASM(cpk, film_timer_read);

/* Restarts the interpolation at a block boundary. Interrupts are masked here and in the next function. */
INCLUDE_ASM(cpk, film_sound_note_block);

/* Timer steps since then */
INCLUDE_ASM(cpk, film_sound_time_in_block);

/* Samples since film_resume or the start of the film (rounded down to a multiple of 4). Returns -1 before the film has
   begun. */
s32 film_sound_samples_played(Film *film) {
    FilmState *state = &film->work->state;
    s32 samples;
    s32 time;

    switch (state->play_state) {
    case FILM_NONE:
    case FILM_CREATED:
        return -1;
    case FILM_BEGUN:
    case FILM_HEADER_READ:
    case FILM_PLAYING:
    case FILM_ENDED:
        time = film_sound_time_in_block(film);
        break;
    /* The next two cases compile differently when merged. */
    case FILM_PAUSED:
        time = 0;
        break;
    default:
        time = 0;
        break;
    }
    samples = state->sound_block_count * SOUND_BLOCK_SAMPLES;
    samples += SCALE(time, state->sample_rate, state->timer_rate);
    samples &= ~3;
    return samples;
}

/* Written inline, the expression compiles differently. */
static __inline__ u32 time_rate_in_sixteenths(s32 rate) {
    return rate << 4;
}

/* count is in samples, or in vblanks for a film without sound. */
void film_current_time(Film *film, s32 *time, s32 *count) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;

    switch (state->play_state) {
    case FILM_NONE:
    case FILM_CREATED:
        *count = -1;
        *time = -1;
        break;
    case FILM_BEGUN:
    case FILM_HEADER_READ:
        *count = 0;
        *time = 0;
        break;
    case FILM_PAUSED:
        if (state->no_sound) {
            *count = state->pause_vblank - state->start_vblank;
            *time = SCALE(*count << 1, time_rate_in_sixteenths(header->time_rate) << 1, FIELDS_IN_64_SECONDS);
        } else {
            *count = state->samples_before_pause - state->start_sample;
            *time = SCALE(*count, header->time_rate, state->sample_rate);
        }
        break;
    case FILM_PLAYING:
    case FILM_ENDED:
        if (state->no_sound) {
            *count = film_vblank_count - state->start_vblank;
            *time = SCALE(*count << 1, time_rate_in_sixteenths(header->time_rate) << 1, FIELDS_IN_64_SECONDS);
        } else {
            *count = film_sound_samples_played(film) + state->samples_before_pause - state->start_sample;
            *time = SCALE(*count, header->time_rate, state->sample_rate);
        }
        break;
    }
}

/* Like film_current_time, but counted from the start of the first film when several were chained. Both results are -1
   without sound. */
void film_sound_time(Film *film, s32 *time, s32 *samples) {
    FilmWork *work = film->work;
    FilmState *state = &work->state;
    FilmHeader *header = work->header;

    switch (state->play_state) {
    case FILM_NONE:
    case FILM_CREATED:
        *samples = -1;
        *time = -1;
        break;
    case FILM_PAUSED:
        if (state->no_sound) {
            *samples = -1;
            *time = -1;
        } else {
            *samples = state->samples_before_pause;
            *time = SCALE(*samples, header->time_rate, state->sample_rate);
        }
        break;
    case FILM_BEGUN:
    case FILM_HEADER_READ:
    case FILM_PLAYING:
    case FILM_ENDED:
        if (state->no_sound) {
            *samples = -1;
            *time = -1;
        } else {
            *samples = film_sound_samples_played(film) + state->samples_before_pause;
            *time = SCALE(*samples, header->time_rate, state->sample_rate);
        }
        break;
    }
}
