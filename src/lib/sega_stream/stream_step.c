/* The streams of a group take turns in moving their sectors. A transfer that has started on a piece of the buffer keeps
   its turn until the piece is copied. After that the turn passes to the next stream that has data waiting or can expect
   some. */
#include "common.h"
#include "lib/sega_stream.h"

/* In the CD block's buffer, or in memory for a stream that is not on the disc */
s32 stream_held_sectors(Stream *stream) {
    s32 held;
    s32 error;
    DiscFile *range = stream->range;

    if (range->reading.source_type == FILE_ON_DISC) {
        error = cd_partition_measure_request(range->reading.partition, 0, NO_LIMIT, &held, 0);
        if (error || (error = cd_jobs_finish())) {
            stream_record_cd_error(error);
            return 0;
        }
    } else
        held = transfer_source_held_all(stream->file);
    return held;
}

s32 stream_get_held_sectors(Stream *stream) {
    stream_set_call_number(CALL_GET_HELD_SECTORS);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return -1;
    }
    stream = stream->alias;
    return stream_held_sectors(stream);
}

/* first and last are the stream's sectors on the disc.

   STREAM_RUNS means that the drive may bring more or that held sectors can be copied. STREAM_HELD_UP means that sectors
   are waiting but cannot go out, because the transfer is held, the target is full or the drive has not reached
   transfer_start. A buffer filled up by other streams counts as held up too. */
s32 stream_find_state(Stream *stream, s32 first, s32 last, s32 held) {
    u16 drive_flags;
    s32 position = stream->group->position;
    s32 transfer_start;
    u8 flags;
    Transfer *transfer;

    if ((stream->flags & STREAM_RETIRED) && held == 0)
        return STREAM_FINISHED;
    if (position <= last && stream->range->reading.source_type == FILE_ON_DISC) {
        flags = stream->flags;
        if ((flags & STREAM_STARTED) || !(flags & STREAM_PLAYS_ONCE)) {
            stream_record_drive_error(cd_drive_state(0, &drive_flags));
            if (!(drive_flags & CD_FLAG_BUFFER_FULL))
                return STREAM_RUNS;
            if (held == 0)
                return STREAM_HELD_UP;
        } else
            return STREAM_NOT_STARTED;
    } else if ((stream->flags & STREAM_STARTED) && held == 0)
        return STREAM_FINISHED;
    if (stream->transfer_start == NO_LIMIT)
        transfer_start = stream_group_end_sector(stream->group);
    else
        transfer_start = stream->transfer_start;
    transfer = &stream->file->transfer;
    if (transfer->may_run == 0 || (position >= first && position < transfer_start)
        || stream_target_is_full(stream) == 1)
        return STREAM_HELD_UP;
    return STREAM_RUNS;
}

/* Returns 1 when a copy has finished. */
s32 stream_step_transfer(Stream *stream) {
    s32 copied;
    FileRecord *file = stream->file;

    if ((stream->copy_routine || file->transfer.target) && transfer_room_left(&file->transfer) > 0)
        transfer_advance(file, &copied);
    else
        copied = 0;
    return copied;
}

void stream_group_run_callback(StreamGroup *group) {
    if (group->callback && (group->flags & GROUP_CALLBACK_DUE)) {
        group->callback(group->callback_argument);
        group->flags &= ~GROUP_CALLBACK_DUE;
    }
}

/* Steps the current stream and picks the next one: preferably a stream that runs, otherwise one that is held up.
   *came_round is set when the search passes round_start or the stream keeps its turn. Returns 1 when every stream is
   finished. */
s32 stream_group_step_stream(StreamGroup *group, Stream *round_start, u8 drive_state, s32 *came_round, s32 *state) {
    s32 first;
    s32 last;
    s32 n; /* the stream's old flags, later its held sectors. Two variables would compile differently */
    s32 transfer_start;
    s32 search;
    s32 all_done = 1;
    Stream *turn_start;
    s32 is_found = 0;
    Stream *stream;

    *came_round = 0;
    stream = group->current_stream;
    if (stream->range->reading.source_type == FILE_ON_DISC)
        stream_range_sectors(stream->range, &first, &last);
    else
        first = last = FIRST_SECTOR;
    n = (s8)stream->flags;
    if (stream->transfer_start == NO_LIMIT)
        transfer_start = stream_group_end_sector(group);
    else
        transfer_start = stream->transfer_start;
    if (!(n & STREAM_PAST_START) && group->position > first && group->position >= transfer_start)
        stream->flags |= STREAM_PAST_START;
    if (!(n & STREAM_PAST_END) && group->position > last && group->position >= transfer_start)
        stream->flags |= STREAM_PAST_END;
    if (!(n & STREAM_PAST_END) && (stream->flags & STREAM_PAST_END)) {
        /* No more sectors will arrive, so what is held now is the rest. */
        n = transfer_source_held_all(stream->file);
        transfer_set_sectors(&stream->file->transfer, n);
    } else if (!(n & STREAM_PAST_START) && (stream->flags & STREAM_PAST_START))
        transfer_set_sectors(&stream->file->transfer, NO_LIMIT);
    stream_step_transfer(stream);
    if (stream_source_in_hand(stream) == 1) {
        *came_round = 1;
        *state = stream_find_state(stream, first, last, 1);
        return 0;
    }
    turn_start = stream;
    for (search = 0; search < 2 && is_found != 1; search++) {
        do {
            stream = stream->next;
            if (stream == 0)
                stream = group->first_stream;
            if (stream == round_start)
                *came_round = 1;
            n = transfer_source_held_all(stream->file);
            if (stream->range->reading.source_type == FILE_ON_DISC)
                stream_range_sectors(stream->range, &first, &last);
            else
                first = last = FIRST_SECTOR;
            *state = stream_find_state(stream, first, last, n);
            if (n > 0 || drive_state == DRIVE_READS || drive_state == DRIVE_MOVES) {
                if ((search == 0 && *state == STREAM_RUNS) || (search == 1 && *state == STREAM_HELD_UP)) {
                    all_done = 0;
                    is_found = 1;
                    break;
                }
            }
            if (*state == STREAM_RUNS || *state == STREAM_HELD_UP)
                all_done = 0;
        } while (stream != turn_start);
    }
    group->current_stream = stream;
    if (is_found == 0 && all_done == 0)
        *state = STREAM_RUNS;
    return all_done;
}

/* One round, in which every stream gets a turn. A group with no stream on the disc has no drive to count its passes, so
   that happens here. Returns 1 when all streams are finished. */
s32 stream_group_step_transfers(StreamGroup *group, u8 drive_state) {
    s32 came_round;
    s32 state;
    s32 all_done;
    Stream *round_start;

    if (group->current_stream == 0)
        group->current_stream = group->first_stream;
    round_start = group->current_stream;
    do {
        all_done = stream_group_step_stream(group, round_start, drive_state, &came_round, &state);
    } while (came_round == 0);
    if (state == STREAM_HELD_UP || group->state == STREAM_HELD_UP)
        group->state = state;
    else if (group->first_linked == 0) {
        group->state = state;
        if (state == STREAM_FINISHED) {
            group->play_count++;
            if (group->play_count < group->play_limit)
                group->position = FIRST_SECTOR;
        }
    }
    return all_done;
}

void stream_group_rewind_files(StreamGroup *group) {
    Stream *stream;

    for (stream = group->first_stream; stream; stream = stream->next)
        file_seek(stream->file, 0, FILE_FROM_START);
}

/* Returns the state of the active group. While a group switch is pending the step does nothing else, and returns
   STREAM_GROUP_SWITCHED on completion or the number of the last call before that. */
s32 stream_library_step(void) {
    s32 drive_sector;
    u16 drive_flags;
    s32 drive_state;
    s32 drive_is_done;
    s32 state;
    s32 all_done;
    StreamGroup *group;

    if (stream_pending_switch.routine) {
        if (stream_pending_switch.routine(stream_pending_switch.group) == 1) {
            stream_pending_switch.routine = 0;
            return STREAM_GROUP_SWITCHED;
        }
        return stream_library_work->error.call_number;
    }
    stream_set_call_number(CALL_LIBRARY_STEP);
    group = stream_library_work->active_group;
    if (group && group->first_stream) {
        if (stream_library_work->stepping == 0) {
            stream_library_work->stepping = 1;
            stream_group_run_callback(group);
            drive_state = cd_drive_state(&drive_sector, &drive_flags);
            stream_record_drive_error(drive_state);
            if (stream_library_work->error.code)
                stream_report_error();
            else {
                drive_is_done = stream_group_step_drive(group, drive_sector, stream_group_end_sector(group),
                                                        drive_state);
                all_done = stream_group_step_transfers(group, drive_state);
                if (drive_is_done == 1 && all_done == 1) {
                    group->state = STREAM_FINISHED;
                    stream_group_rewind_files(group);
                }
            }
            stream_library_work->stepping = 0;
        }
        state = group->state;
    } else
        state = STREAM_STOPPED;
    return state;
}

/* Never called. sectors is relative to the start of the stream. A running play is stopped and restarted from there by
   the next step. */
void stream_seek(Stream *stream, s32 sectors) {
    s32 sector; /* first the drive's position, later the start of the stream */
    u16 drive_flags;
    s32 last;
    s32 error;
    StreamGroup *group;

    stream_set_call_number(CALL_SEEK);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    group = stream->group;
    if (stream_library_work->active_group == group) {
        if (group->flags & GROUP_PLAYS) {
            error = stream_group_halt_drive(group);
            if (error)
                stream_record_error(error);
            group->state = STREAM_STOPPED;
        }
        stream_record_drive_error(cd_drive_state(&sector, &drive_flags));
        if (stream_library_work->error.code) {
            stream_report_error();
            return;
        }
        if (sector >= 0)
            group->position = sector;
        group->flags &= ~GROUP_DRIVE_FLAGS;
    }
    stream_group_retire_passed(group);
    stream_group_reset_later_streams(group);
    stream_range_sectors(stream->range, &sector, &last);
    group->position = sector + sectors;
}

/* Never called. */
s32 stream_continue_drive(void) {
    return stream_group_continue_drive(stream_library_work->active_group);
}

/* Never called. A stream also counts as finished if it is held up because the caller stopped its transfer. */
s32 stream_is_finished(Stream *stream) {
    s32 first;
    s32 last;
    s32 held;
    s32 state;
    Transfer *transfer;

    stream_set_call_number(CALL_IS_FINISHED);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    held = stream_held_sectors(stream);
    stream_range_sectors(stream->range, &first, &last);
    state = stream_find_state(stream, first, last, held);
    if (state == STREAM_FINISHED)
        return 1;
    if (state == STREAM_HELD_UP) {
        transfer = &stream->file->transfer;
        if (transfer->may_run == 0)
            return 1;
    }
    return 0;
}

/* For use between two library steps */
s32 stream_transfer_now(Stream *stream) {
    stream_set_call_number(CALL_TRANSFER_NOW);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    return stream_step_transfer(stream);
}
