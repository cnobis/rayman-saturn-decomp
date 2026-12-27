#include "common.h"
#include "lib/sega_stream.h"

#define MOST_SECTORS 0xFFFFF /* practically unlimited, but small enough that the size in bytes fits 32 bits */

/* Units for the size of a target. The two sector units are the data of a form 1 and of a form 2 sector. */
enum {
    UNIT_BYTE = 1,
    UNIT_HALFWORD = 2,
    UNIT_SECTOR = SECTOR_BYTES,
    UNIT_FORM_2_SECTOR = FORM_2_SECTOR_BYTES
};

/* The callback gets its argument, the stream and the number of sectors it may take. It returns how many it copied, or a
   negative value to be called again. */
s32 stream_call_copy_routine(Stream *stream, s32 sectors) {
    return stream->copy_routine(stream->copy_argument, stream, sectors);
}

/* The callback gets the data address from stream_get_source_address. Removing the callback also removes the target, but
   transfer_set_routine leaves the transfer at COPY_BY_ROUTINE, so the caller must set a copy type again before the next
   target. */
void stream_set_copy_routine(Stream *stream, s32 (*routine)(), void *argument) {
    stream_set_call_number(CALL_SET_COPY_ROUTINE);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    stream->copy_routine = routine;
    if (routine == 0) {
        transfer_set_target(&stream->file->transfer, 0, 0, UNIT_SECTOR);
        transfer_set_copy_type(&stream->file->transfer, COPY_IN_LOOP);
        transfer_set_routine(stream->file, 0, 0);
        stream->copy_argument = 0;
    } else {
        transfer_set_target(&stream->file->transfer, 0, MOST_SECTORS, UNIT_SECTOR);
        transfer_set_copy_type(&stream->file->transfer, COPY_BY_ROUTINE);
        transfer_set_routine(stream->file, stream_call_copy_routine, stream);
        stream->copy_argument = argument;
    }
}

/* *step_out is the address increment in longs. It is 0 for a stream on the disc, where everything is read from one
   register of the CD block. The call also makes the CD block get that data ready. */
s32 stream_get_source_address(Stream *stream, s32 *step_out) {
    Transfer *transfer;
    DirectTransfer *source;
    DiscReading *reading;

    stream_set_call_number(CALL_GET_SOURCE_ADDRESS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    transfer = &stream->file->transfer;
    source = transfer->source;
    reading = &stream->range->reading;
    if (reading->source_type == FILE_ON_DISC)
        disc_file_request_data(source, reading);
    *step_out = source->step;
    return source->address;
}

/* Leaves out the padding behind the file's end in its last sector. Only a target in sectors receives it, and only if
   the file's sectors differ in size. */
void stream_apply_target(Stream *stream, void *target, s32 size, s32 unit) {
    DiscFile *range;

    if (unit == UNIT_HALFWORD) {
        size *= 2;
        unit = UNIT_BYTE;
    }
    range = stream->range;
    if (unit == UNIT_BYTE || range->info.sector_bytes)
        range->info.unused_bytes = (SECTOR_BYTES - range->info.size % SECTOR_BYTES) % SECTOR_BYTES;
    else
        range->info.unused_bytes = 0;
    transfer_set_target(&stream->file->transfer, target, size, unit);
}

/* Never called. */
void stream_set_target(Stream *stream, void *target, s32 size, s32 unit) {
    stream_set_call_number(CALL_SET_TARGET);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (size < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    if (unit != UNIT_BYTE && unit != UNIT_HALFWORD && unit != UNIT_SECTOR && unit != UNIT_FORM_2_SECTOR) {
        stream_refuse(STREAM_ERROR_TYPE);
        return;
    }
    stream = stream->alias;
    stream_apply_target(stream, target, size, unit);
}

void stream_rewind_transfer(Stream *stream) {
    s32 target;
    s32 size;
    s32 unit;

    transfer_set_sectors(&stream->file->transfer, NO_LIMIT);
    if (stream->file->transfer.target) {
        transfer_get_target(&stream->file->transfer, &target, &size, &unit);
        transfer_set_target(&stream->file->transfer, (void *)target, size, unit);
    }
}

/* Never called. */
void stream_reset_transfer(Stream *stream) {
    stream_set_call_number(CALL_RESET_TRANSFER);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    stream_rewind_transfer(stream);
}

/* Never called. */
s32 stream_copied_words(Stream *stream) {
    stream_set_call_number(CALL_COPIED_WORDS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    stream = stream->alias;
    return CALLED_AS(u32 (*)(), transfer_get_written)(&stream->file->transfer) >> 1;
}

s32 stream_target_is_full(Stream *stream) {
    if (transfer_room_left(&stream->file->transfer) == 0)
        return 1;
    return 0;
}

/* Never called. */
s32 stream_check_target_full(Stream *stream) {
    stream_set_call_number(CALL_CHECK_TARGET_FULL);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    return stream_target_is_full(stream);
}
