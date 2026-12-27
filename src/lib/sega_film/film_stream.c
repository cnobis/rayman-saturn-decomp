/* The stream library calls the film's copy function when sectors are waiting in the CD block's buffer. With DMA the
   copy continues in the background while the film decodes. The function returns COPY_IS_RUNNING until it is done, and
   is called again on every step. The source address of the DMA is fixed, because the CD block delivers all data through
   one register. */
#include "common.h"
#include "lib/sega_cache.h"
#include "lib/sega_dma.h"
#include "lib/sega_film.h"
#include "lib/sega_stream.h"

/* Any other result of a copy function is the number of sectors copied. */
#define COPY_IS_RUNNING (-1)

/* The sound uses the other channel of the CPU's DMA. */
#define LOAD_CHANNEL 1

extern s32 film_step_stream_only; /* 1 steps only the film's own stream. Never set */
extern Film *film_being_loaded;   /* during a step (0 otherwise) */
extern s32 film_cpu_dma_busy;     /* the DMA channel is shared by all films */
extern s32 film_scu_dma_busy;
extern s32 film_cpu_dma_target; /* of the running copy */
extern s32 film_cpu_dma_bytes;

Film *film_create_with_defaults(Stream *stream, FilmWork *work, s32 size, s32 buffer, s32 buffer_size, s32 sound_ring,
                                s32 sound_ring_samples);
void film_stream_set_load_size(Film *film, s32 sectors);
void film_stream_start(Film *film);
void film_stream_step(Film *film);
void film_stream_load(Film *film);
void film_stream_wait_copy(Film *film);
s32 film_stream_copy_nothing(void);
s32 film_copy_by_cpu_dma(Film *film, Stream *stream, s32 max_sectors);
void film_cpu_dma_start(s32 to, s32 from, s32 longs);
s32 film_cpu_dma_state(void);
s32 film_copy_by_scu_dma(Film *film, Stream *stream, s32 max_sectors);
void film_scu_dma_start(s32 to, s32 from, s32 bytes);
s32 film_scu_dma_state(void);
s32 film_stream_preload(Film *film, s32 max_bytes);
void film_stream_set_load_mode(Film *film, FilmCopyMode mode);

void film_loader_clear(void) {
    film_cpu_dma_busy = 0;
    film_scu_dma_busy = 0;
    film_being_loaded = 0;
    film_step_stream_only = 0;
}

Film *film_create_from_stream(FilmMemory *memory, Stream *stream) {
    Film *film;

    if (film_stream_loader_ready == 0) {
        film_loader_clear();
        film_stream_loader_ready = 1;
    }
    if (stream == 0 || memory == 0 || memory->work == 0 || memory->work_size == 0 || memory->buffer_address == 0
        || memory->buffer_size == 0 || memory->sound_ring_address == 0 || memory->sound_ring_samples == 0) {
        film_report_error(FILM_ERROR_BAD_ARGUMENT);
        return 0;
    }
    film = film_create_with_defaults(stream, memory->work, memory->work_size, memory->buffer_address,
                                     memory->buffer_size, memory->sound_ring_address, memory->sound_ring_samples);
    if (film) {
        film->work->source_type = FILM_FROM_STREAM;
        film->work->start_routine = film_stream_start;
        film->work->step_routine = film_stream_step;
        film->work->preload_routine = film_stream_preload;
        film->work->load_size_routine = film_stream_set_load_size;
        film->work->load_mode_routine = film_stream_set_load_mode;
        film->work->last_held_sectors = -1;
        film->work->load_copy_busy = 0;
        film->work->load_copy_sectors = 0;
        film->work->load_address = 0;
        film->work->load_room = 0;
        film->work->loaded_bytes = 0;
        film->work->copy_routine = film_copy_by_cpu_dma;
        film->work->stream = stream;
        stream_set_copy_routine(film->work->stream, film->work->copy_routine, film);
        film->work->load_size = 20;
        stream_set_step_limit(film->work->stream, film->work->load_size);
    }
    return film;
}

/* The stream stays open. */
void film_destroy_with_stream(Film *film) {
    if (film == 0)
        film_report_error(FILM_ERROR_NO_FILM);
    else {
        if (film->work->source_type != FILM_FROM_STREAM)
            film_report_error(FILM_ERROR_OTHER_SOURCE);
        film_stream_wait_copy(film);
        stream_set_copy_routine(film->work->stream, film_stream_copy_nothing, 0);
        film_release(film);
    }
}

Film *film_create_with_defaults(Stream *stream, FilmWork *work, s32 size, s32 buffer, s32 buffer_size, s32 sound_ring,
                                s32 sound_ring_samples) {
    FilmSetup setup;

    setup.buffer_address = buffer;
    setup.buffer_size = buffer_size;
    setup.bytes_before_start = 0;
    setup.frame_target = 0;
    setup.frame_pitch = 0;
    setup.sound_enabled = 1;
    setup.sound_command_entry = 0;
    setup.sound_slot = 0;
    setup.sound_ring_address = sound_ring;
    setup.sound_ring_samples = sound_ring_samples;
    setup.sound_pan = 0;
    setup.sound_volume = 7;
    return film_create(work, size, &setup);
}

void film_stream_set_load_size(Film *film, s32 sectors) {
    film->work->load_size = sectors;
    stream_set_step_limit(film->work->stream, film->work->load_size);
}

void film_stream_start(Film *film) {
    film_begin(film);
}

void film_stream_step(Film *film) {
    film_stream_load(film);
    film_advance(film);
}

/* Waits for load_size sectors to collect in the CD block's buffer, so that they can be copied in one go. If their
   number has not changed since the last step, it copies what there is. */
void film_stream_load(Film *film) {
    s32 address;
    s32 to_end;
    s32 free;
    s32 held_sectors;

    film_ring_free_space(film, &address, &to_end, &free);
    film->work->load_address = address;
    film->work->load_room = to_end;
    film->work->loaded_bytes = 0;
    if (to_end >= SECTOR_BYTES) {
        held_sectors = stream_get_held_sectors(film->work->stream);
        if (film->work->last_held_sectors == -1 || film->work->last_held_sectors == held_sectors
            || held_sectors >= film->work->load_size) {
            film_being_loaded = film;
            if (film_step_stream_only == 0)
                stream_library_step();
            else
                stream_transfer_now(film->work->stream);
            film_being_loaded = 0;
        }
        film->work->last_held_sectors = held_sectors;
    }
}

void film_stream_wait_copy(Film *film) {
    if (film->work->load_copy_busy == 1) {
        if (film->work->copy_routine == film_copy_by_cpu_dma) {
            while (film_cpu_dma_state() == DMA_RUNNING)
                ;
            film_cpu_dma_busy = 0;
        } else if (film->work->copy_routine == film_copy_by_scu_dma) {
            while (film_scu_dma_state() == DMA_RUNNING)
                ;
            film_scu_dma_busy = 0;
        }
        film->work->load_copy_busy = 0;
    }
}

/* Installed when a film is destroyed but its stream stays open */
s32 film_stream_copy_nothing(void) {
    return 0;
}

/* Starts a copy, or polls the running one. Returns 0 if there is nothing to copy or the DMA is in use. */
s32 film_copy_by_cpu_dma(Film *film, Stream *stream, s32 max_sectors) {
    s32 step;
    s32 from;
    s32 bytes;
    s32 sectors;

    if (film_being_loaded != film && film_being_loaded) {
        if (film->work->load_copy_busy == 1)
            return COPY_IS_RUNNING;
        return 0;
    }
    if (film->work->load_copy_busy == 1) {
        if (film_cpu_dma_state() == DMA_RUNNING)
            return COPY_IS_RUNNING;
        film->work->load_copy_busy = 0;
        film_cpu_dma_busy = 0;
        bytes = film->work->load_copy_sectors * SECTOR_BYTES;
        film->work->loaded_bytes += bytes;
        film_ring_note_written(film, bytes);
        return film->work->load_copy_sectors;
    }
    if (film_cpu_dma_busy == 1)
        return 0;
    sectors = film->work->load_room / SECTOR_BYTES;
    if (sectors > max_sectors)
        sectors = max_sectors;
    if (sectors <= 0)
        return 0;
    from = stream_get_source_address(stream, &step);
    film_cpu_dma_start(film->work->load_address, from, sectors * (SECTOR_BYTES / 4));
    film_cpu_dma_busy = 1;
    film->work->load_copy_busy = 1;
    film->work->load_copy_sectors = sectors;
    film->work->load_address += sectors * SECTOR_BYTES;
    return COPY_IS_RUNNING;
}

void film_cpu_dma_start(s32 to, s32 from, s32 longs) {
    CpuDmaShared shared;
    CpuDma copy;

    cpu_dma_stop(LOAD_CHANNEL);
    shared.priority = 0;
    shared.enable = 1;
    shared.fields_set = CPU_DMA_SET_PRIORITY | CPU_DMA_SET_ENABLE | CPU_DMA_CLEAR_ADDRESS_ERROR
        | CPU_DMA_CLEAR_INTERRUPTION;
    cpu_dma_set_shared(&shared);
    copy.source = from;
    copy.target = to;
    copy.count = longs;
    copy.target_step = CPU_DMA_ADVANCES;
    copy.source_step = CPU_DMA_STAYS;
    copy.unit_size = CPU_DMA_UNIT_LONG;
    copy.auto_request = CPU_DMA_AUTO_REQUEST;
    copy.interrupt = 0;
    copy.fields_set = CPU_DMA_SET_SOURCE | CPU_DMA_SET_TARGET | CPU_DMA_SET_COUNT | CPU_DMA_SET_TARGET_STEP
        | CPU_DMA_SET_SOURCE_STEP | CPU_DMA_SET_UNIT_SIZE | CPU_DMA_SET_AUTO_REQUEST | CPU_DMA_SET_INTERRUPT
        | CPU_DMA_CLEAR_END;
    cpu_dma_set_channel(&copy, LOAD_CHANNEL);
    cpu_dma_start(LOAD_CHANNEL);
    film_cpu_dma_target = to;
    film_cpu_dma_bytes = longs * 4;
}

/* The DMA bypasses the cache, so the target has to be purged before the CPU reads it. */
s32 film_cpu_dma_state(void) {
    CpuDmaErrors errors;

    cpu_dma_get_errors(&errors);
    if (errors.address_error == CPU_DMA_ADDRESS_ERROR)
        return DMA_FAILED;
    if (cpu_dma_has_ended(LOAD_CHANNEL) == 0)
        return DMA_RUNNING;
    UNDECLARED(cache_purge_range)(film_cpu_dma_target, film_cpu_dma_bytes);
    return DMA_DONE;
}

/* Same as film_copy_by_cpu_dma but with the SCU */
s32 film_copy_by_scu_dma(Film *film, Stream *stream, s32 max_sectors) {
    s32 step;
    s32 from;
    s32 bytes;
    s32 sectors;

    if (film_being_loaded != film && film_being_loaded) {
        if (film->work->load_copy_busy == 1)
            return COPY_IS_RUNNING;
        return 0;
    }
    if (film->work->load_copy_busy == 1) {
        if (film_scu_dma_state() == DMA_RUNNING)
            return COPY_IS_RUNNING;
        film->work->load_copy_busy = 0;
        film_scu_dma_busy = 0;
        bytes = film->work->load_copy_sectors * SECTOR_BYTES;
        film->work->loaded_bytes += bytes;
        film_ring_note_written(film, bytes);
        return film->work->load_copy_sectors;
    }
    if (film_scu_dma_busy == 1)
        return 0;
    sectors = film->work->load_room / SECTOR_BYTES;
    if (sectors > max_sectors)
        sectors = max_sectors;
    if (sectors <= 0)
        return 0;
    from = stream_get_source_address(stream, &step);
    film_scu_dma_start(film->work->load_address, from, sectors * SECTOR_BYTES);
    film_scu_dma_busy = 1;
    film->work->load_copy_busy = 1;
    film->work->load_copy_sectors = sectors;
    film->work->load_address += sectors * SECTOR_BYTES;
    return COPY_IS_RUNNING;
}

/* Channel 0 */
INCLUDE_ASM(cpk, film_scu_dma_start);

/* Returns DMA_RUNNING or DMA_DONE, never DMA_FAILED. Purges the target at the end. */
INCLUDE_ASM(cpk, film_scu_dma_state);

s32 film_copy_by_loop(Film *film, Stream *stream, s32 max_sectors) {
    s32 step;
    s32 *from;
    s32 *to;
    s32 bytes;
    s32 sectors;
    s32 i;

    if (film_being_loaded != film)
        return 0;
    sectors = film->work->load_room / SECTOR_BYTES;
    if (sectors > max_sectors)
        sectors = max_sectors;
    if (sectors <= 0)
        return 0;
    from = (s32 *)stream_get_source_address(stream, &step);
    to = (s32 *)film->work->load_address;
    for (i = 0; i < sectors * (SECTOR_BYTES / 4); i++) {
        *to++ = *from;
        from += step;
    }
    film->work->load_address = (s32)to;
    bytes = sectors * SECTOR_BYTES;
    film->work->loaded_bytes += bytes;
    film_ring_note_written(film, bytes);
    return sectors;
}

/* Blocks until the sectors are loaded or the stream ends. Loads whole sectors, and no further than the end of the ring
   buffer. Returns the number of bytes. */
s32 film_stream_preload(Film *film, s32 max_bytes) {
    s32 address;
    s32 to_end;
    s32 free;
    s32 bytes;
    s32 sectors;

    film_get_work(film); /* result unused */
    bytes = 0;
    film_ring_free_space(film, &address, &to_end, &free);
    if (to_end >= SECTOR_BYTES) {
        if (max_bytes > to_end)
            bytes = to_end;
        else
            bytes = max_bytes;
        sectors = bytes / SECTOR_BYTES;
        bytes = sectors * SECTOR_BYTES;
        if (sectors > 0) {
            film->work->load_address = address;
            film->work->load_room = bytes;
            film->work->loaded_bytes = 0;
            film_being_loaded = film;
            while (stream_library_step() != STREAM_FINISHED) {
                if (film->work->loaded_bytes >= film->work->load_room && film->work->load_copy_busy == 0)
                    break;
            }
            film_being_loaded = 0;
            bytes = film->work->loaded_bytes;
        }
    }
    return bytes;
}

void film_stream_set_load_mode(Film *film, FilmCopyMode mode) {
    switch (mode) {
    case FILM_COPY_BY_LOOP:
    default:
        film->work->copy_routine = film_copy_by_loop;
        break;
    case FILM_COPY_BY_CPU_DMA:
        film->work->copy_routine = film_copy_by_cpu_dma;
        break;
    case FILM_COPY_BY_SCU_DMA:
        film->work->copy_routine = film_copy_by_scu_dma;
        break;
    }
    stream_set_copy_routine(film->work->stream, film->work->copy_routine, film);
}

/* Never called. */
void film_set_stream_stepping(s32 stream_only) {
    film_step_stream_only = stream_only;
}
