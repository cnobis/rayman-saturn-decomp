/* Every open file on the disc owns a filter and a partition of the CD block. The filter passes the sectors with the
   file's file number into the partition, where they wait to be copied. */
#include "common.h"
#include "lib/sega_file.h"

/* Returns 0 if the CD block has no filter or partition left, or refuses the setup. */
s32 disc_file_reader_init(DiscFile *file) {
    DiscReading *reading = &file->reading;
    CdFilterCondition condition;
    s32 partition, filter;

    reading->source_type = FILE_ON_DISC;
    reading->filter_mode = 1; /* file number only */
    /* Plain condition.file_number compiles differently. */
    (&condition)->file_number = file->info.file_number;
    (&condition)->channel = 0;
    (&condition)->submode_mask = 0;
    (&condition)->submode = 0;
    (&condition)->coding_mask = 0;
    (&condition)->coding = 0;
    reading->condition = condition;
    reading->ticket = -1;
    reading->used_sectors = 0;
    reading->held_start = 0;
    reading->span_end = 0;
    reading->span_start = 0;
    if (cd_partition_allocate(&partition) != 0)
        return 0;
    reading->partition = partition;
    if (cd_filter_allocate(&filter) != 0) {
        cd_partition_release(partition);
        return 0;
    }
    reading->filter = filter;
    if (cd_filter_request_add(filter, reading->filter_mode, &condition, 0, 0) != 0)
        return 0;
    if (cd_filter_link_add(filter, partition, CD_SELECTOR_NONE) != 0)
        return 0;
    if (cd_jobs_finish() != 0)
        return 0;
    return 1;
}

void disc_file_reader_free(DiscReading *reading) {
    cd_partition_release(reading->partition);
    cd_filter_release(reading->filter);
}

/* Counts from the file position (at most limit). *bytes leaves out the unused end of the file's last sector. */
s32 disc_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes) {
    s32 held, sector_bytes, sector_count, last_sector_bytes;
    DiscReading *reading = &file->reading;

    if (cd_partition_measure_request(reading->partition, reading->used_sectors, limit, &held, bytes))
        return 0;
    if (cd_jobs_finish())
        return 0;
    if (bytes) {
        disc_file_record_read(file, 0, 0, &sector_bytes, &sector_count, &last_sector_bytes, 0, 0);
        if (disc_file_position(reading) + held >= sector_count && last_sector_bytes && held > 0)
            *bytes -= sector_bytes - last_sector_bytes;
    }
    return held;
}

/* Never called. */
s32 file_stub_zero(void) {
    return 0;
}

/* Never called. The older library returns the error, main drops it. */
#ifdef PROGRAM_cpk
s32 disc_file_set_filter(DiscReading *reading, s32 mode, CdFilterCondition *condition) {
    s32 error;

    reading->filter_mode = mode;
    reading->condition = *condition;
    error = cd_filter_request_add(reading->filter, mode, condition, 0, 0);
    if (error)
        return error;
    return cd_jobs_finish();
}
#else
void disc_file_set_filter(DiscReading *reading, s32 mode, CdFilterCondition *condition) {
    reading->filter_mode = mode;
    reading->condition = *condition;
    if (cd_filter_request_add(reading->filter, mode, condition, 0, 0) == 0)
        cd_jobs_finish();
}
#endif

s32 disc_file_drop_held(DiscReading *reading) {
    cd_partition_drop_request(reading->partition, 0, CD_ALL_SECTORS);
    return cd_jobs_finish();
}

s32 disc_file_position(DiscReading *reading) {
    return reading->held_start + reading->used_sectors;
}

/* Moves the file position to sector, or by sector if relative is 1. Returns the new position, or -1 on an error.

   With BUFFER_DROPS the sectors that are skipped get deleted from the partition. An absolute seek deletes everything,
   unless the target is a sector that was read and kept.

   With BUFFER_KEEPS a seek within the held range only changes used_sectors, and a target outside it empties the
   partition. There disc_file_drop_held is taken for a failure when it returns 0, which is success, so such a seek
   returns -1 with the position unchanged.

   The versions also differ in how far ahead a target counts as held: one sector in the older library, held + 1 in
   main. */
#ifdef PROGRAM_cpk
s32 disc_file_seek(DiscFile *file, s32 sector, s32 relative) {
    DiscReading *reading = &file->reading;
    s32 held;

    if (sector < 0)
        sector = 0;
    if (relative == 1) {
        held = sector;
        sector = disc_file_position(reading) + held;
    } else {
        if (disc_file_position(reading) == sector)
            return sector;
        if (cd_partition_measure_request(reading->partition, 0, CD_ALL_SECTORS, &held, 0) != 0)
            return -1;
        if (cd_jobs_finish() != 0)
            return -1;
        if (held < 0)
            held = 0;
    }
    if (file->read_mode == BUFFER_DROPS) {
        if (reading->held_start <= sector && sector < disc_file_position(reading))
            held = sector - reading->held_start;
        if (held > 0) {
            cd_partition_drop_request(reading->partition, 0, held);
            if (cd_jobs_finish() != 0)
                return -1;
        }
        reading->held_start = sector;
        reading->used_sectors = 0;
    } else if (file->read_mode == BUFFER_KEEPS) {
        if (sector < reading->held_start || sector > disc_file_position(reading) + 1) {
            if (disc_file_drop_held(reading) == 0)
                return -1;
            reading->held_start = sector;
        }
        reading->used_sectors = sector - reading->held_start;
    }
    return disc_file_position(reading);
}
#else
s32 disc_file_seek(DiscFile *file, s32 sector, s32 relative) {
    DiscReading *reading = &file->reading;
    s32 held; /* sectors in the partition, or the distance of a relative seek */

    if (sector < 0)
        sector = 0;
    if (relative == 1) {
        held = sector;
        sector = disc_file_position(reading) + held;
    } else {
        if (disc_file_position(reading) == sector)
            return sector;
        if (cd_partition_measure_request(reading->partition, 0, CD_ALL_SECTORS, &held, 0) != 0)
            return -1;
        if (cd_jobs_finish() != 0)
            return -1;
        if (held < 0)
            held = 0;
    }
    if (file->read_mode == BUFFER_DROPS) {
        if (reading->held_start <= sector && sector < disc_file_position(reading))
            held = sector - reading->held_start;
        if (held > 0) {
            cd_partition_drop_request(reading->partition, 0, held);
            if (cd_jobs_finish() != 0)
                return -1;
        }
        reading->held_start = sector;
        reading->used_sectors = 0;
    } else if (file->read_mode == BUFFER_KEEPS) {
        if (sector < reading->held_start || sector > disc_file_position(reading) + held + 1) {
            if (disc_file_drop_held(reading) == 0)
                return -1;
            reading->held_start = sector;
        }
        reading->used_sectors = sector - reading->held_start;
    }
    return disc_file_position(reading);
}
#endif

/* The piece's address is the CD block's data port, so its step is 0. Returns 0 if no data is held or a piece is still
   open. There is a single record for all files on the disc. */
DirectTransfer *disc_file_transfer_open(DiscFile *file, s32 limit) {
    s32 sectors, bytes, sector_bytes, sector_count, last_sector_bytes;
    DiscReading *reading = &file->reading;
    DirectTransfer *piece = &file_library_work->transfer;

    if (piece->in_use != 0)
        return 0;
    if (cd_partition_measure_request(reading->partition, reading->used_sectors, limit, &sectors, &bytes) != 0)
        return 0;
    if (cd_jobs_finish() != 0)
        return 0;
    if (bytes <= 0)
        return 0;
    disc_file_record_read(file, 0, 0, &sector_bytes, &sector_count, &last_sector_bytes, 0, 0);
    if (disc_file_position(reading) + sectors >= sector_count && last_sector_bytes != 0 && sectors > 0)
        bytes -= sector_bytes - last_sector_bytes;
    piece->address = cd_data_address();
    piece->step = 0;
    piece->size = bytes;
    piece->sectors = sectors;
    piece->in_use = 1;
    return piece;
}

/* Opens the CD block's transfer. Returns 1 when the data can be read. */
s32 disc_file_request_data(DirectTransfer *piece, DiscReading *reading) {
    if (cd_partition_data_request(reading->partition, reading->used_sectors, piece->sectors))
        return 0;
    if (cd_jobs_finish())
        return 0;
    return 1;
}

/* Never called. */
s32 file_transfer_stub_zero(void) {
    return 0;
}

/* Moves the position by sectors, or past the whole piece for -1. */
void disc_file_transfer_close(DiscFile *file, DirectTransfer *piece, s32 sectors) {
    u32 halfwords; /* never read */

    cd_partition_data_end(&halfwords);
    if (sectors == -1)
        sectors = piece->sectors;
    disc_file_seek(file, sectors, 1);
    piece->in_use = 0;
}

s32 disc_file_send_drive(DiscReading *reading, CdPosition *position) {
    return cd_drive_seek(position, reading->ticket);
}

s32 disc_file_connect_drive(DiscReading *reading) {
    if (cd_drive_connect_request(reading->filter, reading->ticket))
        return 0;
    if (cd_jobs_finish())
        return 0;
    return 1;
}

s32 disc_file_claim_drive(DiscReading *reading) {
    s32 ticket = cd_drive_claim();

    if (ticket < 0)
        return 0;
    reading->ticket = ticket;
    return 1;
}

s32 disc_file_holds_drive(DiscReading *reading) {
    return cd_drive_is_held(reading->ticket);
}

void disc_file_release_drive(DiscReading *reading) {
    cd_drive_release(reading->ticket);
}
