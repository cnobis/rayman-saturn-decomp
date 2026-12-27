/* Sega's file library. A file is opened by its index in a directory table and read in small steps, so the caller can do
   other work in between. main's version also has two kinds of file that are not on the disc, see memory_file.c.

   Every file_read_step runs two halves. The device half (disc_file.c) fills the CD block's buffer from the drive, and
   the transfer half (file_transfer.c) copies from the buffer into the caller's memory. */
#ifndef LIB_SEGA_FILE_H
#define LIB_SEGA_FILE_H

#include "lib/sega_cd.h"
#include "types.h"

/* User data per sector (see the attributes) */
#define SECTOR_BYTES 2048
#define FORM_2_SECTOR_BYTES 2324
#define AUDIO_SECTOR_BYTES 2352

#define FIRST_SECTOR 150 /* FAD of logical sector 0 */
#define NO_LIMIT 0x7FFFFFFF

enum {
    FILE_OK = 0,
    FILE_ERROR_READ = -1,         /* drive error, or less data than requested */
    FILE_ERROR_NO_DISC = -2,
    FILE_ERROR_FORMAT = -3,       /* no data track or no ISO 9660 volume */
    FILE_ERROR_TABLE = -4,        /* invalid DirectoryTable */
    FILE_ERROR_MAX_OPEN = -5,     /* must be 1 to 24 */
    FILE_ERROR_NOT_A_DIRECTORY = -6,
    FILE_ERROR_NO_TABLE = -7,     /* table is 0 although one is needed or already set */
    FILE_ERROR_NO_NAMES = -8,
    FILE_ERROR_NOT_FOUND = -9,
    FILE_ERROR_FILE_ID = -10,     /* no such index in the directory */
    FILE_ERROR_NO_FILE = -11,     /* file is 0 */
    FILE_ERROR_POSITION = -12,
    FILE_ERROR_ORIGIN = -13,
    FILE_ERROR_OFFSET = -15,
    FILE_ERROR_FILE_BUSY = -16,
    FILE_ERROR_ARGUMENT = -17,
    FILE_ERROR_TOO_MANY = -19,    /* max_open files are open already */
    FILE_ERROR_DRIVE_TAKEN = -20, /* another file has the drive */
    FILE_ERROR_ALIGNMENT = -21,   /* the work area must be aligned to 4 bytes */
    FILE_ERROR_TIMEOUT = -22,
    FILE_ERROR_TRAY_OPEN = -23,
    FILE_ERROR_BUFFER_FULL = -24,
    FILE_ERROR_FATAL = -25
};

/* DirectoryEntry.attributes. A file can have sectors of both forms. */
enum {
    ATTRIBUTE_LAST = 1,      /* last entry of the table */
    ATTRIBUTE_VECTOR_FILE = 2,
    ATTRIBUTE_MEMORY_FILE = 4,
    ATTRIBUTE_FORM_1 = 8,    /* SECTOR_BYTES each */
    ATTRIBUTE_FORM_2 = 16,   /* FORM_2_SECTOR_BYTES each */
    ATTRIBUTE_CD_AUDIO = 64, /* AUDIO_SECTOR_BYTES each. Only played, never read into memory */
    ATTRIBUTE_DIRECTORY = 128
};

typedef struct {
    s32 first_sector;
    s32 size;
    u8 run_length; /* interleaved files: sectors in a row, then sectors to skip */
    u8 gap;
    u8 file_number;
    u8 attributes;
} DirectoryEntry;

typedef struct {
    DirectoryEntry entry;
    u8 name[12];
} NamedDirectoryEntry;

/* DirectoryTable.type */
enum {
    PLAIN_ENTRIES,
    NAMED_ENTRIES
};

typedef struct {
    s32 type;
    s32 max_entries;
    void *entries;
} DirectoryTable;

typedef struct {
    DirectoryTable table;
    s32 count;
} CurrentDirectory;

/* Origins of file_seek */
enum {
    FILE_FROM_START,
    FILE_FROM_POSITION,
    FILE_FROM_END
};

/* Source types. They index FileWork.devices and transfer_sources. */
enum {
    FILE_ON_DISC,
    FILE_IN_MEMORY,
    FILE_BEHIND_VECTORS
};

/* The CD block side of an open file */
typedef struct {
    s32 source_type;  /* FILE_ON_DISC etc. */
    s32 partition;
    s32 unk_8;        /* never read */
    s32 filter;
    CdFilterCondition condition;
    s32 filter_mode;  /* see cd_command_set_filter_mode */
    s32 ticket;       /* from cd_drive_claim */
    s32 held_start;   /* sector of the file that is first in the partition */
    s32 used_sectors; /* sectors read since. The file position is held_start + used_sectors */
    s32 span_start;   /* FADs of the current play command */
    s32 span_end;
} DiscReading;

/* DiscFile.read_mode (what happens to a sector after it was read) */
enum {
    BUFFER_DROPS, /* deleted from the partition */
    BUFFER_KEEPS  /* stays, so the file can seek back */
};

/* DiscFile.read_state */
enum {
    READ_NOT_STARTED,
    READ_STARTED,
    READ_GOES_ON,
    READ_BUFFER_FULL,
    READ_COMPLETE,
    READ_TRAY_OPEN,
    READ_NO_DISC,
    READ_DRIVE_TAKEN,
    READ_FAILED,
    READ_FATAL
};

typedef struct {
    s32 file_id;
    s32 first_sector;
    s32 size;
    u8 run_length;
    u8 gap;
    u8 file_number;
    u8 attributes;
    s32 sector_bytes; /* 0 if the file has both forms */
    s32 sector_count;
    s32 unused_bytes; /* in the last sector after the end of the file */
} DiscFileInfo;

typedef struct {
    DiscFileInfo info;
    DiscReading reading;
    s32 read_mode;
    s32 read_state;
    s32 sectors_wanted;
    s32 sectors_done;
    s32 step_limit; /* sectors per step */
} DiscFile;

/* One end of a copy: a piece of the source, or the room for it in the target */
typedef struct {
    s32 address;
    s32 step; /* 1 for memory, 0 for a register with a fixed address */
    s32 size;
    s32 sectors;
    s32 in_use;
} DirectTransfer;

/* Transfer.stage. transfer_step goes through them in this order. */
enum {
    TRANSFER_TAKES_SOURCE,
    TRANSFER_TAKES_ROOM,
    TRANSFER_WAITS_FOR_COPIER,
    TRANSFER_STARTS_COPY,
    TRANSFER_COPIES,
    TRANSFER_GIVES_BACK,
    TRANSFER_ENDED,
    TRANSFER_STAGE_7 /* tested for but never set */
};

/* Transfer.copy_type (the row in transfer_copiers) */
enum {
    COPY_BY_SCU,           /* main uses the CPU loop instead */
    COPY_BY_CPU_CHANNEL_0,
    COPY_BY_CPU_CHANNEL_1, /* main uses channel 0 instead */
    COPY_IN_LOOP,
    COPY_BY_ROUTINE
};

typedef struct {
    s32 target;
    s32 target_units;       /* size of the target (in units of unit_bytes) */
    s32 written;            /* bytes */
    DirectTransfer *source; /* piece being copied (may take several rounds) */
    DirectTransfer *room;
    s32 step_limit;         /* sectors per piece */
    s32 sectors_wanted;
    s32 sectors_done;
    s32 source_bytes_taken; /* bytes of source copied so far */
    void *routine_argument;
    s32 (*routine)();       /* callback for COPY_BY_ROUTINE */
    s32 unit_bytes;
    s32 may_run;            /* 0 between transfer_hold and transfer_run */
    s32 stage;
    s32 copy_type;
} Transfer;

/* FileRecord.mode */
enum {
    FILE_IDLE,
    FILE_READS,  /* into the caller's memory */
    FILE_BUFFERS /* only into the CD block's buffer */
};

typedef struct {
    s32 in_use;
    s32 mode;
    s32 state; /* 0 idle, 1 reading, or a FILE_ERROR_ */
    DiscFile disc;
    Transfer transfer;
} FileRecord;

typedef struct {
    s32 (*read_step)();
    void (*read_stop)();
    s32 (*seek)();
    s32 (*position)();
} DeviceRoutines;

typedef struct {
    FileRecord *files[24];
    s32 count;
} BusyFiles;

typedef struct {
    void (*routine)();
    s32 argument;
    s32 code;
} FileError;

/* FileWork.flags */
enum {
    LIBRARY_HAS_DRIVE = 1, /* cd_drive_init succeeded */
    LIBRARY_HAS_VECTOR_FILES = 2
};

/* Work area supplied by the caller. It has to be large enough for max_open entries in files. */
typedef struct {
    s32 max_open;
    DeviceRoutines devices[3];
    BusyFiles busy;
    CurrentDirectory directory;
    FileRecord *transfer_file; /* the file that the drive is reading for */
    s32 span_start;            /* FADs of the last play command */
    s32 span_end;
    FileRecord *request_file;  /* the file whose copy is in progress */
    FileError error;
    s32 flags;
    s32 abort_steps;           /* steps that transfer_abort has waited */
    CdWork cd;
    DirectTransfer transfer;   /* source piece (shared by all files on the disc) */
    DirectTransfer room;       /* target piece (shared by all files) */
    u8 sector_buffer[SECTOR_BYTES];
    FileRecord files[1];
} FileWork;

extern FileWork *file_library_work;

/* By source type: count the held sectors, open a piece, check that it is ready, close it */
extern s32 (*const transfer_sources[3][4])();

/* lib/sega_file/file_calls.c */
s32 file_library_init(s32 max_open, FileWork *work, DirectoryTable *table);
s32 file_read_directory(s32 id, DirectoryTable *table);
s32 file_set_directory(DirectoryTable *table);
s32 file_find_name(const char *name);
FileRecord *file_open(s32 id);
void file_close(FileRecord *file);
s32 file_seek(FileRecord *file, s32 offset, s32 origin);
s32 file_set_step_limit(FileRecord *file, s32 sectors);
void file_get_size(FileRecord *file, s32 *sector_bytes, s32 *sectors, s32 *last_sector_bytes);
void file_get_info(FileRecord *file, s32 *file_id, s32 *file_number, s32 *bytes, s32 *attributes);
s32 file_read_wait(FileRecord *file, s32 sectors, void *target, s32 bytes);
s32 file_read_start(FileRecord *file, s32 sectors, void *target, s32 bytes);
s32 file_buffering_start(FileRecord *file, s32 sectors);
void file_read_progress(FileRecord *file, s32 *mode, s32 *amount);
s32 file_read_step(FileRecord *file);
s32 file_set_buffer_mode(FileRecord *file, s32 mode);
s32 file_set_transfer_limit(FileRecord *file, s32 sectors);
void file_set_error_callback(void (*routine)(), s32 argument);
void file_get_error(FileError *out);
s32 file_get_directory_entry(s32 id, DirectoryEntry *out);

/* lib/sega_file/file_work.c */
void file_work_init(s32 max_open);
s32 file_directory_count(DirectoryTable *table);
FileRecord *file_record_allocate(void);
void file_transfer_end(FileRecord *file);
s32 file_set_error(s32 code);
void file_busy_list_add(FileRecord *file);
void file_busy_list_remove(FileRecord *file);
FileRecord *file_record_init(FileRecord *file, DirectoryEntry *entry, s32 id);
s32 file_read_root_directory(DirectoryTable *table);
s32 file_device_step(FileRecord *file);
s32 file_transfer_step(FileRecord *file);
void file_set_wanted_sectors(DiscFile *file, s32 sectors);
void file_record_read(DiscFile *file, s32 *file_id, s32 *first_sector, s32 *sector_bytes, s32 *sector_count,
                      s32 *last_sector_bytes, s32 *file_number, s32 *attributes);
void file_record_release(FileRecord *file);
s32 file_is_read_complete(FileRecord *file);

/* lib/sega_file/disc_file_reader.c */
s32 disc_file_reader_init(DiscFile *file);
void disc_file_reader_free(DiscReading *reading);
s32 disc_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes);
s32 disc_file_drop_held(DiscReading *reading);
s32 disc_file_position(DiscReading *reading);
s32 disc_file_seek(DiscFile *file, s32 sector, s32 relative);
DirectTransfer *disc_file_transfer_open(DiscFile *file, s32 limit);
s32 disc_file_request_data(DirectTransfer *piece, DiscReading *reading);
void disc_file_transfer_close(DiscFile *file, DirectTransfer *piece, s32 sectors);
s32 disc_file_send_drive(DiscReading *reading, CdPosition *position);
s32 disc_file_connect_drive(DiscReading *reading);
s32 disc_file_claim_drive(DiscReading *reading);
s32 disc_file_holds_drive(DiscReading *reading);
void disc_file_release_drive(DiscReading *reading);

/* Results of cd_drive_state */
enum {
    DRIVE_RESTS, /* paused or in standby */
    DRIVE_READS,
    DRIVE_MOVES,
    DRIVE_OPEN,
    DRIVE_EMPTY,
    DRIVE_FAILED,
    DRIVE_BROKEN /* fatal error */
};

/* lib/sega_file/disc_file.c */
s32 cd_library_init(s32 reserve_last);
s32 disc_file_init(DiscFile *file, DirectoryEntry *entry, s32 id);
void disc_file_set_wanted_sectors(DiscFile *file, s32 sectors);
void disc_file_record_read(DiscFile *file, s32 *file_id, s32 *first_sector, s32 *sector_bytes, s32 *sector_count,
                           s32 *last_sector_bytes, s32 *file_number, s32 *attributes);
s32 disc_file_read_step(DiscFile *file);
void disc_file_read_stop(DiscFile *file, s32 stop_drive);
s32 disc_file_resume_play(DiscFile *file);
s32 disc_file_tell(DiscFile *file);
s32 disc_file_seek_from_start(DiscFile *file, s32 sector);
s32 disc_file_seek_drive(DiscFile *file, s32 sector);
s32 disc_file_sector_offset(DiscFileInfo *info, s32 sector);
s32 cd_drive_state(s32 *sector_out, u16 *flags_out);

/* lib/sega_file/memory_file.c */
void memory_file_info(s32 index, s32 *data_out, s32 *size_out, s32 *word_out);
s32 memory_files_count(void);
u8 *memory_file_name(s32 index);
void memory_file_set_mark(s32 index, s16 mark);
s16 memory_file_get_mark(s32 index);
s32 memory_files_init(void);
void memory_file_init(DiscFile *file, DirectoryEntry *entry, s32 id);
s32 memory_file_read_step(DiscFile *file);
void memory_file_read_stop(DiscFile *file, s32 drop);
s32 memory_file_seek(DiscFile *file, s32 sector);
s32 memory_file_tell(DiscFile *file);
s32 memory_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes, s32 exact);
DirectTransfer *memory_file_transfer_open(DiscFile *file, s32 sectors);
void memory_file_transfer_close(DiscFile *file, DirectTransfer *transfer, s32 sectors);
void vector_files_init(void);
s32 vector_file_init(DiscFile *file, DirectoryEntry *entry, s32 id);
s32 vector_file_read_step(DiscFile *file);
void vector_file_read_stop(DiscFile *file, s32 drop);
s32 vector_file_seek(DiscFile *file, s32 sector);
s32 vector_file_tell(DiscFile *file);
s32 vector_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes);
DirectTransfer *vector_file_transfer_open(DiscFile *file, s32 sectors);
void vector_file_transfer_close(DiscFile *file, DirectTransfer *unused, s32 sectors);
void vector_file_close(DiscReading *reading);

/* lib/sega_file/directory.c */
s32 directory_read(FileRecord *file, DirectoryTable *table, s32 sectors);
s32 directory_find_name(NamedDirectoryEntry *entry, const char *name, s32 count);
DirectoryEntry *directory_plain_entry(s32 i, DirectoryEntry *entries);
NamedDirectoryEntry *directory_named_entry(s32 i, NamedDirectoryEntry *entries);
u8 directory_plain_attributes(s32 i, DirectoryEntry *entries);
s32 directory_named_attributes(s32 i, NamedDirectoryEntry *entries);
s32 cd_change_to_root_directory(void);
s32 cd_change_directory(s32 file_id);

/* lib/sega_file/file_transfer.c */
Transfer *transfer_init(Transfer *transfer);
s32 transfer_set_copy_type(Transfer *transfer, s32 type);
void transfer_set_sectors(Transfer *transfer, s32 sectors);
s32 transfer_set_step_limit(Transfer *transfer, s32 sectors);
void transfer_run(Transfer *transfer);
void transfer_hold(Transfer *transfer);
void transfer_abort(FileRecord *file, s32 used_sectors);
s32 transfer_advance(FileRecord *file, s32 *copied);
s32 transfer_step_without_copy(FileRecord *file);
void loop_copier_is_free(void);
s32 loop_copy_is_free(void);
s32 transfer_get_written(Transfer *transfer);
s32 transfer_room_left(Transfer *transfer);
void transfer_get_target(Transfer *transfer, s32 *target, s32 *units, s32 *unit_bytes);
void transfer_set_target(Transfer *transfer, void *target, s32 units, s32 unit_bytes);
void transfer_set_routine(FileRecord *file, s32 (*routine)(), void *argument);

/* lib/sega_file/transfer_source.c */
s32 transfer_source_held(FileRecord *file, s32 limit, s32 *bytes);
s32 transfer_source_held_all(FileRecord *file);
DirectTransfer *transfer_source_open(FileRecord *file, s32 limit);
s32 transfer_source_is_ready(DirectTransfer *piece, DiscFile *file);
void transfer_source_close(FileRecord *file, DirectTransfer *piece, s32 used_sectors);
s32 transfer_source_always_ready(void);

#endif
