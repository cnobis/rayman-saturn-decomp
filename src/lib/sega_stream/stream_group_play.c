/* A pass is one continuous play from the group's position to the end of its last stream. Gaps between streams are
   skipped with a seek. The pass is complete when the drive stops beyond the end. Then the group starts over at
   repeat_from until play_limit is reached. */
#include "common.h"
#include "lib/sega_stream.h"

#define REPEAT_FROM_FIRST ((Stream *)-1) /* the first stream that is not retired */

/* Drive commands from stream_group_plan_drive for when there is no sector to seek to */
enum {
    DRIVE_GOES_ON,
    DRIVE_STARTS
};

/* Never called. */
s32 stream_group_has_no_disc(StreamGroup *group) {
    Stream *stream;

    if (group->repeat_from)
        return 0;
    for (stream = group->first_stream; stream; stream = stream->next) {
        if (stream->range->reading.source_type == FILE_ON_DISC)
            return 0;
    }
    return 1;
}

/* Callback of the CD library for drive reports. The group's own callback is only marked as due here and runs in the
   next step. */
void stream_group_on_drive_event(StreamGroup *group) {
    group->flags |= GROUP_DRIVE_REPORTED;
    if (group->callback) {
        if (group->callback_stream == 0) {
            if (stream_free_buffer_sectors() < group->callback_sectors)
                group->flags |= GROUP_CALLBACK_DUE;
        } else if (stream_range_buffer_sectors(group->callback_stream->range) >= group->callback_sectors)
            group->flags |= GROUP_CALLBACK_DUE;
    }
}

void stream_record_drive_error(s32 drive_state) {
    s32 error = 0;

    if (drive_state == DRIVE_OPEN)
        error = STREAM_ERROR_TRAY_OPEN;
    else if (drive_state == DRIVE_EMPTY)
        error = STREAM_ERROR_NO_DISC;
    else if (drive_state == DRIVE_BROKEN)
        error = STREAM_ERROR_DRIVE_BROKEN;
    else if (drive_state == DRIVE_FAILED)
        error = STREAM_ERROR_OTHER;
    if (error)
        stream_record_error(error);
}

/* Returns 1 when group owns the drive, and with group 0 when nobody does. Until the drive has come to rest for the
   previous owner the result is 0, and the pending switch calls again on the next step. */
s32 stream_group_activate(StreamGroup *group) {
    StreamGroup *leaving;
    s32 filter;
    s32 error;
    s32 ticket;
    s32 drive_sector;
    u16 drive_flags;
    Stream *stream;
    s32 drive_state;
    s32 group_end;
    s32 is_done = 1;

    if (stream_library_work->active_group != group) {
        leaving = stream_library_work->active_group;
        if (leaving) {
            drive_state = cd_drive_state(&drive_sector, &drive_flags);
            stream_record_drive_error(drive_state);
            if ((leaving->flags & (GROUP_PLAYS | GROUP_HALTED)) == GROUP_PLAYS) {
                error = stream_group_halt_drive(leaving);
                if (error)
                    stream_record_error(error);
                leaving->flags |= GROUP_HALTED;
            }
            if (leaving->claim_ticket >= 0) {
                cd_drive_release(leaving->claim_ticket);
                leaving->claim_ticket = -1;
                cd_status_set_callback(0, 0);
            }
            if (leaving->state != STREAM_FINISHED)
                leaving->state = STREAM_STOPPED;
            if (drive_state == DRIVE_RESTS) {
                stream = leaving->current_stream;
                if (stream) {
                    transfer_abort(stream->file, -1);
                    transfer_set_stage(&stream->file->transfer, TRANSFER_TAKES_SOURCE);
                }
                if (leaving->flags & GROUP_HALTED) {
                    group_end = stream_group_end_sector(leaving);
                    drive_sector = stream_drive_position();
                    if (leaving->position <= group_end)
                        leaving->position = drive_sector;
                }
                leaving->flags &= ~(GROUP_DRIVE_FLAGS | GROUP_HALTED);
                leaving = 0;
            }
        }
        is_done = 0;
        if (leaving == 0) {
            if (group) {
                if (group->claim_ticket < 0) {
                    ticket = cd_drive_claim();
                    if (ticket >= 0)
                        group->claim_ticket = ticket;
                    cd_status_set_callback(stream_group_on_drive_event, group);
                }
                if (group->claim_ticket >= 0) {
                    if (group->first_linked)
                        filter = group->first_linked->range->reading.filter;
                    else
                        filter = CD_SELECTOR_NONE;
                    cd_drive_connect_request(filter, group->claim_ticket);
                    error = cd_jobs_finish();
                    if (error)
                        stream_record_cd_error(error);
                    group->flags &= ~GROUP_DRIVE_FLAGS;
                } else
                    stream_record_error(STREAM_ERROR_DRIVE_TAKEN);
            }
            stream_library_work->active_group = group;
            is_done = 1;
        }
    }
    return is_done;
}

/* Returns 0 if another switch is pending. */
s32 stream_group_request_switch(StreamGroup *group) {
    StreamSwitch *pending = &stream_pending_switch;

    if (pending->routine)
        return 0;
    stream_set_call_number(CALL_GROUP_SELECT);
    pending->routine = stream_group_activate;
    pending->group = group;
    return 1;
}

/* Blocks until the switch is done. */
s32 stream_group_select(StreamGroup *group) {
    if (stream_group_request_switch(group) == 0)
        return 0;
    while (stream_library_step() != STREAM_GROUP_SWITCHED)
        ;
    return 1;
}

s32 stream_source_in_hand(Stream *stream) {
    Transfer *transfer = &stream->file->transfer;
    s32 is_empty = transfer->source == 0; /* affects code generation */

    return is_empty != 1;
}

/* Never called. */
s32 stream_holds_source(Stream *stream) {
    stream_set_call_number(CALL_HOLDS_SOURCE);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    stream = stream->alias;
    return stream_source_in_hand(stream);
}

void stream_group_reset_later_streams(StreamGroup *group) {
    s32 first;
    s32 last;
    s32 position = group->position;
    Stream *stream;

    for (stream = group->first_stream; stream; stream = stream->next) {
        stream_range_sectors(stream->range, &first, &last);
        if (first > position) {
            stream->file->state = 0;
            stream->flags &= ~STREAM_STARTED;
        }
    }
}

void stream_group_rewind_streams(StreamGroup *group) {
    Stream *stream;

    for (stream = group->first_stream; stream; stream = stream->next) {
        file_seek(stream->file, 0, FILE_FROM_START);
        stream_rewind_transfer(stream);
    }
}

/* stream is where the group repeats from, or 0 for no repeat. A stream with a transfer start of its own is refused with
   0, but limit is still applied. */
s32 stream_group_apply_play(StreamGroup *group, Stream *stream, s32 limit) {
    s32 is_applied = 1;

    if (group->state == STREAM_FINISHED)
        stream_group_rewind_streams(group);
    if (stream == REPEAT_FROM_FIRST) {
        for (stream = group->first_stream; stream; stream = stream->next) {
            if (!(stream->flags & STREAM_RETIRED))
                break;
        }
        group->repeat_from = stream;
        group->flags &= ~GROUP_REPEAT_IS_CHOSEN;
    } else if (stream == 0 || !(stream->flags & STREAM_HAS_TRANSFER_START)) {
        if (stream)
            stream = stream->alias;
        group->repeat_from = stream;
        group->flags |= GROUP_REPEAT_IS_CHOSEN;
    } else
        is_applied = 0;
    group->play_limit = limit;
    group->play_count = 0;
    return is_applied;
}

s32 stream_group_set_play(StreamGroup *group, Stream *repeat_from, s32 limit) {
    stream_set_call_number(CALL_GROUP_SET_PLAY);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (limit < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return 0;
    }
    return stream_group_apply_play(group, repeat_from, limit);
}

/* Streams with their own transfer start count as started from the beginning. */
void stream_group_start_streams(StreamGroup *group) {
    s32 first;
    s32 last;
    s32 position = group->position;
    Stream *stream;

    for (stream = group->first_stream; stream; stream = stream->next) {
        stream_range_sectors(stream->range, &first, &last);
        if ((first >= position && !(stream->flags & STREAM_RETIRED)) || (stream->flags & STREAM_HAS_TRANSFER_START)) {
            stream->flags |= STREAM_STARTED;
            stream->file->state = 1;
        }
    }
}

/* Retires the play-once streams that the drive has passed. If the group would repeat from one of them, it now repeats
   from the first remaining stream. */
void stream_group_retire_passed(StreamGroup *group) {
    s32 first;
    s32 last;
    s32 position = group->position;
    Stream *stream;
    s32 count;
    s32 limit;
    u8 flags;

    for (stream = group->first_linked; stream; stream = stream->next_linked) {
        stream_range_sectors(stream->range, &first, &last);
        if (last >= position)
            continue;
        flags = stream->flags;
        if ((flags & STREAM_STARTED) && (flags & STREAM_PLAYS_ONCE)) {
            stream->flags = flags | STREAM_RETIRED;
            stream_filter_unlink(stream);
            if (group->repeat_from == stream) {
                limit = group->play_limit;
                count = group->play_count;
                stream_group_apply_play(group, REPEAT_FROM_FIRST, limit);
                group->play_count = count;
            }
            if (group->last_stream == stream)
                UNDECLARED(stream_group_find_last)(group);
        }
    }
}

/* Returns the start of the next stream after sector. -1 means that sector belongs to a stream or that none follows. */
s32 stream_group_next_start(StreamGroup *group, s32 sector) {
    s32 first;
    s32 last;
    Stream *stream;

    if (sector < group->position)
        sector = group->position;
    for (stream = group->first_stream; stream; stream = stream->next) {
        if (!(stream->flags & STREAM_RETIRED)) {
            stream_range_sectors(stream->range, &first, &last);
            if (first <= sector && last >= sector)
                return -1;
            if (first > sector)
                return first;
        }
    }
    return -1;
}

s32 stream_group_start_sector(StreamGroup *group) {
    s32 first;
    s32 last;

    stream_range_sectors(group->repeat_from->range, &first, &last);
    return first;
}

void stream_group_clear_passed_flags(StreamGroup *group) {
    Stream *stream;

    for (stream = group->first_linked; stream; stream = stream->next_linked) {
        stream->flags &= ~STREAM_PAST_START;
        stream->flags &= ~STREAM_PAST_END;
    }
}

/* Decides what the drive does next. *next is a sector to seek to or -1. Returns 1 when the last pass is complete. */
s32 stream_group_plan_drive(StreamGroup *group, s32 drive_sector, s32 group_end, s32 drive_state, s32 *next,
                            s32 *command) {
    u16 drive_flags;
    s32 is_finished = 0;
    s32 next_start;

    if (group->play_count == group->play_limit) {
        if (group->position > group_end) {
            *next = -1;
            *command = DRIVE_GOES_ON;
            return 1;
        }
        /* A stream was added beyond the end of the last pass. Taking back the count extends that pass. */
        if (drive_state == DRIVE_RESTS) {
            stream_record_drive_error(cd_drive_state(0, &drive_flags));
            if (drive_sector > stream_library_work->play_end) {
                group->position = stream_drive_position();
                group->play_count--;
            }
        }
    } else if (group->position > group_end && !(group->flags & GROUP_PLAYS)) {
        /* Between two passes: go back to repeat_from, or finish if there is no repeat. */
        if (group->repeat_from == 0) {
            *next = -1;
            *command = DRIVE_GOES_ON;
            return 1;
        }
        group->position = stream_group_start_sector(group);
        stream_group_clear_passed_flags(group);
    }
    if (!(group->flags & GROUP_PLAYS)) {
        if (group->claim_ticket < 0) {
            *next = -1;
            *command = DRIVE_GOES_ON;
        } else {
            next_start = stream_group_next_start(group, group->position);
            *next = next_start;
            if (next_start >= 0)
                group->position = next_start;
            *command = DRIVE_STARTS;
            group->state = STREAM_RUNS;
            *next = -1;
        }
    } else if (group->flags & GROUP_DRIVE_REPORTED) {
        if (drive_sector <= group_end) {
            stream_record_drive_error(cd_drive_state(0, &drive_flags));
            if (drive_state == DRIVE_RESTS && drive_sector > stream_library_work->play_end) {
                /* Stopped at the old end although the group is longer now. The next step plays the rest. */
                group->position = drive_sector;
                group->flags &= ~GROUP_DRIVE_FLAGS;
                *next = -1;
                *command = DRIVE_GOES_ON;
            } else {
                group->position = drive_sector;
                if (!(group->flags & GROUP_NEXT_FOUND)) {
                    *next = stream_group_next_start(group, drive_sector);
                    if (*next >= 0)
                        group->flags |= GROUP_NEXT_FOUND;
                    *command = DRIVE_GOES_ON;
                } else {
                    if (drive_state != DRIVE_MOVES)
                        group->flags &= ~GROUP_NEXT_FOUND;
                    *next = -1;
                    *command = DRIVE_GOES_ON;
                }
            }
        } else if (drive_state == DRIVE_RESTS) {
            /* Stopped beyond the end: one more pass completed. */
            group->position = drive_sector;
            group->flags &= ~GROUP_DRIVE_FLAGS;
            stream_group_retire_passed(group);
            group->play_count++;
            *command = DRIVE_GOES_ON;
            *next = -1;
            if (group->repeat_from == 0 || group->play_count >= group->play_limit)
                is_finished = 1;
        } else {
            *next = -1;
            *command = DRIVE_GOES_ON;
        }
    } else {
        *next = -1;
        *command = DRIVE_GOES_ON;
    }
    return is_finished;
}

s32 stream_group_send_drive(StreamGroup *group, s32 next, s32 group_end, s32 command) {
    s32 error = 0;

    if (next >= 0) {
        error = stream_group_seek_drive(group, next);
        group->position = next;
    } else if (group->position <= group_end && command == DRIVE_STARTS && !(group->flags & GROUP_PLAYS)) {
        stream_group_start_streams(group);
        error = stream_group_play_drive(group);
        if (error == 0)
            group->flags |= GROUP_PLAYS;
    }
    return error;
}

/* Returns 1 when the drive has nothing left to do. A group without streams on the disc never needs it, and its position
   is set beyond everything so that all streams count as passed. */
s32 stream_group_step_drive(StreamGroup *group, s32 drive_sector, s32 group_end, s32 drive_state) {
    s32 next;
    s32 command;
    s32 is_finished;
    s32 error;

    if (group->first_linked == 0) {
        if ((group->state == STREAM_FINISHED || group->state == STREAM_STOPPED) && group->first_stream) {
            stream_group_start_streams(group);
            group->position = NO_LIMIT;
            group->state = STREAM_RUNS;
        }
        return 1;
    }
    is_finished = stream_group_plan_drive(group, drive_sector, group_end, drive_state, &next, &command);
    error = stream_group_send_drive(group, next, group_end, command);
    if (error)
        stream_record_error(error);
    return is_finished;
}
