/* Errors, queries and settings of the stream library. Only the functions with a prototype in lib/sega_stream.h are
   used, the others are never called. */
#include "common.h"
#include "lib/sega_stream.h"

#define TRANSFER_RUNS 0x300 /* mode of stream_set_running. Anything else holds the transfer */

void stream_set_call_number(s32 number) {
    stream_library_work->error.call_number = number;
}

/* Only the first error is kept until the next report. */
void stream_record_error(s32 error) {
    s32 *first_error = &stream_library_work->error.code;

    if (*first_error == 0)
        *first_error = error;
}

void stream_report_error(void) {
    StreamWork *work = stream_library_work;
    s32 *first_error = &work->error.code;

    if (work->error.routine && *first_error)
        work->error.routine(work->error.argument, *first_error);
    stream_library_work->error.code = 0;
}

s32 stream_group_count_streams(StreamGroup *group) {
    Stream *stream;
    s32 n = 0;

    stream_set_call_number(CALL_GROUP_COUNT_STREAMS);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    for (stream = group->first_stream; stream; stream = stream->next)
        n++;
    return n;
}

Stream *stream_group_get_stream(StreamGroup *group, s32 n) {
    Stream *stream;
    s32 i;

    stream_set_call_number(CALL_GROUP_GET_STREAM);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (n < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return 0;
    }
    stream = group->first_stream;
    for (i = 0; i < n && stream; i++)
        stream = stream->next;
    return stream;
}

/* With a stream, the callback is due when at least this many of its sectors are in the buffer. Without one it is due
   when fewer than this many sectors of the whole buffer are free. */
void stream_group_set_callback(StreamGroup *group, Stream *stream, s32 sectors, void (*routine)(), void *argument) {
    stream_set_call_number(CALL_GROUP_SET_CALLBACK);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (sectors < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    if (stream)
        stream = stream->alias;
    group->callback_stream = stream;
    group->callback_sectors = sectors;
    group->callback = routine;
    group->callback_argument = argument;
}

/* file_id and partition are -1 if there is none. Fields that the filter does not test are returned as
   STREAM_KEY_ANY. */
StreamGroup *stream_get_info(Stream *stream, s32 *file_id, StreamSpan *span, s32 *partition, StreamKey *key) {
    CdFilterCondition condition;
    s32 sector_bytes;
    s32 last_sector_bytes;
    s32 file_number;
    s32 attributes;
    s32 tests;
    s32 filter;

    stream_set_call_number(CALL_GET_INFO);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    disc_file_record_read(stream->range, file_id, &span->first_sector, &sector_bytes, &span->sector_count,
                          &last_sector_bytes, &file_number, &attributes);
    if (*file_id == STREAM_NO_FILE_ID)
        *file_id = -1;
    if (stream->range->reading.source_type == FILE_ON_DISC) {
        *partition = stream->range->reading.partition;
        filter = stream->range->reading.filter;
        cd_filter_get_settings(filter, &tests, &condition);
        key->file_number = condition.file_number;
        key->channel = condition.channel;
        key->submode_mask = condition.submode_mask;
        key->submode_value = condition.submode;
        key->coding_mask = condition.coding_mask;
        key->coding_value = condition.coding;
    } else {
        tests = 0;
        *partition = -1;
    }
    if (!(tests & FILTER_FILE_NUMBER))
        key->file_number = STREAM_KEY_ANY;
    if (!(tests & FILTER_CHANNEL))
        key->channel = STREAM_KEY_ANY;
    if (!(tests & FILTER_SUBMODE))
        key->submode_mask = key->submode_value = STREAM_KEY_ANY;
    if (!(tests & FILTER_CODING))
        key->coding_mask = key->coding_value = STREAM_KEY_ANY;
    return stream->group;
}

/* If other is 0, the stream's sectors are discarded. */
void stream_set_buffer(Stream *stream, Stream *other) {
    s32 error;
    s32 partition;

    stream_set_call_number(CALL_SET_BUFFER);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    if (other == 0)
        partition = CD_SELECTOR_NONE;
    else {
        other = other->alias;
        partition = other->range->reading.partition;
    }
    stream->range->reading.partition = partition;
    cd_filter_link_add(stream->range->reading.filter, partition, CD_LINK_KEEP);
    error = cd_jobs_finish();
    if (error) {
        stream_record_cd_error(error);
        stream_report_error();
    }
}

/* The next step has to count the target's sectors again, so STREAM_PAST_END is cleared. */
void stream_move_sectors(Stream *stream, s32 start, s32 count, Stream *other) {
    s32 error;

    stream_set_call_number(CALL_MOVE_SECTORS);
    if (stream == 0 || other == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (start < 0 || count < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    stream = stream->alias;
    other = other->alias;
    cd_sectors_move_request(other->range->reading.partition, stream->range->reading.partition, start, count);
    other->flags &= ~STREAM_PAST_END;
    error = cd_jobs_finish();
    if (error) {
        stream_record_cd_error(error);
        stream_report_error();
    }
}

/* A stream that is not on the disc is rewound instead. */
void stream_drop_sectors(Stream *stream, s32 start, s32 count) {
    s32 error;

    stream_set_call_number(CALL_DROP_SECTORS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (start < 0 || count < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    stream = stream->alias;
    transfer_abort(stream->file, 0);
    transfer_set_stage(&stream->file->transfer, TRANSFER_TAKES_SOURCE);
    if (stream->range->reading.source_type == FILE_ON_DISC) {
        stream_range_drop_sectors(stream->range, start, count);
        error = cd_jobs_finish();
        if (error) {
            stream_record_cd_error(error);
            stream_report_error();
        }
    } else
        file_seek(stream->file, 0, FILE_FROM_START);
}

s32 stream_words_in_sectors(Stream *stream, s32 sectors) {
    u32 bytes;

    stream_set_call_number(CALL_WORDS_IN_SECTORS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    if (sectors < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return -1;
    }
    stream = stream->alias;
    transfer_source_held(stream->file, sectors, &bytes);
    return bytes >> 1;
}

/* Returns how many of the held sectors contain the given number of halfwords, or all of them if they fall short. */
s32 stream_sectors_for_words(Stream *stream, s32 words) {
    s32 total = 0;
    s32 held;
    s32 i;

    stream_set_call_number(CALL_SECTORS_FOR_WORDS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    if (words < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return -1;
    }
    stream = stream->alias;
    if (words == 0)
        return 0;
    if (stream->range->reading.source_type == FILE_ON_DISC) {
        held = disc_file_held_sectors(stream->range, NO_LIMIT, 0);
        for (i = 0; i < held; i++) {
            total += stream_range_sector_words(stream->range, i);
            if (total >= words) {
                i++;
                break;
            }
        }
    } else {
        for (i = 1;; i++) {
            held = transfer_source_held(stream->file, i, &total);
            total = (u32)total >> 1;
            if (total >= words)
                break;
            if (i > held) {
                i--;
                break;
            }
        }
    }
    return i;
}

/* From now on, calls that name stream apply to other. Returns 0 if another stream is already an alias of other. */
s32 stream_set_alias(Stream *stream, Stream *other) {
    Stream *each;
    s32 i;

    stream_set_call_number(CALL_SET_ALIAS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (other->in_use == 0)
        return 0;
    for (i = 0, each = stream_library_work->streams; i < stream_library_work->stream_count; i++, each++) {
        if (each->in_use == 1 && each != other && each->alias == other)
            return 0;
    }
    stream->alias = other;
    return 1;
}

void stream_clear_alias(Stream *stream) {
    stream_set_call_number(CALL_CLEAR_ALIAS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream->alias = stream;
}

/* While the transfer is held, sectors pile up in the CD block's buffer. */
void stream_set_running(Stream *stream, s32 mode) {
    stream_set_call_number(CALL_SET_RUNNING);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    if (mode == TRANSFER_RUNS)
        transfer_run(&stream->file->transfer);
    else
        transfer_hold(&stream->file->transfer);
}

void stream_set_step_limit(Stream *stream, s32 sectors) {
    stream_set_call_number(CALL_SET_STEP_LIMIT);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (sectors < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    stream = stream->alias;
    transfer_set_step_limit(&stream->file->transfer, sectors);
}

void stream_set_copy_type(Stream *stream, s32 type) {
    stream_set_call_number(CALL_SET_COPY_TYPE);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (type != COPY_BY_SCU && type != COPY_BY_CPU_CHANNEL_0 && type != COPY_BY_CPU_CHANNEL_1 && type != COPY_IN_LOOP) {
        stream_refuse(STREAM_ERROR_TYPE);
        return;
    }
    stream = stream->alias;
    transfer_set_copy_type(&stream->file->transfer, type);
}

/* Position and subheader of the nth held sector. Returns 0 if there is none. */
s32 stream_get_sector_info(Stream *stream, s32 n, StreamSectorInfo *out) {
    stream_set_call_number(CALL_GET_SECTOR_INFO);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (n < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return 0;
    }
    stream = stream->alias;
    if (stream->range->reading.source_type == FILE_ON_DISC)
        return stream_range_sector_info(stream->range, n, out);
    if (n >= stream_held_sectors(stream))
        return 0;
    out->sector = NO_LIMIT;
    out->file_number = 0;
    out->channel = 0;
    out->submode = 0;
    out->coding_info = 0;
    return 1;
}

s32 stream_group_play_count(StreamGroup *group) {
    stream_set_call_number(CALL_GROUP_PLAY_COUNT);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    return group->play_count;
}

/* *position_out is read from the drive while it plays for this group. */
s32 stream_group_get_state(StreamGroup *group, s32 *position_out) {
    s32 drive_sector;
    u16 flags;

    stream_set_call_number(CALL_GROUP_GET_STATE);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    if (stream_library_work->active_group == group
        && (group->flags & (GROUP_PLAYS | GROUP_DRIVE_REPORTED)) == (GROUP_PLAYS | GROUP_DRIVE_REPORTED)) {
        cd_drive_state(&drive_sector, &flags);
        if (drive_sector >= 0)
            group->position = drive_sector;
    }
    *position_out = group->position;
    return group->state;
}

void stream_set_error_callback(void (*routine)(), void *argument) {
    StreamWork *work = stream_library_work;

    work->error.code = 0;
    work->error.routine = routine;
    work->error.argument = argument;
}

/* Meant for the error callback. stream_report_error clears the error as soon as that returns. */
void stream_get_error_info(StreamError *out) {
    *out = stream_library_work->error;
}
