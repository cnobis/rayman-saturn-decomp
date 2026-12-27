/* Device functions for files on the disc.

   A read claims the drive, sends it to a span of sectors and gives up the claim once the drive has passed the end of
   the span. The CD block stores the sectors in the file's partition meanwhile. FileWork.span_start and span_end
   remember the last span. A later step that wants sectors inside it does not send another play command, because they
   are already on their way. */
#include "common.h"
#include "lib/sega_file.h"

s32 file_sector_bytes(s32 attributes);
s32 cd_drive_can_read(DiscReading *reading, u32 state, s32 *status);
s32 disc_file_next_span(DiscFile *file, s32 *sectors, s32 *status);

/* reserve_last keeps the last filter and partition for the CD block's own reading of directories. */
s32 cd_library_init(s32 reserve_last) {
    s32 result;

    file_library_work->flags &= ~LIBRARY_HAS_DRIVE;
    result = cd_drive_init(&file_library_work->cd, reserve_last);
    if (result == 0)
        file_library_work->flags |= LIBRARY_HAS_DRIVE;
    switch (result) {
    case 0:
        return FILE_OK;
    case CD_ERROR_TRAY_OPEN:
        return FILE_ERROR_TRAY_OPEN;
    case CD_ERROR_NO_DISC:
        return FILE_ERROR_NO_DISC;
    case CD_ERROR_NO_DATA:
        return FILE_ERROR_FORMAT;
    case CD_ERROR_FATAL:
        return FILE_ERROR_FATAL;
    default:
        return FILE_ERROR_READ;
    }
}

/* Returns 1, or 0 on failure. Without an entry the CD block is asked for the file's location. In that case
   entry->attributes still gets read from near address 0.

   main rounds the size of a directory up to whole sectors. The older library does not. */
#ifdef PROGRAM_cpk
s32 disc_file_init(DiscFile *file, DirectoryEntry *entry, s32 id) {
    DiscFileInfo *info = &file->info;
    s32 size;

    if (entry == 0) {
        info->file_id = id;
        if (cd_file_info_get(id, &info->first_sector) != 0)
            return 0;
        size = info->size;
    } else {
        size = entry->size;
        info->file_id = id;
        info->first_sector = entry->first_sector;
        info->size = size;
        info->run_length = entry->run_length;
        info->gap = entry->gap;
        info->file_number = entry->file_number;
        info->attributes = entry->attributes;
    }
    info->sector_bytes = file_sector_bytes(entry->attributes);
    info->sector_count = (u32)(size + SECTOR_BYTES - 1) / SECTOR_BYTES;
    if (info->sector_bytes == 0)
        info->unused_bytes = 0;
    else
        info->unused_bytes = (SECTOR_BYTES - size % SECTOR_BYTES) % SECTOR_BYTES;
    if (disc_file_reader_init(file) == 0)
        return 0;
    file->read_mode = BUFFER_DROPS;
    file->read_state = READ_NOT_STARTED;
    file->sectors_wanted = file->sectors_done = 0;
    file->step_limit = NO_LIMIT;
    return 1;
}
#else
s32 disc_file_init(DiscFile *file, DirectoryEntry *entry, s32 id) {
    DiscFileInfo *info = &file->info;
    s32 size;

    if (entry == 0) {
        info->file_id = id;
        if (cd_file_info_get(id, &info->first_sector) != 0)
            return 0;
        size = info->size;
    } else {
        size = entry->size;
        if (entry->attributes & ATTRIBUTE_DIRECTORY)
            size = (size + SECTOR_BYTES - 1) / SECTOR_BYTES * SECTOR_BYTES;
        info->file_id = id;
        info->first_sector = entry->first_sector;
        info->size = size;
        info->run_length = entry->run_length;
        info->gap = entry->gap;
        info->file_number = entry->file_number;
        info->attributes = entry->attributes;
    }
    info->sector_bytes = file_sector_bytes(entry->attributes);
    info->sector_count = (u32)(size + SECTOR_BYTES - 1) / SECTOR_BYTES;
    if (info->sector_bytes == 0)
        info->unused_bytes = 0;
    else
        info->unused_bytes = (SECTOR_BYTES - size % SECTOR_BYTES) % SECTOR_BYTES;
    if (disc_file_reader_init(file) == 0)
        return 0;
    file->read_mode = BUFFER_DROPS;
    file->read_state = READ_NOT_STARTED;
    file->sectors_wanted = file->sectors_done = 0;
    file->step_limit = NO_LIMIT;
    return 1;
}
#endif

/* The count starts at the file position. Sectors that are already in the partition count as done, except those that
   were read and kept. */
void disc_file_set_wanted_sectors(DiscFile *file, s32 sectors) {
    s32 held;

    file->sectors_wanted = sectors;
    held = disc_file_held_sectors(file, NO_LIMIT, 0);
    if (held < 0)
        held = 0;
    file->sectors_done = held - (&file->reading)->used_sectors; /* file->reading.used_sectors compiles differently */
}

void disc_file_record_read(DiscFile *file, s32 *file_id, s32 *first_sector, s32 *sector_bytes, s32 *sector_count,
                           s32 *last_sector_bytes, s32 *file_number, s32 *attributes) {
    DiscFileInfo *info = &file->info;

    if (file_id)
        *file_id = info->file_id;
    if (first_sector)
        *first_sector = info->first_sector;
    if (file_number)
        *file_number = info->file_number;
    if (sector_bytes)
        *sector_bytes = info->sector_bytes;
    if (sector_count)
        *sector_count = info->sector_count;
    if (attributes)
        *attributes = info->attributes;
    if (last_sector_bytes) {
        if ((info->attributes & (ATTRIBUTE_FORM_1 | ATTRIBUTE_FORM_2)) == (ATTRIBUTE_FORM_1 | ATTRIBUTE_FORM_2))
            *last_sector_bytes = 0;
        else
            *last_sector_bytes = info->sector_bytes - info->unused_bytes;
    }
}

/* Returns a READ_ state. Without the claim on the drive this starts the next span, otherwise it waits for the end of
   the current one. The read is complete when no more sectors are wanted and the drive has passed the last span.

   At the end of a span, main also waits until the CD block has stored a sector or the drive has stopped. The older
   library does not. */
#ifdef PROGRAM_cpk
s32 disc_file_read_step(DiscFile *file) {
    CdPlaySpan span;
    s32 at;
    s32 status;
    s32 sectors;
    DiscReading *reading = &file->reading;
    s32 state;

    state = cd_drive_state(&at, 0);
    if (cd_drive_can_read(reading, state, &status) == 0)
        return status;
    if (disc_file_holds_drive(reading) == 0) {
        if (disc_file_next_span(file, &sectors, &status) == 0)
            return status;
        if (disc_file_claim_drive(reading) == 0)
            return READ_FAILED;
        if (disc_file_connect_drive(reading) == 0)
            return READ_FAILED;
        span.start_type = CD_POSITION_SECTOR;
        span.start = reading->span_start;
        span.length_type = CD_POSITION_SECTOR;
        span.length = reading->span_end - span.start;
        span.play_mode = 0;
        status = cd_drive_play(&span, reading->ticket);
        if (status != 0)
            return READ_FAILED;
        file->sectors_done += sectors;
        file_library_work->span_start = span.start;
        file_library_work->span_end = reading->span_end;
        return READ_STARTED;
    }
    if (reading->span_end > at)
        return READ_GOES_ON;
    disc_file_release_drive(reading);
    if (file->sectors_wanted != file->sectors_done)
        return READ_GOES_ON;
    if (file_library_work->span_end > at)
        return READ_GOES_ON;
    file_library_work->span_start = file_library_work->span_end;
    return READ_COMPLETE;
}
#else
s32 disc_file_read_step(DiscFile *file) {
    CdPlaySpan span;
    s32 at;
    u16 flags;
    s32 status;
    s32 sectors;
    DiscReading *reading = &file->reading;
    s32 state;

    state = cd_drive_state(&at, &flags);
    if (cd_drive_can_read(reading, state, &status) == 0)
        return status;
    if (disc_file_holds_drive(reading) == 0) {
        if (disc_file_next_span(file, &sectors, &status) == 0)
            return status;
        if (disc_file_claim_drive(reading) == 0)
            return READ_FAILED;
        if (disc_file_connect_drive(reading) == 0)
            return READ_FAILED;
        span.start_type = CD_POSITION_SECTOR;
        span.start = reading->span_start;
        span.length_type = CD_POSITION_SECTOR;
        span.length = reading->span_end - span.start;
        span.play_mode = 0;
        status = cd_drive_play(&span, reading->ticket);
        if (status != 0)
            return READ_FAILED;
        file->sectors_done += sectors;
        file_library_work->span_start = span.start;
        file_library_work->span_end = reading->span_end;
        return READ_STARTED;
    }
    if (at < reading->span_end)
        return READ_GOES_ON;
    if (!(flags & CD_FLAG_SECTOR_STORED) && state != DRIVE_RESTS)
        return READ_GOES_ON;
    disc_file_release_drive(reading);
    if (file->sectors_wanted != file->sectors_done)
        return READ_GOES_ON;
    if (file_library_work->span_end > at)
        return READ_GOES_ON;
    file_library_work->span_start = file_library_work->span_end;
    return READ_COMPLETE;
}
#endif

/* stop_drive also empties the partition and pauses the drive, if this file has claimed it. */
void disc_file_read_stop(DiscFile *file, s32 stop_drive) {
    CdPosition position;
    s32 at;
    DiscReading *reading = &file->reading;

    if (stop_drive) {
        file_library_work->span_start = file_library_work->span_end = 0;
        disc_file_drop_held(reading);
        position.type = CD_POSITION_UNCHANGED;
        disc_file_send_drive(reading, &position);
    }
    if (disc_file_holds_drive(reading)) {
        disc_file_release_drive(reading);
        cd_drive_state(&at, 0);
        if (file_library_work->span_end <= at)
            file_library_work->span_start = file_library_work->span_end;
    }
}

/* Resumes the last play command for a file that has claimed the drive. */
s32 disc_file_resume_play(DiscFile *file) {
    CdPlaySpan span;

    if (disc_file_holds_drive(&file->reading) == 0)
        return READ_FAILED;
    span.start_type = CD_POSITION_UNCHANGED;
    span.length_type = CD_POSITION_UNCHANGED;
    span.play_mode = CD_REPEAT_UNCHANGED;
    if (cd_drive_play(&span, file->reading.ticket) == 0)
        return READ_GOES_ON;
    return READ_FAILED;
}

s32 disc_file_tell(DiscFile *file) {
    return disc_file_position(&file->reading);
}

s32 disc_file_seek_from_start(DiscFile *file, s32 sector) {
    return disc_file_seek(file, sector, 0);
}

/* Seeks ahead without reading. Only works if the drive is at rest and unclaimed. */
s32 disc_file_seek_drive(DiscFile *file, s32 sector) {
    CdPosition position;
    s32 result;
    DiscFileInfo *info = &file->info;

    if (cd_drive_state(0, 0))
        return FILE_ERROR_DRIVE_TAKEN;
    if (disc_file_claim_drive(&file->reading) == 0)
        return FILE_ERROR_DRIVE_TAKEN;
    position.type = CD_POSITION_SECTOR;
    position.sector = disc_file_sector_offset(info, sector) + info->first_sector;
    switch (disc_file_send_drive(&file->reading, &position)) {
    case 0:
        result = FILE_OK;
        break;
    case CD_ERROR_NOT_HOLDER:
        result = FILE_ERROR_DRIVE_TAKEN;
        break;
    case CD_ERROR_TRAY_OPEN:
        result = FILE_ERROR_TRAY_OPEN;
        break;
    default:
        result = FILE_ERROR_READ;
        break;
    }
    disc_file_release_drive(&file->reading);
    return result;
}

/* Offset from the file's first sector. This includes the gaps of an interleaved file. */
s32 disc_file_sector_offset(DiscFileInfo *info, s32 sector) {
    s32 run;

    run = info->run_length;
    if (run == 0)
        return sector;
    return sector / run * (info->gap + run) + sector % run;
}

/* A changed disc counts as DRIVE_OPEN. */
s32 cd_drive_state(s32 *sector_out, u16 *flags_out) {
    CdStatus drive;
    u16 flags;

    flags = cd_drive_get_status(&drive);
    if (flags_out)
        *flags_out = flags;
    if (sector_out)
        *sector_out = drive.sector;
    if (flags & CD_FLAG_DISC_CHANGED)
        return DRIVE_OPEN;
    switch (drive.status & CD_STATUS_MASK) {
    case CD_STATUS_PAUSE:
    case CD_STATUS_STANDBY:
        return DRIVE_RESTS;
    case CD_STATUS_BUSY:
    case CD_STATUS_SEEK:
        return DRIVE_MOVES;
    case CD_STATUS_PLAY:
    case CD_STATUS_SCAN:
    case CD_STATUS_RETRY:
        return DRIVE_READS;
    case CD_STATUS_OPEN:
        return DRIVE_OPEN;
    case CD_STATUS_NO_DISC:
        return DRIVE_EMPTY;
    case CD_STATUS_FATAL:
        return DRIVE_BROKEN;
    default:
        return DRIVE_FAILED;
    }
}

/* 0 for a file with sectors of both forms */
s32 file_sector_bytes(s32 attributes) {
    s32 bytes;

    if (attributes & ATTRIBUTE_CD_AUDIO) {
        bytes = AUDIO_SECTOR_BYTES;
    } else if (attributes & ATTRIBUTE_FORM_2) {
        if (attributes & ATTRIBUTE_FORM_1)
            bytes = 0;
        else
            bytes = FORM_2_SECTOR_BYTES;
    } else {
        if (attributes & ATTRIBUTE_FORM_1) /* both branches are the same in the original */
            bytes = SECTOR_BYTES;
        else
            bytes = SECTOR_BYTES;
    }
    return bytes;
}

/* On 0, *status is the reason. When the CD block's buffer is full the drive pauses by itself, so a resting drive needs
   a look at the free sectors. */
s32 cd_drive_can_read(DiscReading *reading, u32 state, s32 *status) {
    switch (state) {
    case DRIVE_RESTS:
        if (cd_buffer_free_sectors() != 0)
            break;
        *status = READ_BUFFER_FULL;
        return 0;
    case DRIVE_READS:
    case DRIVE_MOVES:
        break;
    case DRIVE_OPEN:
        *status = READ_TRAY_OPEN;
        return 0;
    case DRIVE_EMPTY:
        *status = READ_NO_DISC;
        return 0;
    case DRIVE_BROKEN:
        *status = READ_FATAL;
        return 0;
    default:
        *status = READ_FAILED;
        return 0;
    }
    *status = READ_STARTED;
    return 1;
}

/* Finds the next span for the drive. The result is 0 if no play command is needed, either because a partition that
   keeps its sectors already has enough of them or because the last span covers the new one. */
s32 disc_file_next_span(DiscFile *file, s32 *sectors, s32 *status) {
    DiscFileInfo *info = &file->info;
    DiscReading *reading = &file->reading;
    s32 at, held;

    *sectors = file->sectors_wanted - file->sectors_done;
    *sectors = MIN(*sectors, file->step_limit);
    at = disc_file_sector_offset(info, disc_file_position(reading)) + info->first_sector;
    if (file->read_mode == BUFFER_KEEPS) {
        held = disc_file_held_sectors(file, NO_LIMIT, 0);
        if (held < 0)
            held = 0;
        /* Sectors before the last span do not count. */
        if (held > 0 && at < file_library_work->span_start)
            held -= file_library_work->span_start - at;
    } else
        held = 0;
    if (held >= *sectors) {
        file->sectors_done += *sectors;
        if (file->sectors_wanted == file->sectors_done) {
            *status = READ_COMPLETE;
            file_library_work->span_start = file_library_work->span_end;
        } else {
            *status = READ_GOES_ON;
            file_library_work->span_start = at;
        }
        return 0;
    }
    *sectors -= held;
    reading->span_start = at;
    reading->span_end = disc_file_sector_offset(info, disc_file_position(reading) + *sectors) + info->first_sector;
    if (file_library_work->span_start <= reading->span_start && reading->span_start < file_library_work->span_end
        && file_library_work->span_start < reading->span_end && reading->span_end <= file_library_work->span_end) {
        file_library_work->span_start = reading->span_start;
        *status = READ_STARTED;
        return 0;
    }
    return 1;
}
