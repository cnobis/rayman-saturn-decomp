/* Sega's stream library. It builds on the file library and the CD library.

   A stream is a file, or a run of sectors, with a key that selects sectors by their subheader. That is how interleaved
   data is separated. Streams belong to a group, which plays them in disc order once or repeatedly. Only one group at a
   time owns the drive. The program has to call stream_library_step continuously: it sends the drive on and copies
   sectors out of the CD block's buffer.

   Public functions store their call number first, so an error can be traced to a call, and then replace the stream by
   its alias. */
#ifndef LIB_SEGA_STREAM_H
#define LIB_SEGA_STREAM_H

#include "lib/sega_file.h"
#include "types.h"

enum {
    STREAM_ERROR_OTHER = -1,
    STREAM_ERROR_NO_DISC = -2,
    STREAM_ERROR_NO_HANDLE = -11,   /* stream or group is 0 */
    STREAM_ERROR_NEGATIVE = -14,    /* negative argument */
    STREAM_ERROR_TYPE = -17,        /* unknown mode, unit or copy type */
    STREAM_ERROR_NO_ROOM = -19,     /* no free stream or file record */
    STREAM_ERROR_DRIVE_TAKEN = -20, /* someone else has claimed the drive */
    STREAM_ERROR_TIME = -22,
    STREAM_ERROR_TRAY_OPEN = -23,
    STREAM_ERROR_DRIVE_BROKEN = -25
};

/* Call numbers for StreamError. They skip the hexadecimal digits A to F. */
enum {
    CALL_NONE = 0x300,
    CALL_GROUP_CREATE,
    CALL_GROUP_DESTROY,
    CALL_GROUP_COUNT_STREAMS,
    CALL_GROUP_GET_STREAM,
    CALL_GROUP_SET_CALLBACK,
    CALL_OPEN_FILE,
    CALL_OPEN_SECTORS,
    CALL_OPEN_AT,
    CALL_CLOSE,
    CALL_SET_KEY = 0x310,
    CALL_GET_INFO,
    CALL_WORDS_IN_SECTORS,
    CALL_SECTORS_FOR_WORDS,
    CALL_SET_ALIAS,
    CALL_CLEAR_ALIAS,
    CALL_SET_TARGET,
    CALL_SET_COPY_ROUTINE,
    CALL_GET_SOURCE_ADDRESS,
    CALL_SET_RUNNING,
    CALL_SET_STEP_LIMIT = 0x320,
    CALL_SET_START,
    CALL_SET_COPY_TYPE,
    CALL_RESET_TRANSFER,
    CALL_GET_HELD_SECTORS,
    CALL_GET_SECTOR_INFO,
    CALL_COPIED_WORDS,
    CALL_CHECK_TARGET_FULL,
    CALL_HOLDS_SOURCE,
    CALL_GROUP_SELECT,
    CALL_LIBRARY_STEP = 0x330,
    CALL_SEEK,
    CALL_GROUP_SET_PLAY,
    CALL_GROUP_PLAY_COUNT,
    CALL_GROUP_GET_STATE,
    CALL_IS_FINISHED,
    CALL_TRANSFER_NOW,
    CALL_SET_BUFFER,
    CALL_MOVE_SECTORS,
    CALL_DROP_SECTORS
};

/* States of a stream or group. stream_library_step returns the one of the active group. */
enum {
    STREAM_NOT_STARTED = 32, /* streams only: the drive has not reached it */
    STREAM_FINISHED = 0x100,
    STREAM_STOPPED,
    STREAM_RUNS,
    STREAM_HELD_UP,       /* waiting for the caller to make room or to let the transfer run */
    STREAM_GROUP_SWITCHED /* returned once by a step that has finished switching groups */
};

/* Mode of stream_open_file and stream_open_sectors */
enum {
    OPEN_TO_PLAY_ONCE,
    OPEN_TO_REPEAT /* played on every pass of the group */
};

typedef struct {
    s32 first_sector;
    s32 sector_count;
} StreamSpan;

/* Subheader values a sector must have to belong to the stream. Submode and coding are masked before the comparison.
   STREAM_KEY_ANY in a number, channel or mask skips that test. */
typedef struct {
    s16 file_number;
    s16 channel;
    s16 submode_mask;
    s16 submode_value;
    s16 coding_mask;
    s16 coding_value;
} StreamKey;

#define STREAM_KEY_ANY (-1)

/* Stands in for the file id of a stream opened by sectors */
#define STREAM_NO_FILE_ID 0x3FFFFFFF

/* Tests in the mode byte of a CD block filter */
enum {
    FILTER_FILE_NUMBER = 1,
    FILTER_CHANNEL = 2,
    FILTER_SUBMODE = 4,
    FILTER_CODING = 8,
    FILTER_RANGE = 64
};

typedef struct {
    s32 sector;
    s32 file_number;
    s32 channel;
    u8 submode;
    u8 coding_info;
} StreamSectorInfo;

typedef struct {
    s32 code;        /* the first since the last report, or 0 */
    s32 call_number; /* CALL_NONE etc. */
    void (*routine)();
    void *argument;
} StreamError;

typedef struct Stream {
    struct StreamGroup *group;
    struct Stream *alias;       /* always the stream itself, since stream_set_alias is never called */
    struct Stream *next;        /* in the group in disc order */
    struct Stream *next_linked; /* in the group's filter chain in the order of opening */
    FileRecord *file;
    DiscFile *range;       /* points into file */
    s32 (*copy_routine)(); /* see stream_set_copy_routine */
    void *copy_argument;
    s32 unk_20; /* never read */
    s32 unk_24;
    s32 transfer_start; /* sector the drive has to reach before data goes out */
    u8 flags;
    u8 in_use;
    u8 unk_2E[2];
} Stream;

/* Stream.flags */
enum {
    STREAM_STARTED = 1,            /* the drive was sent to its sectors */
    STREAM_HAS_TRANSFER_START = 2, /* transfer_start was set by the caller */
    STREAM_PLAYS_ONCE = 4,         /* retired once the drive has passed it */
    STREAM_RETIRED = 8,            /* no longer played */
    STREAM_PAST_START = 16,
    STREAM_PAST_END = 32
};

typedef struct StreamGroup {
    Stream *first_stream;
    Stream *first_linked;    /* head of the filter chain. Only streams on the disc are in it */
    Stream *repeat_from;     /* where the next pass starts (0 for no repeat) */
    Stream *last_stream;     /* the one that ends last on the disc */
    Stream *current_stream;  /* the one whose transfer is stepped */
    s32 position;            /* sector the drive has reached */
    s32 state;               /* STREAM_FINISHED etc. */
    Stream *callback_stream; /* see stream_group_set_callback */
    s32 callback_sectors;
    void (*callback)();
    void *callback_argument;
    s32 play_limit;   /* passes to play */
    s32 play_count;   /* passes completed */
    s32 claim_ticket; /* claim on the drive, or -1 */
    u16 flags;
    u8 in_use;
    u8 unk_3B;
} StreamGroup;

/* StreamGroup.flags */
enum {
    GROUP_REPEAT_IS_CHOSEN = 1, /* repeat_from was set by the caller */
    GROUP_PLAYS = 2,            /* a play is running for it */
    GROUP_DRIVE_REPORTED = 4,   /* at least one report has come from the drive since then */
    GROUP_CALLBACK_DUE = 8,
    GROUP_HALTED = 16,     /* stopped because another group wants the drive */
    GROUP_NEXT_FOUND = 32, /* already sent across the gap to the next stream */
    GROUP_DRIVE_FLAGS = GROUP_PLAYS | GROUP_DRIVE_REPORTED | GROUP_NEXT_FOUND
};

/* The caller allocates it together with the groups and streams behind it */
typedef struct {
    StreamGroup *groups;
    s32 group_count;
    Stream *streams;
    s32 stream_count;
    StreamGroup *active_group; /* owns the drive */
    s32 play_start;            /* first sector of the running play, or -1 */
    s32 play_end;              /* last sector */
    StreamError error;
    s32 stepping; /* guards against a step called from a callback */
} StreamWork;

/* routine is called once per step until it returns 1. */
typedef struct {
    s32 (*routine)(StreamGroup *group);
    StreamGroup *group;
} StreamSwitch;

extern StreamWork *stream_library_work;
extern StreamSwitch stream_pending_switch;

/* lib/sega_stream/stream_open.c */
s32 stream_group_end_sector(StreamGroup *group);
void stream_record_cd_error(s32 error);
s32 stream_filter_unlink(Stream *stream);
void stream_group_find_last(StreamGroup *group);
s32 stream_library_init(s32 groups, s32 streams, StreamWork *work);
StreamGroup *stream_group_create(void);
Stream *stream_open_file(StreamGroup *group, s32 file_id, StreamKey *key, s32 mode);
void stream_close(Stream *stream);

/* lib/sega_stream/stream_settings.c */
void stream_set_call_number(s32 number);
void stream_record_error(s32 error);
void stream_report_error(void);
void stream_set_step_limit(Stream *stream, s32 sectors);
void stream_set_error_callback(void (*routine)(), void *argument);

/* lib/sega_stream/stream_group_play.c */
void stream_record_drive_error(s32 drive_state);
s32 stream_group_select(StreamGroup *group);
s32 stream_source_in_hand(Stream *stream);
void stream_group_reset_later_streams(StreamGroup *group);
s32 stream_group_set_play(StreamGroup *group, Stream *repeat_from, s32 limit);
void stream_group_retire_passed(StreamGroup *group);
s32 stream_group_step_drive(StreamGroup *group, s32 drive_sector, s32 group_end, s32 drive_state);

/* lib/sega_stream/stream_step.c */
s32 stream_held_sectors(Stream *stream);
s32 stream_get_held_sectors(Stream *stream);
s32 stream_library_step(void);
s32 stream_transfer_now(Stream *stream);

/* lib/sega_stream/stream_drive.c */
s32 stream_drive_position(void);
void stream_wait_drive_settled(void);
void stream_range_sectors(DiscFile *range, s32 *first, s32 *last);
s32 stream_group_play_drive(StreamGroup *group);
s32 stream_group_halt_drive(StreamGroup *group);
s32 stream_group_continue_drive(StreamGroup *group);
s32 stream_group_seek_drive(StreamGroup *group, s32 sector);
s32 stream_group_change_play_end(StreamGroup *group, s32 end);
s32 stream_range_sector_info(DiscFile *range, s32 n, StreamSectorInfo *out);
s32 stream_range_sector_words(DiscFile *range, s32 n);
void stream_range_drop_sectors(DiscFile *range, s32 start, s32 count);
s32 stream_range_buffer_sectors(DiscFile *range);
s32 stream_free_buffer_sectors(void);
void stream_wait_sector_stored(void);

/* lib/sega_stream/stream_target.c */
void stream_set_copy_routine(Stream *stream, s32 (*routine)(), void *argument);
s32 stream_get_source_address(Stream *stream, s32 *step_out);
void stream_rewind_transfer(Stream *stream);
s32 stream_target_is_full(Stream *stream);

static __inline__ void stream_refuse(s32 error) {
    stream_record_error(error);
    stream_report_error();
}

/* TRANSFER_TAKES_SOURCE restarts a transfer, TRANSFER_ENDED keeps it idle. */
static __inline__ void transfer_set_stage(Transfer *transfer, s32 stage) {
    transfer->stage = stage;
}

#endif
