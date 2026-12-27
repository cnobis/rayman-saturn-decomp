/* Allocation of filters and partitions, the claim on the drive, and the requests that start the jobs in jobs.c. A
   request sets up its job and runs the first step at once. Requests return 0 or a CD_ERROR_. */
#include "common.h"
#include "lib/sega_cd.h"
#include "lib/sega_file.h"

/* In an entry of the table of contents */
#define TRACK_IS_DATA 0x40000000

/* From cd_command_get_session */
typedef union {
    u8 number;
    s32 word;
} Session;

#ifndef PROGRAM_cpk
/* Set by cd_drive_play. The registers may still hold a status report from before the play, so the next
   cd_drive_get_status has to send a command. */
extern s32 cd_status_query_directly;
#endif

s32 cd_partition_drop_is_done(s32 partition);

/* reserve keeps filter and partition 23 for reading directories. A disc whose last session starts with an audio track
   is rejected. The table of contents for that check goes into the file library's sector buffer, so the file library has
   to be set up first. */
s32 cd_drive_init(CdWork *work, s32 reserve) {
    CdStatus status;
    s32 result;
    Session session;
    s32 i;
    s32 is_ready;
    s32 *tracks;

    cd_library_work = work;
#ifndef PROGRAM_cpk
    cd_status_query_directly = 0;
#endif
    cd_jobs_reset();
    if (reserve) {
        cd_library_work->partition_taken[CD_SELECTOR_LIBRARY] = 1;
        cd_library_work->filter_taken[CD_SELECTOR_LIBRARY] = 1;
    } else {
        cd_library_work->partition_taken[CD_SELECTOR_LIBRARY] = 0;
        cd_library_work->filter_taken[CD_SELECTOR_LIBRARY] = 0;
    }

    cd_drive_get_status(&status);
    switch (status.status & CD_STATUS_MASK) {
    case CD_STATUS_OPEN:
        return CD_ERROR_TRAY_OPEN;
    case CD_STATUS_NO_DISC:
        return CD_ERROR_NO_DISC;
    case CD_STATUS_ERROR:
        return CD_ERROR_BLOCK;
    case CD_STATUS_FATAL:
        return CD_ERROR_FATAL;
    }
    if (cd_flags_read() & CD_FLAG_DISC_CHANGED)
        return CD_ERROR_TRAY_OPEN;

    cd_command_abort_file();
    if ((result = cd_command_initialize(0, 0, 4, 15)) != 0)
        return CD_ERROR_START;
    for (i = 0; (result = cd_command_set_sector_length(0, 255)) != 0; i++) {
        if (result != CD_COMMAND_BUSY)
            return CD_ERROR_START;
        if (i > CD_STEP_LIMIT)
            return CD_ERROR_START;
    }
    cd_library_work->steps_left = CD_STEP_LIMIT;
    while (cd_flag_is_set(CD_FLAG_SELECTOR_DONE) == 0) {
        if (--cd_library_work->steps_left == 0)
            return CD_ERROR_START;
    }
    cd_library_work->steps_left = 0;
    cd_flags_clear(~(CD_FLAG_BUFFER_FULL | CD_FLAG_PLAY_ENDED));

    i = 0;
    is_ready = 0;
    while (!is_ready) {
        if (cd_flag_is_set(CD_FLAG_REPORT) == 0)
            continue;
        cd_flags_clear(~CD_FLAG_REPORT);
        i++;
        if (i > 600)
            return CD_ERROR_START;
        cd_drive_get_status(&status);
        switch (status.status & CD_STATUS_MASK) {
        case CD_STATUS_ERROR:
            return CD_ERROR_BLOCK;
        case CD_STATUS_FATAL:
            return CD_ERROR_FATAL;
        case CD_STATUS_PAUSE:
        case CD_STATUS_STANDBY:
            is_ready = 1;
        }
    }

    cd_command_end_transfer((u32 *)&result);
    tracks = (s32 *)file_library_work->sector_buffer;
    if ((result = cd_command_read_contents_table((u16 *)tracks)) != 0)
        return CD_ERROR_START;
    cd_command_get_session(0, &session.word);
    cd_command_get_session(session.number, &session.word);
    if (!(tracks[session.number - 1] & TRACK_IS_DATA))
        return CD_ERROR_NO_DATA;

    result = cd_command_reset_selector(0xFC, CD_SELECTOR_NONE); /* everything */
    cd_library_work->steps_left = CD_STEP_LIMIT;
    while (cd_flag_is_set(CD_FLAG_SELECTOR_DONE) == 0) {
        if (--cd_library_work->steps_left == 0)
            return CD_ERROR_START;
    }
    cd_library_work->steps_left = 0;
    cd_drive_get_status(&cd_library_work->status);
    return 0;
}

s32 cd_filter_allocate(s32 *out) {
    s32 i;

    for (i = 0; i < CD_SELECTOR_COUNT; i++) {
        /* Without the cast this compiles differently. */
        if ((u8)cd_library_work->filter_taken[i] == 0) {
            cd_library_work->filter_taken[i] = 1;
            *out = i;
            return 0;
        }
    }
    *out = -1;
    return CD_ERROR_NO_FILTER;
}

s32 cd_filter_release(u32 filter) {
    if (filter >= CD_SELECTOR_COUNT)
        return CD_ERROR_NUMBER;
    if (cd_library_work->filter_taken[filter] != 1)
        return CD_ERROR_NOT_TAKEN;
    cd_library_work->filter_taken[filter] = 0;
    return 0;
}

s32 cd_partition_allocate(s32 *out) {
    s32 i;

    for (i = 0; i < CD_SELECTOR_COUNT; i++) {
        if (cd_library_work->partition_taken[i] == 0) {
            cd_library_work->partition_taken[i] = 1;
            *out = i;
            return 0;
        }
    }
    *out = -1;
    return CD_ERROR_NO_PARTITION;
}

/* Waits until the partition is empty. */
s32 cd_partition_release(u32 partition) {
    s32 result;

    if (partition >= CD_SELECTOR_COUNT)
        return CD_ERROR_NUMBER;
    if ((s8)cd_library_work->partition_taken[partition] != 1)
        return CD_ERROR_NOT_TAKEN;
    cd_partition_drop_request(partition, 0, CD_ALL_SECTORS);
    cd_jobs_set_limit(CD_STEP_LIMIT);
    for (;;) {
        result = cd_jobs_step();
        if (result == CD_JOBS_TIMED_OUT)
            return CD_ERROR_TIME;
        if (result == CD_JOBS_FATAL)
            return CD_ERROR_FATAL;
        if (cd_partition_drop_is_done(partition) == 1)
            break;
    }
    cd_jobs_set_limit(0);
    cd_library_work->partition_taken[partition] = 0;
    return 0;
}

s32 cd_last_session_start(void) {
    Session session;

    cd_command_get_session(0, &session.word);
    cd_command_get_session(session.number, &session.word);
    return session.word & 0xFFFFFF;
}

/* Returns a ticket. Playing, seeking and connecting the drive require the current one, so a caller that has released
   the drive cannot disturb the next. */
s32 cd_drive_claim(void) {
    if (cd_library_work->claim_taken == 1)
        return CD_ERROR_IN_USE;
    cd_library_work->claim_taken = 1;
    if (++cd_library_work->claim_ticket < 0)
        cd_library_work->claim_ticket = 0;
    return cd_library_work->claim_ticket;
}

s32 cd_drive_release(s32 ticket) {
    if (cd_library_work->claim_taken == 0)
        return CD_ERROR_NOT_TAKEN;
    if (cd_library_work->claim_ticket != ticket)
        return CD_ERROR_NOT_HOLDER;
    cd_library_work->claim_taken = 0;
    return 0;
}

s32 cd_drive_is_held(s32 ticket) {
    if (cd_library_work->claim_taken == 0)
        return 0;
    return cd_library_work->claim_ticket == ticket;
}

/* Up to 24 requests are queued. */
s32 cd_filter_request_add(s32 filter, s32 mode, CdFilterCondition *condition, s32 range_start, s32 range_length) {
    s32 n = cd_library_work->filter_request_count;
    s32 sent;

    if (cd_library_work->filter_taken[filter] != 1)
        return CD_ERROR_NOT_TAKEN;
    if (n >= CD_SELECTOR_COUNT)
        return CD_ERROR_LIST_FULL;
    if (cd_library_work->filter_request_stage == 0)
        cd_library_work->filter_request_stage = CD_FILTER_SEND_MODE;
    cd_library_work->filter_requests[n].filter = filter;
    cd_library_work->filter_requests[n].mode = mode;
    cd_library_work->filter_requests[n].condition = *condition;
    cd_library_work->filter_requests[n].range_start = range_start;
    cd_library_work->filter_requests[n].range_length = range_length;
    cd_library_work->filter_request_count++;
    cd_filter_requests_step(&sent);
    return 0;
}

/* Reads the filter directly without a job. Only the movie player calls this. */
s32 cd_filter_get_settings(s32 filter, s32 *mode, CdFilterCondition *condition) {
    if (cd_command_get_filter_mode(filter, mode) != 0)
        return CD_ERROR_BLOCK;
    if (cd_command_get_filter_subheader(filter, condition) != 0)
        return CD_ERROR_BLOCK;
    cd_status_save_first_byte();
    return 0;
}

s32 cd_drive_connect_request(s32 filter, s32 ticket) {
    s32 sent;

    if (filter != CD_SELECTOR_NONE && cd_library_work->filter_taken[filter] != 1)
        return CD_ERROR_NOT_TAKEN;
    if (cd_library_work->claim_ticket != ticket)
        return CD_ERROR_NOT_HOLDER;
    cd_library_work->drive_filter_stage = CD_CONNECT_SEND;
    cd_library_work->drive_filter = filter;
    cd_drive_connect_step(&sent);
    return 0;
}

#ifdef PROGRAM_cpk
/* The older library does not clear CD_FLAG_SECTOR_STORED and has no cd_status_query_directly. */
s32 cd_drive_play(CdPlaySpan *span, s32 ticket) {
    CdStatus status;

    if (cd_library_work->claim_ticket != ticket)
        return CD_ERROR_NOT_HOLDER;
    if (cd_drive_get_status(&status) & CD_FLAG_DISC_CHANGED)
        return CD_ERROR_TRAY_OPEN;
    if ((status.status & CD_STATUS_MASK) == CD_STATUS_NO_DISC)
        return CD_ERROR_NO_DISC;
    cd_flags_clear(~CD_FLAG_PLAY_ENDED);
    cd_command_play((CdPlay *)span);
    return 0;
}
#else
s32 cd_drive_play(CdPlaySpan *span, s32 ticket) {
    CdStatus status;

    if (cd_library_work->claim_ticket != ticket)
        return CD_ERROR_NOT_HOLDER;
    if (cd_drive_get_status(&status) & CD_FLAG_DISC_CHANGED)
        return CD_ERROR_TRAY_OPEN;
    if ((status.status & CD_STATUS_MASK) == CD_STATUS_NO_DISC)
        return CD_ERROR_NO_DISC;
    cd_flags_clear(~(CD_FLAG_SECTOR_STORED | CD_FLAG_PLAY_ENDED));
    cd_command_play((CdPlay *)span);
    cd_status_query_directly = 1;
    return 0;
}
#endif

/* *count_out gets the number of sectors from start on, at most limit, and *bytes_out their size. bytes_out may be 0. */
s32 cd_partition_measure_request(s32 partition, s32 start, s32 limit, s32 *count_out, s32 *bytes_out) {
    s32 sent;

    if (cd_library_work->measure_stage != 0)
        return CD_ERROR_PENDING;
    cd_library_work->measure_stage = CD_MEASURE_COUNT;
    cd_library_work->measure_partition = partition;
    cd_library_work->measure_start = start;
    cd_library_work->measure_limit = limit;
    cd_library_work->unk_37C = 0;
    cd_library_work->measure_count_out = count_out;
    cd_library_work->measure_bytes_out = bytes_out;
    cd_partition_measure_step(&sent);
    return 0;
}

/* Once the job is done, the data can be read at cd_data_address. The caller then has to call cd_partition_data_end. */
s32 cd_partition_data_request(s32 partition, s32 start, s32 count) {
    s32 sent;

    if (cd_library_work->fetch_stage != 0)
        return CD_ERROR_PENDING;
    if (cd_library_work->busy_partition != -1)
        return CD_ERROR_IN_USE;
    cd_library_work->busy_partition = partition;
    cd_library_work->fetch_stage = CD_FETCH_SEND;
    cd_library_work->fetch_partition = partition;
    cd_library_work->fetch_start = start;
    cd_library_work->fetch_count = count;
    cd_partition_data_step(&sent);
    return 0;
}

s32 cd_partition_data_end(u32 *halfwords) {
    s32 result;

    if (cd_library_work->busy_partition == -1)
        return CD_ERROR_NOT_TAKEN;
    result = cd_command_end_transfer(halfwords);
    cd_library_work->busy_partition = -1;
    if (result != 0)
        return CD_ERROR_BLOCK;
    cd_status_save_first_byte();
    return 0;
}

s32 cd_partition_drop_request(s32 partition, s32 start, s32 count) {
    s32 sent;

    if (cd_library_work->drop_stage != 0)
        return CD_ERROR_PENDING;
    if (cd_library_work->busy_partition == partition)
        return CD_ERROR_IN_USE;
    cd_library_work->drop_stage = CD_DROP_CHOOSE;
    cd_library_work->drop_partition = partition;
    cd_library_work->drop_start = start;
    cd_library_work->drop_count = count;
    cd_partition_drop_step(&sent);
    return 0;
}

s32 cd_partition_drop_is_done(s32 partition) {
    if (cd_library_work->drop_stage != 0 && cd_library_work->drop_partition == partition)
        return 0;
    return 1;
}

/* Returns the HIRQ flags. A drive with a fatal error is stopped, followed by a wait for two reports. status is tested
   for 0 once and then dereferenced anyway. */
#ifdef PROGRAM_cpk
u16 cd_drive_get_status(CdStatus *status) {
    CdPosition position;
    u16 flags;

    if (status) {
        if (cd_status_read_report(status))
            cd_command_get_status(status);
    }
    flags = cd_flags_read();
    if ((status->status & CD_STATUS_MASK) == CD_STATUS_FATAL && !(flags & CD_FLAG_DISC_CHANGED)) {
        position.type = CD_POSITION_DEFAULT;
        cd_command_seek(&position);
        cd_status_wait_report();
        cd_status_wait_report();
    }
    return flags;
}
#else
u16 cd_drive_get_status(CdStatus *status) {
    CdPosition position;
    u16 flags;
    s32 failed;

    if (status) {
        if (cd_status_query_directly == 1) {
            failed = CD_COMMAND_NO_REPORT;
            cd_status_query_directly = 0;
        } else
            failed = cd_status_read_report(status);
        if (failed)
            cd_command_get_status(status);
    }
    flags = cd_flags_read();
    if ((status->status & CD_STATUS_MASK) == CD_STATUS_FATAL && !(flags & CD_FLAG_DISC_CHANGED)) {
        position.type = CD_POSITION_DEFAULT;
        cd_command_seek(&position);
        cd_status_wait_report();
        cd_status_wait_report();
    }
    return flags;
}
#endif

s32 cd_drive_seek(CdPosition *position, s32 ticket) {
    CdStatus status;

    if (cd_library_work->claim_ticket != ticket)
        return CD_ERROR_NOT_HOLDER;
    if (cd_drive_get_status(&status) & CD_FLAG_DISC_CHANGED)
        return CD_ERROR_TRAY_OPEN;
    if ((status.status & CD_STATUS_MASK) == CD_STATUS_NO_DISC)
        return CD_ERROR_NO_DISC;
    cd_command_seek(position);
    return 0;
}

/* source is a partition, but its allocation is looked up in filter_taken. That is only right for callers who allocate a
   filter and a partition of the same number together. Only the movie player calls this. */
s32 cd_sectors_move_request(s32 filter, s32 source, s32 start, s32 count) {
    s32 sent;

    if (cd_library_work->filter_taken[filter] == 0 || cd_library_work->filter_taken[source] == 0)
        return CD_ERROR_NOT_TAKEN;
    if (cd_library_work->move_stage != 0)
        return CD_ERROR_PENDING;
    cd_library_work->move_stage = CD_MOVE_OPEN_FILTER;
    cd_library_work->move_filter = filter;
    cd_library_work->move_source = source;
    cd_library_work->move_start = start;
    cd_library_work->move_count = count;
    cd_sectors_move_step(&sent);
    return 0;
}

/* Never called. */
s32 cd_sectors_move_is_done(void) {
    if (cd_library_work->move_stage != 0)
        return 0;
    return 1;
}

/* Only the movie player calls this. */
s32 cd_partition_sector_info(s32 partition, s32 position, CdSectorInfo *info) {
    if ((u32)partition >= CD_SELECTOR_COUNT)
        return CD_ERROR_NUMBER;
    if (cd_library_work->partition_taken[partition] == 0)
        return CD_ERROR_NOT_TAKEN;
    if (cd_command_get_sector_info(partition, position, info) != 0)
        return CD_ERROR_BLOCK;
    cd_status_save_first_byte();
    return 0;
}

/* file_id is an id in the current directory, or CD_ROOT_DIRECTORY. The block reads through the filter and the partition
   of the same number, so both must be allocated. *count_out gets the number of entries the block has loaded, or -1. */
s32 cd_directory_change_request(s32 file_id, s32 filter, s32 *count_out) {
    s32 sent;

    if (cd_library_work->filter_taken[filter] != 1 || (s8)cd_library_work->partition_taken[filter] != 1)
        return CD_ERROR_IN_USE;
    if (cd_library_work->directory_stage != 0)
        return CD_ERROR_PENDING;
    if (file_id == CD_ROOT_DIRECTORY)
        cd_library_work->directory_stage = CD_DIRECTORY_ENTER;
    else
        cd_library_work->directory_stage = CD_DIRECTORY_LOOK;
    cd_library_work->directory_file_id = file_id;
    cd_library_work->directory_filter = filter;
    cd_library_work->directory_count_out = count_out;
    cd_directory_change_step(&sent);
    return 0;
}

#define IS_FILTER(n) ((n) != CD_SELECTOR_NONE && (n) != CD_LINK_KEEP)

/* true_target is a partition, false_target a filter. CD_LINK_KEEP is accepted for false_target only, although
   cd_filter_links_step handles it for both. */
s32 cd_filter_link_add(u32 filter, u32 true_target, u32 false_target) {
    s32 n;
    s32 sent;

    n = cd_library_work->link_count;
    if ((IS_FILTER(filter) && filter >= CD_SELECTOR_COUNT) || true_target >= CD_SELECTOR_COUNT
        || (IS_FILTER(false_target) && false_target >= CD_SELECTOR_COUNT))
        return CD_ERROR_NUMBER;
    if (IS_FILTER(filter) && cd_library_work->filter_taken[filter] != 1)
        return CD_ERROR_NOT_TAKEN;
    if (IS_FILTER(false_target) && cd_library_work->filter_taken[false_target] != 1)
        return CD_ERROR_NOT_TAKEN;
    if ((s8)cd_library_work->partition_taken[true_target] != 1)
        return CD_ERROR_NOT_TAKEN;
    if (n >= CD_SELECTOR_COUNT)
        return CD_ERROR_LIST_FULL;
    if (cd_library_work->links_running == 0)
        cd_library_work->links_running = 1;
    cd_library_work->links[n].filter = filter;
    cd_library_work->links[n].true_target = true_target;
    cd_library_work->links[n].false_target = false_target;
    cd_library_work->link_count++;
    cd_filter_links_step(&sent);
    return 0;
}

/* The block has only part of a directory loaded. If file_id is outside of it, the entries from there on are loaded, and
   the wait for that has no timeout. The range check afterwards has || in place of &&, so it never fails. */
s32 cd_file_info_get(s32 file_id, void *entry) {
    s32 start;
    s32 length;
    s32 is_end;

    if (cd_command_get_file_range(&start, &length, &is_end))
        return CD_ERROR_FILE;
    if (!(file_id >= start && start + length > file_id)) {
        if (cd_command_read_directory(CD_SELECTOR_LIBRARY, file_id))
            return CD_ERROR_FILE;
        while (cd_flag_is_set(CD_FLAG_FILE_DONE) == 0)
            ;
        if (cd_command_get_file_range(&start, &length, &is_end))
            return CD_ERROR_FILE;
        if (!(file_id >= start || start + length > file_id))
            return CD_ERROR_FILE;
    }
    if (cd_command_get_file_info(file_id, entry))
        return CD_ERROR_FILE;
    if (is_end && start + length - 1 == file_id)
        ((DirectoryEntry *)entry)->attributes |= ATTRIBUTE_LAST;
    cd_status_save_first_byte();
    return 0;
}

/* Returns a CD_ERROR_ on failure. */
s32 cd_buffer_free_sectors(void) {
    s32 sectors;
    s32 partitions;
    s32 free_sectors;

    if (cd_command_get_buffer_size(&sectors, &partitions, &free_sectors))
        return CD_ERROR_BLOCK;
    cd_status_save_first_byte();
    return free_sectors;
}
