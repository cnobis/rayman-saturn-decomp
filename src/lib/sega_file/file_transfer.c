/* Copies the sectors of an open file from their source to the caller's memory.

   A transfer goes piece by piece. It opens a few sectors of the source (Transfer.source) and room for them in the
   target (Transfer.room), copies, and closes both. A target that is too small for the whole piece takes the rest in the
   next round. transfer_step is the state machine for this. The copy itself may run in the background by DMA. */
#include "common.h"
#include "lib/sega_cache.h"
#include "lib/sega_dma.h"
#include "lib/sega_file.h"

/* Low work RAM and the A-bus. Copies to these addresses always use the CPU loop. */
#define NEEDS_LOOP(address) ((address) - 0x00200000 <= 0x000FFFFF || (address) - 0x02000000 <= 0x038FFFFF)
#define WITHOUT_CACHE_BITS(address) ((address) & 0x0FFFFFFF)

/* DMA copies whole longs. The remaining 0 to 3 bytes are left for copier_is_running. */
typedef struct {
    s32 count;
    s32 source;
    s32 target;
} OddBytes;

extern OddBytes copier_odd_bytes;

#ifdef PROGRAM_cpk
s32 scu_dma_copy_is_free(void);
void scu_dma_copy_start(u32 target, s32 target_step, u32 source, s32 source_step, u32 bytes);
s32 scu_dma_copy_is_running(void);
#else
/* Assembly. dma_copy_start waits for the previous copy to finish. */
void dma_copy_start(s32 source, s32 target, s32 bytes, u16 mode);
s32 dma_copy_is_running(s32 copier);

void loop_copier_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes);
void loop_copier_is_running(void);
#endif
s32 copier_zero_is_free(void);
void copier_zero_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes);
s32 copier_zero_is_running(void);
s32 copier_one_is_free(void);
void copier_one_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes);
s32 copier_one_is_running(void);
void loop_copy_run(s32 *target, s32 target_step, s32 *source, s32 source_step, u32 bytes);
s32 loop_copy_is_running(void);
void copy_odd_bytes(s32 count, u8 *target, s32 *source);
void transfer_set_unit(Transfer *transfer, s32 unit_bytes);
s32 transfer_step(FileRecord *file, s32 *copied);
void transfer_take_source(FileRecord *file);
void transfer_take_room(Transfer *transfer);
s32 transfer_copier_is_free(Transfer *transfer);
s32 transfer_start_copy(FileRecord *file);
s32 transfer_copy_is_running(Transfer *transfer);
DirectTransfer *transfer_room_open(Transfer *transfer, s32 bytes);
void transfer_room_close(Transfer *transfer, DirectTransfer *room);

#define ROUTINE(name) ((s32 (*)())name)

/* The movie player has this table in transfer_source.c. */
#ifndef PROGRAM_cpk

s32 (*const transfer_sources[3][4])() = {
    {ROUTINE(disc_file_held_sectors), ROUTINE(disc_file_transfer_open), ROUTINE(disc_file_request_data),
     ROUTINE(disc_file_transfer_close)},
    {ROUTINE(memory_file_held_sectors), ROUTINE(memory_file_transfer_open), ROUTINE(transfer_source_always_ready),
     ROUTINE(memory_file_transfer_close)},
    {ROUTINE(vector_file_held_sectors), ROUTINE(vector_file_transfer_open), ROUTINE(transfer_source_always_ready),
     ROUTINE(vector_file_transfer_close)}
};
#endif

/* Columns of transfer_copiers. The rows are the copy types except COPY_BY_ROUTINE. */
enum {
    COPIER_IS_FREE,
    COPIER_START,
    COPIER_IS_RUNNING
};

s32 (*const transfer_copiers[4][3])() = {
#ifdef PROGRAM_cpk
    {ROUTINE(scu_dma_copy_is_free), ROUTINE(scu_dma_copy_start), ROUTINE(scu_dma_copy_is_running)},
#else
    {ROUTINE(loop_copier_is_free), ROUTINE(loop_copier_start), ROUTINE(loop_copier_is_running)},
#endif
    {ROUTINE(copier_zero_is_free), ROUTINE(copier_zero_start), ROUTINE(copier_zero_is_running)},
    {ROUTINE(copier_one_is_free), ROUTINE(copier_one_start), ROUTINE(copier_one_is_running)},
    {ROUTINE(loop_copy_is_free), ROUTINE(loop_copy_run), ROUTINE(loop_copy_is_running)}
};

Transfer *transfer_init(Transfer *transfer) {
    transfer->target = 0;
    transfer->target_units = 0;
    transfer->written = 0;
    transfer->source = 0;
    transfer->room = 0;
    transfer->step_limit = 1;
    transfer->sectors_wanted = 0;
    transfer->sectors_done = 0;
    transfer->source_bytes_taken = 0;
    transfer_set_unit(transfer, 1);
    transfer->stage = TRANSFER_TAKES_SOURCE;
    transfer_set_copy_type(transfer, COPY_IN_LOOP);
    return transfer;
}

/* Returns the old type, and removes the callback of transfer_set_routine. */
s32 transfer_set_copy_type(Transfer *transfer, s32 type) {
    s32 old = transfer->copy_type;

    transfer->copy_type = type;
    transfer->routine_argument = 0;
    transfer->routine = 0;
    return old;
}

void transfer_set_unit(Transfer *transfer, s32 unit_bytes) {
    transfer->unit_bytes = unit_bytes;
}

/* A finished transfer can be continued this way. It goes on in the same target, after the bytes already written. main
   first rounds that position up to a multiple of 4 for the three copiers listed. */
#ifdef PROGRAM_cpk
void transfer_set_sectors(Transfer *transfer, s32 sectors) {
    transfer->sectors_wanted = sectors;
    transfer->sectors_done = 0;
    if (transfer->stage == TRANSFER_ENDED)
        transfer->stage = TRANSFER_TAKES_SOURCE;
}
#else
void transfer_set_sectors(Transfer *transfer, s32 sectors) {
    transfer->sectors_wanted = sectors;
    transfer->sectors_done = 0;
    if (transfer->stage == TRANSFER_ENDED) {
        transfer->stage = TRANSFER_TAKES_SOURCE;
        if (transfer->copy_type == COPY_BY_CPU_CHANNEL_0 || transfer->copy_type == COPY_BY_CPU_CHANNEL_1
            || transfer->copy_type == COPY_IN_LOOP)
            transfer->written = (u32)(transfer->written + 3) / 4 * 4;
    }
}
#endif

/* Never called. */
s32 transfer_get_sectors(Transfer *transfer) {
    return transfer->sectors_wanted;
}

/* Never called. */
s32 transfer_get_sectors_done(Transfer *transfer) {
    return transfer->sectors_done;
}

s32 transfer_set_step_limit(Transfer *transfer, s32 sectors) {
    s32 old = transfer->step_limit;

    transfer->step_limit = sectors;
    return old;
}

void transfer_run(Transfer *transfer) {
    transfer->may_run = 1;
}

void transfer_hold(Transfer *transfer) {
    transfer->may_run = 0;
}

/* Lets a copy in progress finish first (up to a limit). used_sectors is how much of the piece counts as read (-1 for
   all). */
void transfer_abort(FileRecord *file, s32 used_sectors) {
    Transfer *transfer = &file->transfer;
    s32 copied;

    file_library_work->abort_steps = 0;
    while (transfer->stage != TRANSFER_TAKES_SOURCE && transfer->stage != TRANSFER_ENDED
           && transfer->stage != TRANSFER_STAGE_7) {
        transfer_step(file, &copied);
        if (++file_library_work->abort_steps > 0x600000)
            break;
    }
    if (transfer->source) {
        transfer_source_close(file, transfer->source, used_sectors);
        transfer->sectors_done += transfer->source->sectors;
        transfer->source = 0;
    }
    if (transfer->room) {
        transfer_room_close(transfer, transfer->room);
        transfer->room = 0;
    }
    transfer->stage = TRANSFER_ENDED;
}

/* With DMA a second step is made if a piece is under way, so that the next copy can start in the call that sees the
   last one end. */
s32 transfer_advance(FileRecord *file, s32 *copied) {
    Transfer *transfer;
    s32 steps;
    s32 i;
    s32 stage;

    transfer = &file->transfer;
    switch (transfer->copy_type) {
    case COPY_BY_SCU:
    case COPY_BY_CPU_CHANNEL_0:
    case COPY_BY_CPU_CHANNEL_1:
        steps = transfer->stage != TRANSFER_TAKES_SOURCE ? 2 : 1;
        break;
    case COPY_IN_LOOP:
    case COPY_BY_ROUTINE:
    default:
        steps = 1;
        break;
    }
    for (i = 0; i < steps; i++) {
        stage = transfer_step(file, copied);
        /* The second half already covers TRANSFER_STAGE_7. Without the first test this compiles differently. */
        if (stage == TRANSFER_STAGE_7 || (stage != TRANSFER_TAKES_SOURCE && stage != TRANSFER_ENDED))
            break;
    }
    return stage;
}

/* For a target that is full. Sectors that are still wanted get dropped from the buffer. */
s32 transfer_step_without_copy(FileRecord *file) {
    Transfer *transfer = &file->transfer;

    if (transfer->sectors_wanted <= 0)
        return TRANSFER_ENDED;
    if (transfer->may_run != 0) {
        switch (transfer->stage) {
        case TRANSFER_TAKES_SOURCE:
            transfer_take_source(file);
            if (transfer->source == 0)
                break;
            transfer->stage = TRANSFER_GIVES_BACK;
            /* falls through */
        case TRANSFER_GIVES_BACK:
            transfer_source_close(file, transfer->source, -1);
            transfer->sectors_done += transfer->source->sectors;
            transfer->source = 0;
            if (transfer->sectors_done >= transfer->sectors_wanted)
                transfer->stage = TRANSFER_ENDED;
            else
                transfer->stage = TRANSFER_TAKES_SOURCE;
            break;
        }
    }
    return transfer->stage;
}

/* Falls through all stages that need no waiting. *copied is 1 if a copy ended in this call. */
s32 transfer_step(FileRecord *file, s32 *copied) {
    Transfer *transfer = &file->transfer;
    s32 copy_ended = 0;

    if (transfer->sectors_wanted <= 0) {
        *copied = 0;
        return TRANSFER_ENDED;
    }
    if (transfer->may_run != 0) {
        switch (transfer->stage) {
        case TRANSFER_TAKES_SOURCE:
            transfer_take_source(file);
            if (transfer->source == 0)
                break;
            transfer->stage = TRANSFER_TAKES_ROOM;
            /* falls through */
        case TRANSFER_TAKES_ROOM:
            transfer_take_room(transfer);
            if (transfer->room == 0)
                break;
            transfer->stage = TRANSFER_WAITS_FOR_COPIER;
            /* falls through */
        case TRANSFER_WAITS_FOR_COPIER:
            if (transfer_copier_is_free(transfer) == 0)
                break;
            transfer->stage = TRANSFER_STARTS_COPY;
            /* falls through */
        case TRANSFER_STARTS_COPY:
            if (transfer_start_copy(file) == 0)
                break;
            transfer->stage = TRANSFER_COPIES;
            /* falls through */
        case TRANSFER_COPIES:
            if (transfer_copy_is_running(transfer) > 0)
                break;
            copy_ended = 1;
            transfer->stage = TRANSFER_GIVES_BACK;
            /* falls through */
        case TRANSFER_GIVES_BACK:
            if (transfer->source_bytes_taken == transfer->source->size) {
                transfer_source_close(file, transfer->source, -1);
                transfer->sectors_done += transfer->source->sectors;
                transfer->source = 0;
            }
            transfer_room_close(transfer, transfer->room);
            transfer->room = 0;
            if (transfer->sectors_done >= transfer->sectors_wanted)
                transfer->stage = TRANSFER_ENDED;
            else
                transfer->stage = TRANSFER_TAKES_SOURCE;
        }
    }
    *copied = copy_ended;
    return transfer->stage;
}

/* With unit_bytes above 1, no more sectors are opened than the target has units left. */
void transfer_take_source(FileRecord *file) {
    Transfer *transfer;
    s32 sectors;
    s32 units_left;

    transfer = &file->transfer;
    sectors = transfer->sectors_wanted - transfer->sectors_done;
    if (sectors > transfer->step_limit)
        sectors = transfer->step_limit;
    if (transfer->unit_bytes > 1) {
        if (transfer->source)
            sectors = (transfer->source->size - transfer->source_bytes_taken) / transfer->unit_bytes;
        units_left = transfer_room_left(transfer) / transfer->unit_bytes;
        if (sectors > units_left)
            sectors = units_left;
    }
    if (transfer->source == 0) {
        transfer->source = transfer_source_open(file, sectors);
        if (transfer->source)
            transfer->source_bytes_taken = 0;
    }
}

void transfer_take_room(Transfer *transfer) {
    s32 bytes;

    if (transfer->unit_bytes > 1) {
        bytes = transfer->source->size;
    } else {
        bytes = transfer->source->size - transfer->source_bytes_taken;
        bytes = MIN(bytes, transfer_room_left(transfer));
    }
    transfer->room = transfer_room_open(transfer, bytes);
}

/* Copiers. target_step and source_step are 1 for memory and 0 for a register such as the CD block's data port. The
   address moves by that many longs.

   The movie player uses the SCU's DMA and both channels of the CPU's. main replaces the SCU's with the CPU loop and
   always uses channel 0 of the CPU's. */
#ifdef PROGRAM_cpk

/* The B-bus is 16 bits wide, so the SCU has to write halfwords there. */
#define ON_SOUND_AND_GRAPHICS_BUS(address) ((address) - 0x05A00000 <= 0x005DFFFF)

s32 scu_dma_copy_is_free(void) {
    return 1;
}

void scu_dma_copy_start(u32 target, s32 target_step, u32 source, s32 source_step, u32 bytes) {
    ScuDma dma;

    if (target) {
        dma.source = source;
        dma.target = target;
        dma.size = bytes;
        if (source_step == 0)
            dma.read_step = 0;
        else
            dma.read_step = SCU_READ_LONGS;
        if (target_step == 0)
            dma.write_step = 0;
        else if (!ON_SOUND_AND_GRAPHICS_BUS(WITHOUT_CACHE_BITS(target)))
            dma.write_step = SCU_WRITE_LONGS;
        else
            dma.write_step = SCU_WRITE_HALFWORDS;
        dma.mode = 0;
        dma.update_read = 0;
        dma.update_write = 0;
        dma.start_cause = SCU_START_AT_ONCE;
        dma.fields_set = SCU_DMA_SET_SOURCE | SCU_DMA_SET_TARGET;
        scu_dma_set(&dma, 0);
        scu_dma_start(0);
        cache_purge_range(target, bytes);
    }
}

s32 scu_dma_copy_is_running(void) {
    s32 state;

    scu_dma_get_state(&state, 0);
    if (state == 1)
        return 1;
    return 0;
}

s32 copier_is_free(s32 copier) {
    return 1;
}

void copier_start(s32 copier, u32 target, s32 target_step, u32 source, s32 source_step, u32 bytes) {
    CpuDmaShared shared;
    CpuDma dma;
    u32 longs;

    cpu_dma_stop(copier);
    shared.priority = 0;
    shared.enable = 1;
    shared.fields_set = CPU_DMA_SET_PRIORITY | CPU_DMA_CLEAR_ADDRESS_ERROR | CPU_DMA_CLEAR_INTERRUPTION
        | CPU_DMA_SET_ENABLE;
    cpu_dma_set_shared(&shared);
    dma.source = source;
    dma.target = target;
    dma.count = bytes / 4;
    if (target_step > 0)
        dma.target_step = CPU_DMA_ADVANCES;
    else if (target_step < 0)
        dma.target_step = CPU_DMA_GOES_BACK;
    else
        dma.target_step = CPU_DMA_STAYS;
    if (source_step > 0)
        dma.source_step = CPU_DMA_ADVANCES;
    else if (source_step < 0)
        dma.source_step = CPU_DMA_GOES_BACK;
    else
        dma.source_step = CPU_DMA_STAYS;
    dma.unit_size = CPU_DMA_UNIT_LONG;
    dma.auto_request = CPU_DMA_AUTO_REQUEST;
    dma.interrupt = 0;
    dma.fields_set = CPU_DMA_SET_SOURCE | CPU_DMA_SET_TARGET | CPU_DMA_SET_COUNT | CPU_DMA_SET_TARGET_STEP
        | CPU_DMA_SET_SOURCE_STEP | CPU_DMA_SET_UNIT_SIZE | CPU_DMA_SET_AUTO_REQUEST | CPU_DMA_SET_INTERRUPT
        | CPU_DMA_CLEAR_END;
    cpu_dma_set_channel(&dma, copier);
    cpu_dma_start(copier);
    longs = bytes / 4;
    copier_odd_bytes.count = bytes % 4;
    copier_odd_bytes.target = target + longs * target_step * 4;
    copier_odd_bytes.source = source + longs * source_step * 4;
    cache_purge_range(target, bytes);
}

s32 copier_is_running(s32 copier) {
    if (!cpu_dma_has_ended(copier))
        return 1;
    copy_odd_bytes(copier_odd_bytes.count, (u8 *)copier_odd_bytes.target, (s32 *)copier_odd_bytes.source);
    return 0;
}
#else
/* Modes of dma_copy_start. Both copy longs to an advancing target. */
#define DMA_COPY_FROM_MEMORY 14
#define DMA_COPY_FROM_REGISTER 17

/* COPY_BY_SCU in main. The first and the last return nothing, but the caller still finds the right value in r0, where
   the called function left it. */
void loop_copier_is_free(void) {
    loop_copy_is_free();
}

void loop_copier_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes) {
    loop_copy_run((s32 *)target, target_step, (s32 *)source, source_step, bytes);
}

void loop_copier_is_running(void) {
    loop_copy_is_running();
}

s32 copier_is_free(s32 copier) {
    return 1;
}

/* copier is ignored, both use channel 0. */
void copier_start(s32 copier, u32 target, s32 target_step, u32 source, s32 source_step, u32 bytes) {
    u16 mode;
    u32 longs;

    if (source_step == 0)
        mode = DMA_COPY_FROM_REGISTER;
    else
        mode = DMA_COPY_FROM_MEMORY;
    dma_copy_start(source, target, bytes, mode);
    longs = bytes / 4;
    copier_odd_bytes.count = bytes & 3;
    copier_odd_bytes.target = target + longs * target_step * 4;
    copier_odd_bytes.source = source + longs * source_step * 4;
}

s32 copier_is_running(s32 copier) {
    if (dma_copy_is_running(copier))
        return 1;
    copy_odd_bytes(copier_odd_bytes.count, (u8 *)copier_odd_bytes.target, (s32 *)copier_odd_bytes.source);
    return 0;
}
#endif

s32 copier_zero_is_free(void) {
    return copier_is_free(0);
}

void copier_zero_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes) {
    copier_start(0, target, target_step, source, source_step, bytes);
}

s32 copier_zero_is_running(void) {
    return copier_is_running(0);
}

s32 copier_one_is_free(void) {
    return copier_is_free(1);
}

void copier_one_start(s32 target, s32 target_step, s32 source, s32 source_step, s32 bytes) {
    copier_start(1, target, target_step, source, source_step, bytes);
}

s32 copier_one_is_running(void) {
    return copier_is_running(1);
}

s32 loop_copy_is_free(void) {
    return 1;
}

void loop_copy_run(s32 *target, s32 target_step, s32 *source, s32 source_step, u32 bytes) {
    u32 i;

    if (target) {
        for (i = 0; i < bytes / 4; i++) {
            *target = *source;
            target += target_step;
            source += source_step;
        }
        copy_odd_bytes(bytes & 3, (u8 *)target, source);
    }
}

s32 loop_copy_is_running(void) {
    return 0;
}

s32 transfer_copier_is_free(Transfer *transfer) {
    s32 type = transfer->copy_type;
    u32 target = transfer->room->address;
    u32 address;

    if (type == COPY_BY_ROUTINE)
        return 1;
    address = WITHOUT_CACHE_BITS(target);
    if (NEEDS_LOOP(address))
        return transfer_copiers[COPY_IN_LOOP][COPIER_IS_FREE]();
    return transfer_copiers[type][COPIER_IS_FREE]();
}

/* Returns 0 if the copy could not start. The callback gets its argument and the number of sectors, does its work at
   once and returns the number of units it consumed. A negative number makes transfer_step call it again. */
s32 transfer_start_copy(FileRecord *file) {
    Transfer *transfer = &file->transfer;
    DirectTransfer *source = transfer->source;
    DirectTransfer *room = transfer->room;
    s32 taken, type, bytes, from, from_step, to, to_step;
    u32 address;

    type = transfer->copy_type;
    if (type == COPY_BY_ROUTINE) {
        taken = transfer->routine(transfer->routine_argument, source->sectors);
        if (taken >= 0) {
            source->sectors = taken;
            room->sectors = taken;
            transfer->source_bytes_taken = room->size = source->size = taken * transfer->unit_bytes;
        } else {
            source->size = taken;
            return 0;
        }
    } else {
        if (transfer->source_bytes_taken == 0 && transfer_source_is_ready(source, &file->disc) == 0)
            return 0;
        from_step = source->step;
        from = source->address + from_step * transfer->source_bytes_taken;
        to_step = room->step;
        to = room->address;
        bytes = room->size;
        address = WITHOUT_CACHE_BITS(to);
        if (NEEDS_LOOP(address))
            type = COPY_IN_LOOP;
        else
            type = transfer->copy_type;
        CALLED_AS(void (*)(), transfer_copiers[type][COPIER_START])(to, to_step, from, from_step, bytes);
        transfer->source_bytes_taken += bytes;
    }
    return 1;
}

s32 transfer_copy_is_running(Transfer *transfer) {
    s32 type = transfer->copy_type;
    DirectTransfer *room = transfer->room;
    u32 target = room->address;
    u32 address;

    if (type == COPY_BY_ROUTINE)
        return room->sectors < 0;
    address = WITHOUT_CACHE_BITS(target);
    if (NEEDS_LOOP(address))
        return transfer_copiers[COPY_IN_LOOP][COPIER_IS_RUNNING]();
    return transfer_copiers[type][COPIER_IS_RUNNING]();
}

/* The source is read once, as a long, because every read of the CD block's data port moves on to new data. */
void copy_odd_bytes(s32 count, u8 *target, s32 *source) {
    s32 last_long;
    s32 i;

    if (count > 0) {
        last_long = *source;
        for (i = 0; i < count; i++)
            *target++ = ((u8 *)&last_long)[i];
    }
}

s32 transfer_get_written(Transfer *transfer) {
    return transfer->written;
}

s32 transfer_room_left(Transfer *transfer) {
    return transfer->target_units * transfer->unit_bytes - transfer->written;
}

/* There is a single room record. The result is 0 while another transfer uses it. */
DirectTransfer *transfer_room_open(Transfer *transfer, s32 bytes) {
    DirectTransfer *room = &file_library_work->room;

    if (room->in_use != 0)
        return 0;
    room->address = transfer->target + transfer->written;
    room->step = 1;
    room->size = bytes;
    room->in_use = 1;
    return room;
}

void transfer_room_close(Transfer *transfer, DirectTransfer *room) {
    transfer->written += room->size;
    room->in_use = 0;
}

void transfer_get_target(Transfer *transfer, s32 *target, s32 *units, s32 *unit_bytes) {
    *target = transfer->target;
    *units = transfer->target_units;
    *unit_bytes = transfer->unit_bytes;
}

void transfer_set_target(Transfer *transfer, void *target, s32 units, s32 unit_bytes) {
    transfer->target = (s32)target;
    transfer->target_units = units;
    transfer->unit_bytes = unit_bytes;
    transfer->written = 0;
}

/* See transfer_start_copy for the callback. */
void transfer_set_routine(FileRecord *file, s32 (*routine)(), void *argument) {
    Transfer *transfer = &file->transfer;

    transfer->routine_argument = argument;
    transfer->routine = routine;
    transfer->copy_type = COPY_BY_ROUTINE;
}
