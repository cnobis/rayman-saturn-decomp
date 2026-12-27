/* Drive control for a group, and queries about the CD block's buffer */
#include "common.h"
#include "lib/sega_stream.h"

#define PLAY_MODE_KEEPS (-1) /* leaves the play mode unchanged */

s32 stream_drive_position(void) {
    CdStatus status;

    while (cd_command_get_status(&status))
        ;
    return status.sector;
}

/* Bits 0 and 1 are clear in the statuses for busy, seeking and retrying (0, 4 and 8). */
void stream_wait_drive_settled(void) {
    CdStatus status;

    do {
        cd_drive_get_status(&status);
    } while (!(status.status & 3));
}

/* Both results are NO_LIMIT for a file that is not on the disc. */
void stream_range_sectors(DiscFile *range, s32 *first, s32 *last) {
    s32 file_id;
    s32 sector_bytes;
    s32 count;
    s32 last_sector_bytes;
    s32 file_number;
    s32 attributes;

    disc_file_record_read(range, &file_id, first, &sector_bytes, &count, &last_sector_bytes, &file_number,
                          &attributes);
    if (!(attributes & (ATTRIBUTE_VECTOR_FILE | ATTRIBUTE_MEMORY_FILE)))
        *last = *first + count - 1;
    else {
        *first = NO_LIMIT;
        *last = NO_LIMIT;
    }
}

/* Plays from the group's position to the end of its last stream. If the position is already past that, nothing is sent
   and the result is still 0. */
s32 stream_group_play_drive(StreamGroup *group) {
    CdPlaySpan span;
    s32 first;
    s32 last;
    s32 error = 0;
    s32 position = group->position;

    stream_range_sectors(group->last_stream->range, &first, &last);
    if (last >= position) {
        span.start_type = CD_POSITION_SECTOR;
        span.start = position;
        span.length_type = CD_POSITION_SECTOR;
        span.length = last - position + 1;
        span.play_mode = 0;
        error = cd_drive_play(&span, group->claim_ticket);
        if (error == CD_ERROR_TRAY_OPEN)
            error = STREAM_ERROR_TRAY_OPEN;
        else if (error)
            error = STREAM_ERROR_OTHER;
        else {
            stream_library_work->play_start = position;
            stream_library_work->play_end = last;
        }
    }
    return error;
}

s32 stream_group_halt_drive(StreamGroup *group) {
    CdPosition position;
    s32 error;

    position.type = CD_POSITION_UNCHANGED;
    error = cd_drive_seek(&position, group->claim_ticket);
    if (error == CD_ERROR_TRAY_OPEN)
        error = STREAM_ERROR_TRAY_OPEN;
    else if (error)
        error = STREAM_ERROR_OTHER;
    else {
        stream_library_work->play_start = -1;
        stream_library_work->play_end = -1;
    }
    return error;
}

s32 stream_group_continue_drive(StreamGroup *group) {
    CdPlaySpan span;

    span.start_type = CD_POSITION_UNCHANGED;
    span.length_type = CD_POSITION_UNCHANGED;
    span.play_mode = PLAY_MODE_KEEPS;
    if (cd_drive_play(&span, group->claim_ticket))
        return STREAM_ERROR_OTHER;
    return 0;
}

/* Restarts the play at another sector and leaves the end as it was. */
s32 stream_group_seek_drive(StreamGroup *group, s32 sector) {
    CdPlaySpan span;
    s32 error;

    span.start_type = CD_POSITION_SECTOR;
    span.start = sector;
    span.length_type = CD_POSITION_UNCHANGED;
    span.play_mode = 0;
    error = cd_drive_play(&span, group->claim_ticket);
    if (error == CD_ERROR_TRAY_OPEN)
        error = STREAM_ERROR_TRAY_OPEN;
    else if (error)
        error = STREAM_ERROR_OTHER;
    else
        stream_library_work->play_start = sector;
    return error;
}

s32 stream_group_change_play_end(StreamGroup *group, s32 end) {
    CdPlaySpan span;
    s32 error;

    span.start_type = CD_POSITION_SECTOR;
    span.start = stream_library_work->play_start;
    span.length_type = CD_POSITION_SECTOR;
    span.length = end - stream_library_work->play_start + 1;
    span.play_mode = PLAY_MODE_KEEPS;
    error = cd_drive_play(&span, group->claim_ticket);
    if (error == CD_ERROR_TRAY_OPEN)
        error = STREAM_ERROR_TRAY_OPEN;
    else if (error)
        error = STREAM_ERROR_OTHER;
    else
        stream_library_work->play_end = end;
    return error;
}

/* Returns 0 if there are not that many. The comparison ignores sectors that were read but kept in the partition,
   although n includes them. */
s32 stream_range_sector_info(DiscFile *range, s32 n, StreamSectorInfo *out) {
    CdSectorInfo info;

    if (n >= disc_file_held_sectors(range, NO_LIMIT, 0))
        return 0;
    cd_partition_sector_info(range->reading.partition, n, &info);
    out->sector = info.sector;
    out->file_number = info.file_number;
    out->channel = info.channel;
    out->submode = info.submode;
    out->coding_info = info.coding;
    return 1;
}

s32 stream_range_sector_words(DiscFile *range, s32 n) {
    s32 sectors;
    u32 bytes;
    DiscReading *reading = &range->reading;

    cd_partition_measure_request(range->reading.partition, n + reading->used_sectors, 1, &sectors, &bytes);
    cd_jobs_finish();
    return bytes >> 1;
}

void stream_range_drop_sectors(DiscFile *range, s32 start, s32 count) {
    s32 held = disc_file_held_sectors(range, NO_LIMIT, 0);

    if (start + count > held)
        count = held - start;
    if (count > 0)
        cd_partition_drop_request(range->reading.partition, start, count);
}

/* Sends the command to the CD block directly, where disc_file_held_sectors queues a job. Used by
   stream_group_on_drive_event. */
s32 stream_range_buffer_sectors(DiscFile *range) {
    s32 sectors;
    s32 partition = range->reading.partition;

    while (cd_command_get_sector_count(partition, &sectors))
        ;
    return sectors;
}

s32 stream_free_buffer_sectors(void) {
    s32 sectors;
    s32 partitions;
    s32 free_sectors;

    while (cd_command_get_buffer_size(&sectors, &partitions, &free_sectors))
        ;
    return free_sectors;
}

/* Gives up after 0x5F34 polls. stream_release calls this after unlinking a filter and before giving up its partition,
   presumably because a sector may still be in flight. */
void stream_wait_sector_stored(void) {
    s32 i;

    cd_flags_clear(0xFFFF & ~CD_FLAG_SECTOR_STORED);
    for (i = 0; i < 0x5F34; i++) {
        if (cd_flags_read() & CD_FLAG_SECTOR_STORED)
            break;
    }
}
