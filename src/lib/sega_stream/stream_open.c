/* Each stream on the disc takes a filter and a partition of the CD block. The stream's key is programmed into the
   filter. The filters of a group are chained in the order of opening: the drive feeds the first one, and a sector that
   fails a filter is passed to the next. */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_stream.h"

/* stream_setup compiles differently if this is a plain statement. */
#define SET_FLAG(STREAM, FLAG) \
    do { \
        (STREAM)->flags |= (FLAG); \
    } while (0)

/* The groups and streams are in the same block of memory behind the StreamWork. */
void stream_work_init(s32 groups, s32 streams, StreamWork *memory) {
    StreamWork *work;

    stream_library_work = memory;
    libc_memset(memory, 0, sizeof(StreamWork) + groups * sizeof(StreamGroup) + streams * sizeof(Stream));
    work = stream_library_work;
    work->groups = (StreamGroup *)(work + 1);
    work->group_count = groups;
    work->streams = (Stream *)(work->groups + groups);
    work->stream_count = streams;
    work->play_start = -1;
    work->play_end = -1;
    work->stepping = 0;
    stream_pending_switch.routine = 0;
    stream_pending_switch.group = 0;
    work->error.code = 0;
    work->error.call_number = CALL_NONE;
    work->error.routine = 0;
    work->error.argument = 0;
}

StreamGroup *stream_group_allocate(void) {
    StreamGroup *group;
    s32 i;

    for (i = 0, group = stream_library_work->groups; i < stream_library_work->group_count; i++, group++) {
        if (group->in_use == 0) {
            group->first_stream = 0;
            group->first_linked = 0;
            group->repeat_from = 0;
            group->last_stream = 0;
            group->current_stream = 0;
            group->position = FIRST_SECTOR;
            group->state = STREAM_STOPPED;
            group->callback_stream = 0;
            group->callback_sectors = 0;
            group->callback = 0;
            group->callback_argument = 0;
            group->play_limit = NO_LIMIT;
            group->play_count = 0;
            group->claim_ticket = -1;
            group->flags = 0;
            group->in_use = 1;
            return group;
        }
    }
    return 0;
}

/* The record stays free until stream_setup sets in_use. */
Stream *stream_find_free(void) {
    Stream *stream;
    s32 i;

    for (i = 0, stream = stream_library_work->streams; i < stream_library_work->stream_count; i++, stream++) {
        if (stream->in_use == 0)
            return stream;
    }
    return 0;
}

s32 stream_group_end_sector(StreamGroup *group) {
    s32 first;
    s32 last;

    if (group->last_stream == 0)
        return FIRST_SECTOR;
    stream_range_sectors(group->last_stream->range, &first, &last);
    return last;
}

/* Translates an error of the CD library to a STREAM_ERROR. */
void stream_record_cd_error(s32 error) {
    switch (error) {
    case CD_ERROR_TIME:
        error = STREAM_ERROR_TIME;
        break;
    case CD_ERROR_TRAY_OPEN:
        error = STREAM_ERROR_TRAY_OPEN;
        break;
    case CD_ERROR_NO_DISC:
        error = STREAM_ERROR_NO_DISC;
        break;
    case CD_ERROR_FATAL:
        error = STREAM_ERROR_DRIVE_BROKEN;
        break;
    default:
        error = STREAM_ERROR_OTHER;
        break;
    }
    stream_record_error(error);
}

/* Inserts the stream in disc order and appends its filter to the chain. Returns 0 if the CD block refuses the
   filter. */
s32 stream_group_insert(StreamGroup *group, Stream *stream, u8 flags) {
    s32 first;
    s32 last;
    s32 other_first;
    s32 group_end; /* also the ends of the other streams in the loop. Two variables would compile differently */
    Stream **link;
    Stream *before;
    s32 error;

    stream_range_sectors(stream->range, &first, &last);
    for (link = &group->first_stream; *link; link = &(*link)->next) {
        stream_range_sectors((*link)->range, &other_first, &group_end);
        if (first < other_first)
            break;
    }
    stream->next = *link;
    *link = stream;
    if (stream->range->reading.source_type == FILE_ON_DISC) {
        group_end = stream_group_end_sector(group);
        if (last > group_end)
            group->last_stream = stream;
        before = 0;
        for (link = &group->first_linked; *link; link = &(*link)->next_linked)
            before = *link;
        cd_filter_link_add(stream->range->reading.filter, stream->range->reading.partition, CD_SELECTOR_NONE);
        if (before)
            cd_filter_link_add(before->range->reading.filter, before->range->reading.partition,
                               stream->range->reading.partition);
        else if (group->claim_ticket >= 0)
            cd_drive_connect_request(stream->range->reading.filter, group->claim_ticket);
        *link = stream;
        stream->next_linked = 0;
        error = cd_jobs_finish();
        if (error) {
            stream_record_cd_error(error);
            return 0;
        }
    }
    if (!(group->flags & GROUP_REPEAT_IS_CHOSEN) && !(flags & STREAM_HAS_TRANSFER_START)
        && stream == group->first_stream)
        group->repeat_from = stream;
    return 1;
}

s32 stream_key_mask(StreamKey *key) {
    s32 tests = FILTER_RANGE;

    if (key->file_number != STREAM_KEY_ANY)
        tests |= FILTER_FILE_NUMBER;
    if (key->channel != STREAM_KEY_ANY)
        tests |= FILTER_CHANNEL;
    if (key->submode_mask != STREAM_KEY_ANY)
        tests |= FILTER_SUBMODE;
    if (key->coding_mask != STREAM_KEY_ANY)
        tests |= FILTER_CODING;
    return tests;
}

s32 stream_key_to_filter(StreamKey *key, DirectoryEntry *unused_entry, CdFilterCondition *condition) {
    condition->file_number = key->file_number;
    condition->channel = key->channel;
    condition->submode_mask = key->submode_mask;
    condition->submode = key->submode_value;
    condition->coding_mask = key->coding_mask;
    condition->coding = key->coding_value;
    return stream_key_mask(key);
}

/* Returns 0 if the CD block refuses the filter. For an interleaved file the sector range includes the gaps.

   If the group is already playing and the new stream ends last, the running play is extended, but only while the drive
   is more than 10 sectors away from the old end. */
Stream *stream_setup(Stream *stream, StreamGroup *group, FileRecord *file, DirectoryEntry *entry, StreamKey *key,
                     u8 flags) {
    CdFilterCondition condition;
    s32 first;
    s32 last;
    s32 drive_sector;
    DiscFile *range = &file->disc;
    DiscFileInfo *info = &range->info;
    s32 tests;
    s32 error;

    range->info.sector_count = disc_file_sector_offset(&range->info, range->info.sector_count);
    range->info.unused_bytes = 0;
    stream->group = group;
    stream->alias = stream;
    stream->file = file;
    stream->range = range;
    stream->copy_routine = 0;
    stream->copy_argument = 0;
    stream->flags = flags;
    stream_range_sectors(range, &first, &last);
    if ((group->flags & GROUP_PLAYS) && first >= group->position)
        SET_FLAG(stream, STREAM_STARTED);
    stream->in_use = 1;
    transfer_set_stage(&file->transfer, TRANSFER_ENDED);
    stream->transfer_start = FIRST_SECTOR;
    if (stream->range->reading.source_type == FILE_ON_DISC) {
        tests = stream_key_to_filter(key, entry, &condition);
        cd_filter_request_add(range->reading.filter, tests, &condition, info->first_sector, info->sector_count);
        error = cd_jobs_finish();
        if (error) {
            stream_record_cd_error(error);
            return 0;
        }
        disc_file_set_wanted_sectors(range, NO_LIMIT);
    }
    if (stream_group_insert(group, stream, flags) == 0)
        return 0;
    if ((group->flags & (GROUP_PLAYS | GROUP_NEXT_FOUND)) == GROUP_PLAYS && group->last_stream == stream) {
        cd_drive_state(&drive_sector, 0);
        if (drive_sector < stream_library_work->play_end - 10) {
            error = stream_group_change_play_end(group, last);
            if (error)
                stream_record_error(error);
        }
    }
    return stream;
}

void stream_group_free(StreamGroup *group) {
    group->first_stream = 0;
    group->first_linked = 0;
    group->in_use = 0;
}

/* Returns 0 if the CD block refuses. */
s32 stream_filter_unlink(Stream *stream) {
    StreamGroup *group;
    Stream *before;
    Stream **link;
    s32 next_filter;
    s32 error;

    if (stream->range->reading.source_type != FILE_ON_DISC)
        return 1;
    group = stream->group;
    before = 0;
    for (link = &group->first_linked; *link; link = &(*link)->next_linked) {
        if (*link == stream)
            break;
        before = *link;
    }
    if (*link == 0)
        return 1;
    *link = stream->next_linked;
    if (*link == 0)
        next_filter = CD_SELECTOR_NONE;
    else
        next_filter = (*link)->range->reading.filter;
    if (before == 0)
        cd_drive_connect_request(next_filter, group->claim_ticket);
    else
        cd_filter_link_add(before->range->reading.filter, before->range->reading.partition, next_filter);
    error = cd_jobs_finish();
    if (error == 0)
        return 1;
    stream_record_cd_error(error);
    return 0;
}

s32 stream_detach(Stream *stream) {
    Stream **link;
    s32 unlinked = 1;

    if (stream->in_use == 1) {
        stream->in_use = 0;
        if (stream->group == 0)
            return; /* The missing return value is in the original. */
        for (link = &stream->group->first_stream; *link; link = &(*link)->next) {
            if (*link == stream)
                break;
        }
        if (*link)
            *link = stream->next;
        unlinked = stream_filter_unlink(stream);
        stream->group = 0;
    }
    return unlinked;
}

void stream_group_find_last(StreamGroup *group) {
    s32 first;
    s32 last;
    s32 group_end = FIRST_SECTOR;
    Stream *found = 0;
    Stream *stream;

    for (stream = group->first_linked; stream; stream = stream->next_linked) {
        if (stream->range->reading.source_type == FILE_ON_DISC) {
            stream_range_sectors(stream->range, &first, &last);
            if (group_end < last) {
                group_end = last;
                found = stream;
            }
        }
    }
    group->last_stream = found;
}

/* work must have room for the groups and streams too (see StreamWork). */
s32 stream_library_init(s32 groups, s32 streams, StreamWork *work) {
    if (work == 0)
        return 0;
    stream_work_init(groups, streams, work);
    return 1;
}

StreamGroup *stream_group_create(void) {
    StreamGroup *group;

    stream_set_call_number(CALL_GROUP_CREATE);
    group = stream_group_allocate();
    if (group == 0) /* redundant, but affects code generation */
        return 0;
    return group;
}

/* Closing a stream does not stop the group. The next stream takes over the turn and, if necessary, the role of
   repeat_from, and the running play is shortened. The drive only stops if this was the group's last stream on the
   disc. */
void stream_release(Stream *stream) {
    StreamGroup *group = stream->group;
    s32 first;
    s32 last;
    Stream *other;
    s32 error;

    if (stream->in_use == 1) {
        if (stream == group->repeat_from) {
            for (other = group->first_stream; other; other = other->next) {
                if (other != stream && !(other->flags & STREAM_HAS_TRANSFER_START))
                    break;
            }
            group->repeat_from = other;
            group->flags &= ~GROUP_REPEAT_IS_CHOSEN;
        }
        if (stream == group->current_stream) {
            transfer_abort(stream->file, -1);
            transfer_set_stage(&stream->file->transfer, TRANSFER_TAKES_SOURCE);
            group->current_stream = stream->next;
            if (group->current_stream == 0)
                group->current_stream = group->first_stream;
            if (group->current_stream == stream)
                group->current_stream = 0;
        }
        /* stream_set_buffer may have changed the partition. The file library always allocates a filter and a partition
           with the same number, so the original can be restored from the filter. */
        stream->range->reading.partition = stream->range->reading.filter;
        stream_detach(stream);
        if (group->flags & GROUP_PLAYS)
            stream_wait_sector_stored();
        file_close(stream->file);
    }
    if (stream == group->last_stream) {
        stream_group_find_last(group);
        if (group->last_stream && (group->flags & GROUP_PLAYS)) {
            stream_range_sectors(group->last_stream->range, &first, &last);
            error = stream_group_change_play_end(group, last);
            if (error)
                stream_record_error(error);
        }
    }
    if (group->first_linked == 0 && (group->flags & GROUP_PLAYS)) {
        error = stream_group_halt_drive(group);
        if (error) {
            stream_record_error(error);
            return;
        }
        stream_group_retire_passed(group);
        group->play_count++;
        group->position = FIRST_SECTOR;
        group->state = STREAM_STOPPED;
        group->flags &= ~GROUP_DRIVE_FLAGS;
    }
}

/* Never called. */
void stream_group_destroy(StreamGroup *group) {
    Stream *stream;

    stream_set_call_number(CALL_GROUP_DESTROY);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    while ((stream = group->first_stream) != 0)
        stream_release(stream);
    if (group->claim_ticket >= 0) {
        stream_library_work->active_group = 0;
        cd_drive_release(group->claim_ticket);
        group->claim_ticket = -1;
        cd_status_set_callback(0, 0);
        stream_wait_drive_settled();
    }
    stream_group_free(group);
    if (stream_library_work->error.code)
        stream_report_error();
}

/* A file that is not on the disc is read completely before this returns. */
Stream *stream_open_entry(StreamGroup *group, DirectoryEntry *entry, s32 file_id, StreamKey *key, u8 flags) {
    s32 sectors;
    s32 mode;
    s32 done;
    Stream *stream;
    FileRecord *file;
    Stream *opened;

    stream = stream_find_free();
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_ROOM);
        return 0;
    }
    file = file_record_allocate();
    if (file == 0) {
        stream_detach(stream);
        stream_refuse(STREAM_ERROR_NO_ROOM);
        return 0;
    }
    file = file_record_init(file, entry, file_id);
    opened = stream_setup(stream, group, file, entry, key, flags);
    if (opened == 0) {
        stream_report_error();
        return 0;
    }
    if (flags & STREAM_HAS_TRANSFER_START)
        file_set_buffer_mode(file, BUFFER_KEEPS);
    if (stream->range->reading.source_type != FILE_ON_DISC) {
        file_get_size(file, 0, &sectors, 0);
        file_buffering_start(file, sectors);
        do {
            file_read_step(file);
            file_read_progress(file, &mode, &done);
        } while (done < sectors);
    }
    opened->file->mode = FILE_READS;
    opened->file->state = 1;
    transfer_run(&file->transfer);
    return opened;
}

/* The file number in the directory entry overrides the one in the key. */
Stream *stream_open_by_id(StreamGroup *group, s32 file_id, StreamKey *wanted, u8 flags) {
    DirectoryEntry entry;
    StreamKey key;
    s32 error;

    error = file_get_directory_entry(file_id, &entry);
    if (error == 0) {
        key = *wanted;
        key.file_number = entry.file_number;
        return stream_open_entry(group, &entry, file_id, &key, flags);
    }
    stream_refuse(error);
    return 0;
}

Stream *stream_open_file(StreamGroup *group, s32 file_id, StreamKey *key, s32 mode) {
    u8 flags;

    stream_set_call_number(CALL_OPEN_FILE);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (mode == OPEN_TO_PLAY_ONCE)
        flags = STREAM_PLAYS_ONCE;
    else if (mode == OPEN_TO_REPEAT)
        flags = 0;
    else {
        stream_refuse(STREAM_ERROR_TYPE);
        return 0;
    }
    return stream_open_by_id(group, file_id, key, flags);
}

/* Never called. */
Stream *stream_open_sectors(StreamGroup *group, StreamSpan *span, StreamKey *key, s32 mode) {
    DirectoryEntry entry;
    u8 flags;

    stream_set_call_number(CALL_OPEN_SECTORS);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (span->first_sector < FIRST_SECTOR || span->sector_count < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return 0;
    }
    entry.first_sector = span->first_sector;
    entry.size = span->sector_count * SECTOR_BYTES;
    entry.file_number = key->file_number;
    entry.attributes = 0;
    entry.run_length = 1;
    entry.gap = 0;
    if (mode == OPEN_TO_PLAY_ONCE)
        flags = STREAM_PLAYS_ONCE;
    else if (mode == OPEN_TO_REPEAT)
        flags = 0;
    else {
        stream_refuse(STREAM_ERROR_TYPE);
        return 0;
    }
    return stream_open_entry(group, &entry, STREAM_NO_FILE_ID, key, flags);
}

/* Holds the data back until the drive has reached transfer_start. */
void stream_restart_transfer_at(Stream *stream, s32 transfer_start) {
    if (stream->flags & STREAM_HAS_TRANSFER_START)
        file_seek(stream->file, 0, FILE_FROM_START);
    transfer_set_stage(&stream->file->transfer, TRANSFER_TAKES_SOURCE);
    stream->transfer_start = transfer_start;
}

/* Never called. */
void stream_set_transfer_start(Stream *stream, s32 transfer_start) {
    stream_set_call_number(CALL_SET_START);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    if (transfer_start < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return;
    }
    stream = stream->alias;
    stream_restart_transfer_at(stream, transfer_start);
}

/* Never called. */
Stream *stream_open_with_transfer_start(StreamGroup *group, s32 file_id, StreamKey *key, s32 transfer_start) {
    Stream *stream;

    stream_set_call_number(CALL_OPEN_AT);
    if (group == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return 0;
    }
    if (transfer_start < 0) {
        stream_refuse(STREAM_ERROR_NEGATIVE);
        return 0;
    }
    stream = stream_open_by_id(group, file_id, key, STREAM_HAS_TRANSFER_START | STREAM_PLAYS_ONCE);
    if (stream == 0)
        return 0;
    stream_restart_transfer_at(stream, transfer_start);
    return stream;
}

/* The check for 0 reports the error but does not return. */
void stream_close(Stream *stream) {
    stream_set_call_number(CALL_CLOSE);
    if (stream == 0)
        stream_refuse(STREAM_ERROR_NO_HANDLE);
    stream = stream->alias;
    stream_release(stream);
    if (stream_library_work->error.code)
        stream_report_error();
}

/* Never called. */
void stream_set_key(Stream *stream, StreamKey *key) {
    CdFilterCondition condition;
    s32 tests;
    s32 error;

    stream_set_call_number(CALL_SET_KEY);
    if (stream == 0) {
        stream_refuse(STREAM_ERROR_NO_HANDLE);
        return;
    }
    stream = stream->alias;
    if (stream->range->reading.source_type != FILE_ON_DISC)
        return;
    condition.file_number = key->file_number;
    condition.channel = key->channel;
    condition.submode_mask = key->submode_mask;
    condition.submode = key->submode_value;
    condition.coding_mask = key->coding_mask;
    condition.coding = key->coding_value;
    tests = stream_key_mask(key);
    cd_filter_request_add(stream->range->reading.filter, tests, &condition, stream->range->info.first_sector,
                          stream->range->info.sector_count);
    error = cd_jobs_finish();
    if (error) {
        stream_record_cd_error(error);
        stream_report_error();
    }
}
