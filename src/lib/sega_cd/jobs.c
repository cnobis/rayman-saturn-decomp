/* State machines for whatever takes more than one CD block command. requests.c starts a job by setting its stage in
   cd_library_work, and cd_jobs_step advances all jobs that are running.

   A step function falls through as many stages as it can and returns at the first one that has to wait. It returns 0
   when the job is finished, a positive number while it is running, or a CD_ERROR_. *sent counts the commands it has
   sent. */
#include "common.h"
#include "lib/sega_cd.h"

enum {
    CD_JOB_FILTERS,
    CD_JOB_CONNECT,
    CD_JOB_MEASURE,
    CD_JOB_FETCH,
    CD_JOB_DROP,
    CD_JOB_MOVE,
    CD_JOB_LINKS,
    CD_JOB_DIRECTORY,
    CD_JOB_TYPES
};

s32 cd_job_is_idle(u32 type);
s32 cd_job_step(u32 type, s32 *sent);

/* Call this for as long as it returns CD_JOBS_RUNNING. When the limit of cd_jobs_set_limit runs out, cd_jobs_reset
   cancels all jobs and takes back every filter, every partition and the claim on the drive.

   A fatal drive error is only reported by a call that finds no new status report. */
s32 cd_jobs_step(void) {
    CdStatus status;
    s32 sent = 0;
    s32 running = 0;
    s32 type;
    s32 result;

    if (cd_library_work->steps_left != 0 && --cd_library_work->steps_left <= 0) {
        cd_jobs_reset();
        return CD_JOBS_TIMED_OUT;
    }

    if (cd_flag_is_set(CD_FLAG_REPORT) == 1) {
        cd_flags_clear(~CD_FLAG_REPORT);
        cd_drive_get_status(&cd_library_work->status);
        if (cd_library_work->status_callback)
            cd_library_work->status_callback(cd_library_work->status_argument);
    } else {
        cd_drive_get_status(&status);
        if ((status.status & CD_STATUS_MASK) == CD_STATUS_FATAL)
            return CD_JOBS_FATAL;
        cd_library_work->status = status;
    }

    for (type = 0; type < CD_JOB_TYPES; type++) {
        if (cd_job_is_idle(type) == 0) {
            result = cd_job_step(type, &sent);
            if (result < 0)
                return result;
            running += result;
            if (sent > 30)
                return CD_JOBS_RUNNING;
        }
    }
    return running > 0;
}

s32 cd_job_is_idle(u32 type) {
    s32 stage;

    switch (type) {
    case CD_JOB_FILTERS:
        stage = cd_library_work->filter_request_stage;
        break;
    case CD_JOB_CONNECT:
        stage = cd_library_work->drive_filter_stage;
        break;
    case CD_JOB_MEASURE:
        stage = cd_library_work->measure_stage;
        break;
    case CD_JOB_FETCH:
        stage = cd_library_work->fetch_stage;
        break;
    case CD_JOB_DROP:
        stage = cd_library_work->drop_stage;
        break;
    case CD_JOB_MOVE:
        stage = cd_library_work->move_stage;
        break;
    case CD_JOB_LINKS:
        stage = cd_library_work->links_running;
        break;
    case CD_JOB_DIRECTORY:
        stage = cd_library_work->directory_stage;
        break;
    }
    return stage == 0;
}

s32 cd_job_step(u32 type, s32 *sent) {
    s32 result;

    switch (type) {
    case CD_JOB_FILTERS:
        result = cd_filter_requests_step(sent);
        break;
    case CD_JOB_CONNECT:
        result = cd_drive_connect_step(sent);
        break;
    case CD_JOB_MEASURE:
        result = cd_partition_measure_step(sent);
        break;
    case CD_JOB_FETCH:
        result = cd_partition_data_step(sent);
        break;
    case CD_JOB_DROP:
        result = cd_partition_drop_step(sent);
        break;
    case CD_JOB_MOVE:
        result = cd_sectors_move_step(sent);
        break;
    case CD_JOB_LINKS:
        result = cd_filter_links_step(sent);
        break;
    case CD_JOB_DIRECTORY:
        result = cd_directory_change_step(sent);
        break;
    }
    return result;
}

/* 0 removes the limit. */
void cd_jobs_set_limit(s32 steps) {
    cd_library_work->steps_left = steps;
}

s32 cd_jobs_finish(void) {
    s32 result;

    cd_jobs_set_limit(CD_STEP_LIMIT);
    do
        result = cd_jobs_step();
    while (result == CD_JOBS_RUNNING);
    cd_jobs_set_limit(0);
    return result;
}

/* Each queued request takes two commands, or three if it has a range. When the block refuses a command, the remaining
   requests move to the front of the queue, and the stage says which command of the first one comes next. */
s32 cd_filter_requests_step(s32 *sent) {
    s32 i, kept;

    for (i = 0; i < cd_library_work->filter_request_count; i++) {
        if (cd_library_work->filter_request_stage == CD_FILTER_SEND_MODE) {
            if (cd_command_set_filter_mode(cd_library_work->filter_requests[i].filter,
                                           cd_library_work->filter_requests[i].mode) != 0)
                break;
            cd_status_save_first_byte();
            (*sent)++;
            cd_library_work->filter_request_stage = CD_FILTER_SEND_CONDITION;
        }
        if (cd_library_work->filter_request_stage == CD_FILTER_SEND_CONDITION) {
            if (cd_command_set_filter_subheader(cd_library_work->filter_requests[i].filter,
                                                &cd_library_work->filter_requests[i].condition) != 0)
                break;
            cd_status_save_first_byte();
            (*sent)++;
            if (cd_library_work->filter_requests[i].range_length != 0)
                cd_library_work->filter_request_stage = CD_FILTER_SEND_RANGE;
            else
                cd_library_work->filter_request_stage = CD_FILTER_SEND_MODE;
        }
        if (cd_library_work->filter_request_stage == CD_FILTER_SEND_RANGE) {
            if (cd_command_set_filter_range(cd_library_work->filter_requests[i].filter,
                                            cd_library_work->filter_requests[i].range_start,
                                            cd_library_work->filter_requests[i].range_length) != 0)
                break;
            cd_status_save_first_byte();
            (*sent)++;
            cd_library_work->filter_request_stage = CD_FILTER_SEND_MODE;
        }
    }
    if (i >= cd_library_work->filter_request_count)
        cd_library_work->filter_request_count = 0;
    else {
        for (kept = 0; i < cd_library_work->filter_request_count; i++, kept++)
            cd_library_work->filter_requests[kept] = cd_library_work->filter_requests[i];
        cd_library_work->filter_request_count = kept;
    }
    if (cd_flag_is_set(CD_FLAG_SELECTOR_DONE)) {
        if (cd_library_work->filter_request_count == 0)
            cd_library_work->filter_request_stage = 0;
    }
    return cd_library_work->filter_request_count;
}

s32 cd_drive_connect_step(s32 *sent) {
    s32 refused;

    if (cd_library_work->drive_filter_stage == CD_CONNECT_SEND) {
        refused = cd_command_connect_drive(cd_library_work->drive_filter);
        (*sent)++;
        if (refused == 0)
            cd_library_work->drive_filter_stage = CD_CONNECT_WAIT;
        cd_status_save_first_byte();
    }
    if (cd_library_work->drive_filter_stage == CD_CONNECT_WAIT && cd_flag_is_set(CD_FLAG_SELECTOR_DONE))
        cd_library_work->drive_filter_stage = 0;
    return cd_library_work->drive_filter_stage;
}

/* Counts sectors, and has the block add up their bytes if the caller wants them. The block has room for one such sum,
   so busy_partition is set until the result is fetched.

   If the block refuses to start the sum, busy_partition stays set and the job waits for itself until the step limit
   ends it. */
s32 cd_partition_measure_step(s32 *sent) {
    s32 count;
    u32 halfwords;

    if (cd_library_work->measure_stage == CD_MEASURE_COUNT) {
        cd_command_get_sector_count(cd_library_work->measure_partition, &count);
        cd_status_save_first_byte();
        (*sent)++;
        count -= cd_library_work->measure_start;
        count = MIN(count, cd_library_work->measure_limit);
        *cd_library_work->measure_count_out = count;
        if (cd_library_work->measure_bytes_out == 0) {
            cd_library_work->measure_stage = 0;
            return 0;
        }
        if (count <= 0) {
            cd_library_work->measure_stage = 0;
            *cd_library_work->measure_bytes_out = 0;
            return 0;
        }
        cd_library_work->measure_stage = CD_MEASURE_START;
    }
    if (cd_library_work->measure_stage == CD_MEASURE_START) {
        if (cd_library_work->busy_partition != -1)
            return 2;
        cd_library_work->busy_partition = cd_library_work->measure_partition;
        if (cd_command_measure_data(cd_library_work->measure_partition, cd_library_work->measure_start,
                                    *cd_library_work->measure_count_out) != 0)
            return 2;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->measure_stage = CD_MEASURE_QUERY;
    }
    if (cd_library_work->measure_stage == CD_MEASURE_QUERY) {
        if (cd_command_get_measured_data(&halfwords) != 0)
            return 1;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->measure_stage = 0;
        *cd_library_work->measure_bytes_out = halfwords * 2;
        cd_library_work->busy_partition = -1;
        return 0;
    }
    return 1;
}

/* A timeout in cd_transfer_wait_ready closes the transfer, but the job stays in CD_FETCH_WAIT until the step limit runs
   out. */
s32 cd_partition_data_step(s32 *sent) {
    s32 result;

    if (cd_library_work->fetch_stage == CD_FETCH_SEND) {
        result = cd_command_get_sector_data(cd_library_work->fetch_partition, cd_library_work->fetch_start,
                                            cd_library_work->fetch_count);
        if (result != 0)
            return 1;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->fetch_stage = CD_FETCH_WAIT;
    }
    if (cd_library_work->fetch_stage == CD_FETCH_WAIT) {
        result = cd_transfer_wait_ready(CD_TRANSFER_FROM_BLOCK);
        if (result == 0) {
            cd_library_work->fetch_stage = 0;
            return 0;
        }
        return 1;
    }
    return 1;
}

/* Emptying the whole partition has its own command, which ends with a different flag. */
s32 cd_partition_drop_step(s32 *sent) {
    s32 busy = 1;
    s32 result;

    if (cd_library_work->drop_stage == CD_DROP_CHOOSE) {
        if (cd_library_work->drop_start == 0 && cd_library_work->drop_count == CD_ALL_SECTORS) {
            result = cd_command_reset_selector(0, cd_library_work->drop_partition);
            if (result != 0)
                return 1;
            cd_status_save_first_byte();
            (*sent)++;
            cd_library_work->drop_stage = CD_DROP_WAIT_ALL;
        } else if (cd_library_work->drop_count == 0)
            busy = 0;
        else
            cd_library_work->drop_stage = CD_DROP_SEND;
    }
    if (cd_library_work->drop_stage == CD_DROP_SEND) {
        result = cd_command_delete_sector_data(cd_library_work->drop_partition, cd_library_work->drop_start,
                                               cd_library_work->drop_count);
        (*sent)++;
        if (result == 0) {
            cd_library_work->drop_stage = CD_DROP_WAIT;
            cd_status_save_first_byte();
        }
    }
    if (cd_library_work->drop_stage == CD_DROP_WAIT) {
        if (cd_flag_is_set(CD_FLAG_TRANSFER_DONE))
            busy = 0;
    }
    if (cd_library_work->drop_stage == CD_DROP_WAIT_ALL) {
        if (cd_flag_is_set(CD_FLAG_SELECTOR_DONE))
            busy = 0;
    }
    if (busy == 1)
        return 1;
    cd_flags_clear(~CD_FLAG_BUFFER_FULL);
    cd_library_work->drop_stage = 0;
    return 0;
}

/* The move goes through a filter that has to pass every sector, so the filter's mode is set to 0 for the duration. */
s32 cd_sectors_move_step(s32 *sent) {
    s32 result;

    if (cd_library_work->move_stage == CD_MOVE_OPEN_FILTER) {
        cd_command_get_filter_mode(cd_library_work->move_filter, &cd_library_work->move_saved_mode);
        (*sent)++;
        cd_status_save_first_byte();
        result = cd_command_set_filter_mode(cd_library_work->move_filter, 0);
        if (result != 0)
            return 1;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->move_stage = CD_MOVE_SEND;
    }
    if (cd_library_work->move_stage == CD_MOVE_SEND) {
        result = cd_command_move_sector_data(cd_library_work->move_source, cd_library_work->move_start,
                                             cd_library_work->move_count, cd_library_work->move_filter);
        if (result != 0)
            return 1;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->move_stage = CD_MOVE_WAIT;
    }
    if (cd_library_work->move_stage == CD_MOVE_WAIT) {
        if (cd_flag_is_set(CD_FLAG_SECTORS_COPIED))
            cd_library_work->move_stage = CD_MOVE_RESTORE_FILTER;
    }
    if (cd_library_work->move_stage == CD_MOVE_RESTORE_FILTER) {
        result = cd_command_set_filter_mode(cd_library_work->move_filter, cd_library_work->move_saved_mode);
        if (result != 0)
            return 1;
        (*sent)++;
        cd_library_work->move_stage = CD_MOVE_WAIT_FILTER;
    }
    if (cd_library_work->move_stage == CD_MOVE_WAIT_FILTER) {
        if (cd_flag_is_set(CD_FLAG_SELECTOR_DONE) == 1)
            cd_library_work->move_stage = 0;
    }
    return cd_library_work->move_stage;
}

/* The block can only enter a directory whose entry it has loaded. If file_id is not in the loaded range, the entries
   from there on are read first. The check after that has && in place of ||, so it never fails. */
s32 cd_directory_change_step(s32 *sent) {
    CdStatus status;
    s32 start, length, is_end;
    s32 result;

    if (cd_library_work->directory_stage == CD_DIRECTORY_LOOK) {
        result = cd_command_get_file_range(&start, &length, &is_end);
        if (result != 0) {
            cd_library_work->directory_stage = 0;
            *cd_library_work->directory_count_out = -1;
            return CD_ERROR_FILE;
        }
        (*sent)++;
        if ((u16)cd_library_work->directory_file_id <= 1
            || (start <= cd_library_work->directory_file_id
                && cd_library_work->directory_file_id < start + length))
            cd_library_work->directory_stage = CD_DIRECTORY_ENTER;
        else {
            result = cd_command_read_directory(CD_SELECTOR_LIBRARY, cd_library_work->directory_file_id);
            if (result != 0) {
                cd_library_work->directory_stage = 0;
                *cd_library_work->directory_count_out = -1;
                return CD_ERROR_FILE;
            }
            (*sent)++;
            cd_library_work->directory_stage = CD_DIRECTORY_LOAD;
        }
    }
    if (cd_library_work->directory_stage == CD_DIRECTORY_LOAD) {
        if (cd_flag_is_set(CD_FLAG_FILE_DONE)) {
            result = cd_command_get_file_range(&start, &length, &is_end);
            if (result != 0 || (cd_library_work->directory_file_id < start
                                && start + length <= cd_library_work->directory_file_id)) {
                cd_library_work->directory_stage = 0;
                *cd_library_work->directory_count_out = -1;
                return CD_ERROR_FILE;
            }
            cd_library_work->directory_stage = CD_DIRECTORY_ENTER;
        }
    }
    if (cd_library_work->directory_stage == CD_DIRECTORY_ENTER) {
        if (cd_drive_get_status(&status) & CD_FLAG_DISC_CHANGED)
            return CD_ERROR_TRAY_OPEN;
        if ((status.status & CD_STATUS_MASK) == CD_STATUS_NO_DISC)
            return CD_ERROR_NO_DISC;
        result = cd_command_change_directory(cd_library_work->directory_filter,
                                             cd_library_work->directory_file_id);
        if (result != 0)
            return 1;
        cd_status_save_first_byte();
        (*sent)++;
        cd_library_work->directory_stage = CD_DIRECTORY_WAIT;
    }
    if (cd_library_work->directory_stage == CD_DIRECTORY_WAIT) {
        if (cd_flag_is_set(CD_FLAG_FILE_DONE)) {
            cd_library_work->directory_stage = 0;
            result = cd_command_get_file_range(&start, &length, &is_end);
            if (result != 0) {
                cd_library_work->directory_stage = 0;
                *cd_library_work->directory_count_out = -1;
                return CD_ERROR_FILE;
            }
            *cd_library_work->directory_count_out = length;
        }
    }
    return cd_library_work->directory_stage;
}

enum { SET_TRUE_TARGET = 1, SET_FALSE_TARGET = 2 };

/* Requests that are refused stay queued (as in cd_filter_requests_step). */
s32 cd_filter_links_step(s32 *sent) {
    s32 i, kept;
    s32 which, true_target, false_target;

    for (i = 0; i < cd_library_work->link_count; i++) {
        if (cd_library_work->links[i].true_target == CD_LINK_KEEP) {
            which = 0;
            true_target = CD_SELECTOR_NONE;
        } else {
            which = SET_TRUE_TARGET;
            true_target = cd_library_work->links[i].true_target;
        }
        if (cd_library_work->links[i].false_target == CD_LINK_KEEP)
            false_target = CD_SELECTOR_NONE;
        else {
            which |= SET_FALSE_TARGET;
            false_target = cd_library_work->links[i].false_target;
        }
        if (cd_command_set_filter_links(cd_library_work->links[i].filter, which, true_target, false_target) != 0)
            break;
        cd_status_save_first_byte();
        (*sent)++;
    }
    if (i >= cd_library_work->link_count)
        cd_library_work->link_count = 0;
    else {
        for (kept = 0; i < cd_library_work->link_count; i++, kept++) {
            cd_library_work->links[kept].filter = cd_library_work->links[i].filter;
            cd_library_work->links[kept].true_target = cd_library_work->links[i].true_target;
            cd_library_work->links[kept].false_target = cd_library_work->links[i].false_target;
        }
        cd_library_work->link_count = kept;
    }
    if (cd_flag_is_set(CD_FLAG_SELECTOR_DONE)) {
        if (cd_library_work->link_count == 0)
            cd_library_work->links_running = 0;
    }
    return cd_library_work->link_count;
}

s32 cd_flag_is_set(u16 mask) {
    return (cd_flags_read() & mask) != 0;
}

/* Entry 23 of both tables is left alone because cd_drive_init may have reserved it. */
void cd_jobs_reset(void) {
    s32 i;

    for (i = 0; i < CD_SELECTOR_LIBRARY; i++) {
        cd_library_work->partition_taken[i] = 0;
        cd_library_work->filter_taken[i] = 0;
    }
    cd_library_work->claim_taken = 0;
    cd_library_work->busy_partition = -1;
    cd_library_work->claim_ticket = -1;
    cd_library_work->steps_left = 0;
    cd_library_work->status_callback = 0;
    cd_library_work->status_argument = 0;
    cd_library_work->filter_request_count = 0;
    cd_library_work->filter_request_stage = 0;
    cd_library_work->drive_filter_stage = 0;
    cd_library_work->measure_stage = 0;
    cd_library_work->fetch_stage = 0;
    cd_library_work->drop_stage = 0;
    cd_library_work->move_stage = 0;
    cd_library_work->directory_stage = 0;
    cd_library_work->link_count = 0;
    cd_library_work->links_running = 0;
}

void cd_status_save_first_byte(void) {
    CdStatus status;

    cd_status_get_last(&status);
    cd_library_work->status.status = status.status;
}

/* Only the movie player calls this. */
void cd_status_set_callback(void (*routine)(), void *argument) {
    cd_library_work->status_callback = routine;
    cd_library_work->status_argument = argument;
}

/* Returns 1 on a timeout. */
s32 cd_status_wait_report(void) {
    s32 i;

    for (i = 0; i < 24372; i++) {
        if (cd_flags_read() & CD_FLAG_REPORT) {
            cd_flags_clear(~CD_FLAG_REPORT);
            return 0;
        }
    }
    return 1;
}
