/* Sega's CD library: one function for each command of the CD block, and jobs that need several commands.

   The CD block reads ahead into a buffer of 200 sectors. Each sector from the drive goes to a filter, which can test
   its FAD and its subheader. A sector that passes is stored in the filter's partition, any other goes on to the next
   filter or is dropped. There are 24 filters and 24 partitions.

   Sector numbers are FADs throughout. The movie player has an older version of the library than main. */
#ifndef LIB_SEGA_CD_H
#define LIB_SEGA_CD_H

#include "types.h"

#define CD_HIRQ (*(volatile u16 *)0x25890008) /* HIRQ. Writing 0 clears a flag, writing 1 leaves it */
#define CD_HIRQ_MASK (*(volatile u16 *)0x2589000C)
#define CD_CR1 (*(volatile u16 *)0x25890018)  /* command and response. A write to CR4 sends the command */
#define CD_CR2 (*(volatile u16 *)0x2589001C)
#define CD_CR3 (*(volatile u16 *)0x25890020)
#define CD_CR4 (*(volatile u16 *)0x25890024)
#define CD_DATA (*(volatile u16 *)0x25898000)

/* CD_HIRQ with the manual's names. The block sets a flag and the program clears it. */
enum {
    CD_FLAG_ANSWERED = 0x0001,       /* CMOK: the response is ready, the next command may follow */
    CD_FLAG_DATA_READY = 0x0002,     /* DRDY */
    CD_FLAG_SECTOR_STORED = 0x0004,  /* CSCT */
    CD_FLAG_BUFFER_FULL = 0x0008,    /* BFUL */
    CD_FLAG_PLAY_ENDED = 0x0010,     /* PEND */
    CD_FLAG_DISC_CHANGED = 0x0020,   /* DCHG (also set when the lid opens) */
    CD_FLAG_SELECTOR_DONE = 0x0040,  /* ESEL: filter, partition, sum and search commands */
    CD_FLAG_TRANSFER_DONE = 0x0080,  /* EHST: get, take, put and delete sectors */
    CD_FLAG_SECTORS_COPIED = 0x0100, /* ECPY: copy and move sectors */
    CD_FLAG_FILE_DONE = 0x0200,      /* EFLS: directory and file commands */
    CD_FLAG_REPORT = 0x0400,         /* SCDQ: a new status report */
    CD_FLAG_MPEG_DONE = 0x0800       /* MPED */
};

/* Drive status (the low four bits of a status byte) */
enum {
    CD_STATUS_BUSY,    /* changing from one state to another */
    CD_STATUS_PAUSE,
    CD_STATUS_STANDBY, /* the disc is not spinning */
    CD_STATUS_PLAY,
    CD_STATUS_SEEK,
    CD_STATUS_SCAN,
    CD_STATUS_OPEN,
    CD_STATUS_NO_DISC,
    CD_STATUS_RETRY,
    CD_STATUS_ERROR,
    CD_STATUS_FATAL,

    CD_STATUS_MASK = 15,
    CD_STATUS_IS_REPORT = 0x20, /* set in periodic reports, clear in command responses */
    CD_STATUS_WAIT = 0x80,      /* the block is busy, repeat the command */
    CD_STATUS_REJECTED = 0xFF   /* the whole byte */
};

/* Errors of a single command */
enum {
    CD_COMMAND_BUSY = -1,         /* a flag that the command needs is still clear */
    CD_COMMAND_NOT_ANSWERED = -2, /* the previous command has no response yet */
    CD_COMMAND_NO_ANSWER = -3,    /* timeout */
    CD_COMMAND_PUT_ENDED = -4,    /* a put ended before any data was written */
    CD_COMMAND_REJECTED = -5,
    CD_COMMAND_WAIT = -6,
    CD_COMMAND_WRONG_COUNT = -7,  /* halfwords read and halfwords counted by the block differ */
    CD_COMMAND_NO_REPORT = -8
};

/* Errors of requests and jobs */
enum {
    CD_ERROR_PENDING = -1,    /* the previous job of this type is still running */
    CD_ERROR_START = -2,
    CD_ERROR_NO_FILTER = -3,
    CD_ERROR_NO_PARTITION = -4,
    CD_ERROR_IN_USE = -5,
    CD_ERROR_NUMBER = -6,     /* no such filter or partition */
    CD_ERROR_NOT_TAKEN = -7,
    CD_ERROR_LIST_FULL = -8,
    CD_ERROR_NOT_HOLDER = -9, /* wrong ticket (see cd_drive_claim) */
    CD_ERROR_BLOCK = -10,
    CD_ERROR_FILE = -11,
    CD_ERROR_TIME = -12,
    CD_ERROR_TRAY_OPEN = -13,
    CD_ERROR_NO_DISC = -14,
    CD_ERROR_NO_DATA = -15,   /* the last session starts with an audio track */
    CD_ERROR_FATAL = -16
};

/* Results of cd_jobs_step and cd_jobs_finish. An error of a job is returned as its negative CD_ERROR_. */
enum { CD_JOBS_DONE, CD_JOBS_RUNNING, CD_JOBS_FATAL, CD_JOBS_TIMED_OUT };

enum {
    CD_SELECTOR_COUNT = 24,
    CD_SELECTOR_LIBRARY = 23, /* reserved for reading directories */
    CD_SELECTOR_NONE = 255,   /* instead of a filter: drops the sectors */
    CD_LINK_KEEP = -2         /* instead of a target: leaves it unchanged */
};

enum { CD_TRANSFER_FROM_BLOCK, CD_TRANSFER_TO_BLOCK };

enum {
    CD_ALL_SECTORS = 0xFFFF,
    CD_ROOT_DIRECTORY = 0xFFFFFF /* instead of a file id */
};

/* Steps of a job, or polls in a loop, before the library gives up */
enum { CD_STEP_LIMIT = 0x30000 };

/* The first byte is the command's opcode, or the drive status in a response. */
typedef union {
    u8 b[8];
    u16 h[4];
    u32 l[2];
} CdCommand;

/* While the position is unknown, position is -1 and sector is 0xFFFFFF. */
typedef struct {
    u8 status;
    union {
        s32 all;
        struct {
            u8 repeats;    /* how often the span was repeated. Bit 7 is set while reading data */
            u8 track_type; /* control byte from the table of contents */
            u8 track;
            u8 index;
        } part;
    } position;
    s32 sector;
} CdStatus;

/* A buffered sector and its subheader */
typedef struct {
    s32 sector;
    u8 file_number;
    u8 channel;
    u8 submode;
    u8 coding;
} CdSectorInfo;

/* Types of a position */
enum {
    CD_POSITION_DEFAULT,  /* start or end of the disc. A seek to it stops the drive */
    CD_POSITION_SECTOR,
    CD_POSITION_TRACK,
    CD_POSITION_UNCHANGED /* the span of the last play command. A seek to it pauses the drive where it is */
};

typedef struct {
    s32 type;
    s32 sector; /* for a track, the first two bytes are track and index */
} CdPosition;

/* A play command by track. The modes are CD_POSITION_. */
typedef struct {
    s32 start_mode;
    u8 start_track;
    u8 start_index;
    u8 start_pad[2];
    s32 end_mode;
    u8 end_track;
    u8 end_index;
    u8 end_pad[2];
    u8 repeat; /* repetitions or CD_REPEAT_. With bit 7 set there is no seek to the start */
} CdPlay;

enum {
    CD_REPEAT_ENDLESSLY = 15,
    CD_REPEAT_UNCHANGED = 255 /* keeps the previous count, and does not seek */
};

/* The same command by sector. The end is given as a length. */
typedef struct {
    s32 start_type;
    s32 start;
    s32 length_type;
    s32 length;
    u8 play_mode; /* repeat of CdPlay */
} CdPlaySpan;

/* Subheader test of a filter. submode and coding are masked before the comparison. The size of this struct is 8 in main
   and 6 in the movie player, since the two compilers pad it differently. */
typedef struct {
    u8 file_number;
    u8 channel;
    u8 submode_mask;
    u8 submode;
    u8 coding_mask;
    u8 coding;
} CdFilterCondition;

typedef struct {
    u8 filter;
    u8 mode;          /* FILTER_ in sega_stream.h, 0 lets every sector pass */
    CdFilterCondition condition;
    s32 range_start;
    s32 range_length; /* 0 for no range */
} CdFilterRequest;

typedef struct {
    s32 filter;
    s32 true_target;  /* partition for sectors that pass */
    s32 false_target; /* next filter for the others */
} CdFilterLink;

/* Stages of the jobs in jobs.c. An idle job is in stage 0. */
enum { CD_FILTER_SEND_MODE = 1, CD_FILTER_SEND_CONDITION, CD_FILTER_SEND_RANGE };
enum { CD_CONNECT_SEND = 1, CD_CONNECT_WAIT };
enum { CD_MEASURE_COUNT = 1, CD_MEASURE_START, CD_MEASURE_QUERY };
enum { CD_FETCH_SEND = 1, CD_FETCH_WAIT };
enum { CD_DROP_CHOOSE = 1, CD_DROP_SEND, CD_DROP_WAIT, CD_DROP_WAIT_ALL };
enum { CD_MOVE_OPEN_FILTER = 1, CD_MOVE_SEND, CD_MOVE_WAIT, CD_MOVE_RESTORE_FILTER, CD_MOVE_WAIT_FILTER };
enum { CD_DIRECTORY_LOOK = 1, CD_DIRECTORY_LOAD, CD_DIRECTORY_ENTER, CD_DIRECTORY_WAIT };

typedef struct {
    u8 partition_taken[CD_SELECTOR_COUNT];
    s8 filter_taken[CD_SELECTOR_COUNT];
    s32 claim_taken;
    s32 busy_partition;     /* measured or transferred at the moment (-1 for none) */
    s32 claim_ticket;       /* counts up with each claim */
    s32 steps_left;         /* 0 for no limit */
    CdStatus status;
    void (*status_callback)();
    void *status_argument;
    s32 filter_request_count;
    s32 filter_request_stage;
    CdFilterRequest filter_requests[CD_SELECTOR_COUNT];
    s32 link_count;
    s32 links_running;
    CdFilterLink links[CD_SELECTOR_COUNT];
    s32 drive_filter_stage;
    s32 drive_filter;
    s32 measure_stage;
    s32 measure_partition;
    s32 measure_start;
    s32 measure_limit;
    s32 unk_37C;            /* never read */
    s32 *measure_count_out;
    s32 *measure_bytes_out; /* may be 0 */
    s32 fetch_stage;
    s32 fetch_partition;
    s32 fetch_start;
    s32 fetch_count;
    s32 drop_stage;
    s32 drop_partition;
    s32 drop_start;
    s32 drop_count;
    s32 move_stage;
    s32 move_filter;
    s32 move_source;
    s32 move_start;
    s32 move_count;
    s32 move_saved_mode;    /* restored after the move */
    s32 directory_stage;
    s16 directory_file_id;
    s16 directory_filter;
    s32 *directory_count_out;
} CdWork;

extern CdWork *cd_library_work;

/* Used by leave_or_reset.c. Only main has it. */
extern CdStatus cd_drive_status;

/* lib/sega_cd/basic_commands.c */
s32 cd_command_get_status(CdStatus *status);
s32 cd_status_get_last(CdStatus *status);
s32 cd_status_read_report(CdStatus *status);
s32 cd_command_read_contents_table(u16 *to);
void cd_command_get_session(s32 session, s32 *out);
s32 cd_command_initialize(s32 flags, s32 standby_time, s32 correction, s32 retries);
s32 cd_transfer_wait_ready(s32 to_block);
s32 cd_command_end_transfer(u32 *halfwords);

/* lib/sega_cd/play_commands.c */
s32 cd_command_play(CdPlay *play);
s32 cd_command_seek(CdPosition *position);

/* lib/sega_cd/command_send.c */
void cd_command_clear(CdCommand *command);
s32 cd_command_query(s32 mask, CdCommand *command, CdCommand *response);
s32 cd_command_run(s32 mask, CdCommand *command);
s32 cd_command_send(s32 mask, CdCommand *command, CdCommand *response, s32 is_status);
void cd_status_copy_last(CdStatus *to);
void cd_status_unpack(CdCommand *response, CdStatus *status);

/* lib/sega_cd/registers.c */
s32 cd_data_address(void);
u16 cd_flags_read(void);
void cd_flags_clear(u16 mask);
void cd_flags_write(u16 mask);
void cd_flags_reset(void);
void cd_flags_seen_set(u16 mask);
s32 cd_read_halfwords(s32 count, u16 *to);
s32 cd_exchange_guarded(s32 mask, CdCommand *command, CdCommand *response);
s32 cd_flags_wait(u16 mask, u16 *flags_out);
void cd_command_registers_read(CdCommand *response);

/* lib/sega_cd/requests.c */
s32 cd_drive_init(CdWork *work, s32 reserve);
s32 cd_filter_allocate(s32 *out);
s32 cd_filter_release(u32 filter);
s32 cd_partition_allocate(s32 *out);
s32 cd_partition_release(u32 partition);
s32 cd_last_session_start(void);
s32 cd_drive_claim(void);
s32 cd_drive_release(s32 ticket);
s32 cd_drive_is_held(s32 ticket);
s32 cd_filter_request_add(s32 filter, s32 mode, CdFilterCondition *condition, s32 range_start, s32 range_length);
s32 cd_filter_get_settings(s32 filter, s32 *mode, CdFilterCondition *condition);
s32 cd_drive_connect_request(s32 filter, s32 ticket);
s32 cd_drive_play(CdPlaySpan *span, s32 ticket);
s32 cd_partition_measure_request(s32 partition, s32 start, s32 limit, s32 *count_out, s32 *bytes_out);
s32 cd_partition_data_request(s32 partition, s32 start, s32 count);
s32 cd_partition_data_end(u32 *halfwords);
s32 cd_partition_drop_request(s32 partition, s32 start, s32 count);
u16 cd_drive_get_status(CdStatus *status);
s32 cd_drive_seek(CdPosition *position, s32 ticket);
s32 cd_sectors_move_request(s32 filter, s32 source, s32 start, s32 count);
s32 cd_partition_sector_info(s32 partition, s32 position, CdSectorInfo *info);
s32 cd_directory_change_request(s32 file_id, s32 filter, s32 *count_out);
s32 cd_filter_link_add(u32 filter, u32 true_target, u32 false_target);
s32 cd_file_info_get(s32 file_id, void *entry);
s32 cd_buffer_free_sectors(void);

/* lib/sega_cd/jobs.c */
s32 cd_jobs_step(void);
void cd_jobs_set_limit(s32 steps);
s32 cd_jobs_finish(void);
s32 cd_filter_requests_step(s32 *sent);
s32 cd_drive_connect_step(s32 *sent);
s32 cd_partition_measure_step(s32 *sent);
s32 cd_partition_data_step(s32 *sent);
s32 cd_partition_drop_step(s32 *sent);
s32 cd_sectors_move_step(s32 *sent);
s32 cd_directory_change_step(s32 *sent);
s32 cd_filter_links_step(s32 *sent);
s32 cd_flag_is_set(u16 mask);
void cd_jobs_reset(void);
void cd_status_save_first_byte(void);
void cd_status_set_callback(void (*routine)(), void *argument);
s32 cd_status_wait_report(void);

/* lib/sega_cd/data_commands.c */
s32 cd_command_change_directory(s32 filter, s32 file_id);
s32 cd_command_read_directory(s32 filter, s32 file_id);
s32 cd_command_get_file_range(s32 *start, s32 *length, s32 *is_end);
s32 cd_command_get_file_info(s32 file_id, u16 *to);
s32 cd_command_read_file(s32 filter, s32 file_id, s32 first_sector);
s32 cd_command_abort_file(void);
s32 cd_command_set_sector_length(s32 get_length, s32 put_length);
s32 cd_command_get_sector_data(s32 partition, s32 start, s32 count);
s32 cd_command_delete_sector_data(s32 partition, s32 start, s32 count);
s32 cd_command_take_sector_data(s32 partition, s32 start, s32 count);
s32 cd_command_put_sector_data(s32 filter, s32 count);
s32 cd_command_copy_sector_data(s32 partition, s32 start, s32 count, s32 filter);
s32 cd_command_move_sector_data(s32 partition, s32 start, s32 count, s32 filter);
s32 cd_command_get_copy_error(s32 *error);
s32 cd_command_set_filter_range(s32 filter, s32 start, s32 length);
s32 cd_command_get_filter_range(s32 filter, u32 *start, u32 *length);
s32 cd_command_set_filter_subheader(s32 filter, CdFilterCondition *condition);
s32 cd_command_get_filter_subheader(s32 filter, CdFilterCondition *condition);
s32 cd_command_set_filter_mode(s32 filter, s32 mode);
s32 cd_command_get_filter_mode(s32 filter, s32 *mode);
s32 cd_command_set_filter_links(s32 filter, s32 which, s32 true_target, s32 false_target);
s32 cd_command_get_filter_links(s32 filter, s32 *true_target, s32 *false_target);
s32 cd_command_reset_selector(s32 flags, s32 partition);

/* lib/sega_cd/buffer_commands.c */
s32 cd_command_get_buffer_size(s32 *sectors, s32 *partitions, s32 *free_sectors);
s32 cd_command_get_sector_count(s32 partition, s32 *count);
s32 cd_command_measure_data(s32 partition, s32 start, s32 count);
s32 cd_command_get_measured_data(u32 *halfwords);
s32 cd_command_query_when_ready(CdCommand *command, CdCommand *response);
s32 cd_command_get_sector_info(s32 partition, s32 position, CdSectorInfo *info);
s32 cd_command_search_sector(s32 partition, s32 start, s32 sector);
s32 cd_command_get_search_result(s32 *partition, s32 *position, u32 *sector);

/* lib/sega_cd/connection_commands.c */
s32 cd_command_connect_drive(s32 filter);
s32 cd_command_get_drive_connection(s32 *filter);
s32 cd_command_get_last_destination(s32 *partition);

/* Assembly. The mask level of the CPU that calls them, 15 blocks every interrupt. */
void interrupt_mask_set(s32 level);
s32 interrupt_mask_get(void);

#endif
