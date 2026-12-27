/* Two device types that need no drive. Their functions match those of disc_file.c one for one and are called through
   the tables of devices and sources.

   Memory files are a chain of records in work RAM. The data of a file follows its record. Nothing in the game creates
   any.

   Vector files belong to another program, which leaves its entry points in the BIOS area of work RAM. SYSTEM_FLAGS
   tells whether it is there. It serves one sector at a time.

   Every sector is available at once, so a read step only counts sectors. */
#include "common.h"

#include "lib/sega_file.h"

typedef struct {
    s32 length;       /* offset of the next record (0 ends the chain) */
    u8 name[12];
    s32 unk_10;
    s32 size;         /* bytes of data */
    s32 unk_18;
    u16 unk_1C;       /* returned by memory_file_info (never used) */
    s16 in_directory; /* mark for directory.c */
    u8 data[1];
} MemoryFile;

/* The sectors that were read and can be copied. The file position is start + used. */
typedef struct {
    s32 place; /* address of the data, or number of the vector file */
    s32 start; /* first sector held */
    s32 used;  /* sectors already copied */
    s32 count; /* sectors held */
} Window;

/* Takes the place of DiscFile.reading */
typedef struct {
    s32 source_type;
    Window window;
} MemoryReading;

#define READING(FILE) ((MemoryReading *)&(FILE)->reading)
#define WINDOW(FILE) READING(FILE)->window

/* Entry points of the other program */
#define VECTOR_FILE_PREPARE_SECTOR (*(s32 (**)())0x060003CC)
#define VECTOR_FILE_OPEN (*(s32 (**)())0x060003D4)
#define VECTOR_FILE_CLOSE (*(s32 (**)())0x060003D8)
#define VECTOR_FILE_DATA_ADDRESS (*(s32 (**)())0x060003DC)

#define SYSTEM_FLAGS (*(u32 *)0x06000248)
#define SYSTEM_HAS_VECTOR_FILES 16

extern MemoryFile *memory_file_chain;       /* never set */
extern DirectTransfer memory_file_transfer; /* one open piece per type */
extern DirectTransfer vector_file_transfer;

MemoryFile *memory_file_record(s32 index);
s32 vector_file_transfer_sectors(DiscFile *file, s32 limit, s32 *bytes);


void memory_file_transfer_clear(void) {
    memory_file_transfer.address = 0;
    memory_file_transfer.step = 0;
    memory_file_transfer.size = 0;
    memory_file_transfer.sectors = 0;
    memory_file_transfer.in_use = 0;
}

void memory_file_reader_init(DiscFile *file, s32 index) {
    MemoryReading *reading = READING(file);
    Window *window;
    s32 data;

    if (index >= 0)
        memory_file_info(index, &data, 0, 0);
    else
        data = 0;
    reading->source_type = FILE_IN_MEMORY;
    window = &reading->window;
    window->place = data;
    reading->window.count = 0;
    reading->window.used = 0;
    window->start = 0;
}

/* exact asks for *bytes without the unused end of the last sector. The condition needs a position beyond the last
   sector, which memory_file_seek does not allow, so it has no effect. */
s32 memory_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes, s32 exact) {
    MemoryReading *reading = READING(file);
    DiscFileInfo *info = &file->info;
    Window *window;
    s32 sectors;

    if (limit == CD_ALL_SECTORS)
        limit = NO_LIMIT;
    window = &reading->window;
    sectors = reading->window.count - reading->window.used;
    if (sectors > limit)
        sectors = limit;
    if (bytes != 0) {
        *bytes = sectors * SECTOR_BYTES;
        if (window->start + window->used > info->sector_count && exact != 0 && window->used > 0) {
            exact = info->size % SECTOR_BYTES; /* a separate variable compiles differently */
            if (*bytes != 0 && exact != 0)
                *bytes += exact - SECTOR_BYTES;
        }
    }
    return sectors;
}

DirectTransfer *memory_file_transfer_open(DiscFile *file, s32 sectors) {
    MemoryReading *reading = READING(file);
    DirectTransfer *transfer = &memory_file_transfer;
    Window *window;
    s32 bytes;
    DiscFileInfo *info = &file->info;

    if (transfer->in_use != 0)
        return 0;
    bytes = sectors * SECTOR_BYTES;
    if (memory_file_tell(file) + sectors >= info->sector_count && info->unused_bytes != 0 && sectors > 0)
        bytes -= info->unused_bytes;
    window = &reading->window;
    transfer->address = (window->start + reading->window.used) * SECTOR_BYTES + window->place;
    transfer->step = 1;
    transfer->size = bytes;
    transfer->sectors = sectors;
    transfer->in_use = 1;
    return transfer;
}

/* -1 for the whole piece */
void memory_file_transfer_close(DiscFile *file, DirectTransfer *transfer, s32 sectors) {
    DirectTransfer *shared = &memory_file_transfer;

    if (sectors == -1)
        sectors = transfer->sectors;
    memory_file_seek(file, memory_file_tell(file) + sectors);
    shared->in_use = 0;
}

MemoryFile *memory_files_first(void) {
    return memory_file_chain;
}

void memory_file_info(s32 index, s32 *data_out, s32 *size_out, s32 *word_out) {
    MemoryFile *record = memory_file_record(index);
    s32 data;
    s32 size;
    s32 word;

    if (record == 0) {
        data = 0;
        word = 0;
        size = 0;
    } else {
        data = (s32)record->data;
        size = record->size;
        word = record->unk_1C;
    }
    if (data_out)
        *data_out = data;
    if (size_out)
        *size_out = size;
    if (word_out)
        *word_out = word;
}

s32 memory_files_count(void) {
    MemoryFile *record;
    s32 count;
    s32 length;

    record = memory_files_first();
    if (record == 0)
        return 0;
    count = 0;
    while ((length = record->length) != 0) {
        record = (MemoryFile *)((u8 *)record + length);
        count++;
    }
    return count;
}

u8 *memory_file_name(s32 index) {
    MemoryFile *record = memory_file_record(index);

    if (record == 0)
        return 0;
    return record->name;
}

void memory_file_set_mark(s32 index, s16 mark) {
    MemoryFile *record = memory_file_record(index);

    if (record)
        record->in_directory = mark;
}

s16 memory_file_get_mark(s32 index) {
    MemoryFile *record = memory_file_record(index);

    if (record)
        return record->in_directory;
    return -1;
}

/* An index one past the last file returns the terminating record. */
MemoryFile *memory_file_record(s32 index) {
    MemoryFile *record = memory_files_first();
    s32 i;

    if (record == 0)
        return 0;
    for (i = 0; i < index; i++) {
        if (record->length == 0)
            return 0;
        record = (MemoryFile *)((u8 *)record + record->length);
    }
    return record;
}

s32 memory_files_init(void) {
    memory_file_transfer_clear();
    return memory_files_first() != 0;
}

/* entry->first_sector is the index in the chain. */
void memory_file_init(DiscFile *file, DirectoryEntry *entry, s32 id) {
    DiscFileInfo *info = &file->info;
    s32 size = entry->size;

    info->file_id = id;
    info->first_sector = 0;
    info->size = size;
    info->run_length = entry->run_length;
    info->gap = entry->gap;
    info->file_number = 0;
    info->attributes = entry->attributes;
    info->sector_bytes = SECTOR_BYTES;
    info->sector_count = (u32)(size + SECTOR_BYTES - 1) / SECTOR_BYTES;
    info->unused_bytes = (SECTOR_BYTES - size % SECTOR_BYTES) % SECTOR_BYTES;
    memory_file_reader_init(file, entry->first_sector);
    file->read_mode = 0;
    file->sectors_wanted = file->sectors_done = 0;
    file->step_limit = NO_LIMIT;
}

s32 memory_file_read_step(DiscFile *file) {
    MemoryReading *reading = READING(file);
    s32 sectors = file->sectors_wanted - file->sectors_done;

    if (sectors <= 0)
        return READ_COMPLETE;
    if (sectors > file->step_limit)
        sectors = file->step_limit;
    file->sectors_done += sectors;
    sectors -= reading->window.count - reading->window.used;
    if (sectors > 0)
        reading->window.count += sectors;
    if (file->sectors_done < file->sectors_wanted)
        return READ_STARTED;
    return READ_COMPLETE;
}

void memory_file_read_stop(DiscFile *file, s32 drop) {
    if (drop != 0)
        WINDOW(file).used = WINDOW(file).count = 0;
}

/* sector is clamped to the file. Inside the held range the window is kept, minus the sectors before the new position if
   the mode is BUFFER_DROPS. Any other target empties it. */
s32 memory_file_seek(DiscFile *file, s32 sector) {
    MemoryReading *reading = READING(file);
    Window *window;
    s32 start;

    if (sector > file->info.sector_count)
        sector = file->info.sector_count;
    if (sector < 0)
        sector = 0;
    window = &reading->window;
    start = window->start;
    if (start <= sector && sector <= reading->window.count + start) {
        start = sector - start;
        if (file->read_mode == BUFFER_KEEPS) {
            reading->window.used = start;
        } else {
            window->start = sector;
            window->count -= start;
        }
    } else {
        window->start = sector;
        window->used = 0;
        window->count = 0;
    }
    return sector;
}

s32 memory_file_tell(DiscFile *file) {
    return WINDOW(file).start + WINDOW(file).used;
}

/* Vector files. Most of this repeats the memory file code. */

void vector_file_transfer_clear(void) {
    vector_file_transfer.address = 0;
    vector_file_transfer.step = 0;
    vector_file_transfer.size = 0;
    vector_file_transfer.sectors = 0;
    vector_file_transfer.in_use = 0;
}

void vector_file_reader_init(DiscFile *file, s32 number) {
    READING(file)->source_type = FILE_BEHIND_VECTORS;
    WINDOW(file).place = number;
    WINDOW(file).count = 0;
    WINDOW(file).used = 0;
    WINDOW(file).start = 0;
}

s32 vector_file_held_sectors(DiscFile *file, s32 limit, s32 *bytes) {
    MemoryReading *reading = READING(file);
    Window *window;
    s32 sectors;
    s32 rest;

    if (limit == CD_ALL_SECTORS)
        limit = NO_LIMIT;
    window = &reading->window;
    sectors = reading->window.count - reading->window.used;
    if (sectors > limit)
        sectors = limit;
    if (bytes != 0) {
        *bytes = sectors * SECTOR_BYTES;
        if (window->start + window->used > file->info.sector_count) {
            rest = file->info.size % SECTOR_BYTES;
            if (*bytes != 0 && rest != 0)
                *bytes += rest - SECTOR_BYTES;
        }
    }
    return sectors;
}

DirectTransfer *vector_file_transfer_open(DiscFile *file, s32 sectors) {
    DirectTransfer *transfer = &vector_file_transfer;
    s32 bytes;

    if (transfer->in_use != 0)
        return 0;
    transfer->address = VECTOR_FILE_DATA_ADDRESS();
    transfer->step = 1;
    sectors = vector_file_transfer_sectors(file, sectors, &bytes);
    VECTOR_FILE_PREPARE_SECTOR(WINDOW(file).place, WINDOW(file).start + WINDOW(file).used);
    transfer->size = bytes;
    transfer->sectors = sectors;
    transfer->in_use = 1;
    return transfer;
}

void vector_file_transfer_close(DiscFile *file, DirectTransfer *unused, s32 sectors) {
    DirectTransfer *transfer = &vector_file_transfer;

    if (transfer->in_use == 0)
        return;
    if (sectors == -1)
        sectors = transfer->sectors;
    vector_file_seek(file, vector_file_tell(file) + sectors);
    transfer->in_use = 0;
}

/* At most 1, since the other program prepares a single sector */
s32 vector_file_transfer_sectors(DiscFile *file, s32 limit, s32 *bytes) {
    s32 sectors = WINDOW(file).count - WINDOW(file).used;

    if (sectors > limit)
        sectors = limit;
    if (sectors > 1)
        sectors = 1;
    *bytes = sectors * SECTOR_BYTES;
    return sectors;
}

void vector_files_init(void) {
    s32 *flags = &file_library_work->flags;

    *flags &= ~LIBRARY_HAS_VECTOR_FILES;
    if (SYSTEM_FLAGS & SYSTEM_HAS_VECTOR_FILES)
        *flags |= LIBRARY_HAS_VECTOR_FILES;
    vector_file_transfer_clear();
}

/* entry->first_sector is the number of the vector file. Returns 0 if the other program refuses to open it. */
s32 vector_file_init(DiscFile *file, DirectoryEntry *entry, s32 id) {
    DiscFileInfo *info = &file->info;
    s32 size;

    if (VECTOR_FILE_OPEN(entry->first_sector) != 0)
        return 0;
    size = entry->size;
    info->file_id = id;
    info->first_sector = 0;
    info->size = size;
    info->run_length = entry->run_length;
    info->gap = entry->gap;
    info->file_number = 0;
    info->attributes = entry->attributes;
    info->sector_bytes = SECTOR_BYTES;
    info->sector_count = (u32)(size + SECTOR_BYTES - 1) / SECTOR_BYTES;
    info->unused_bytes = (SECTOR_BYTES - size % SECTOR_BYTES) % SECTOR_BYTES;
    vector_file_reader_init(file, entry->first_sector);
    file->read_mode = 0;
    file->sectors_wanted = file->sectors_done = 0;
    file->step_limit = NO_LIMIT;
    return 1;
}

s32 vector_file_read_step(DiscFile *file) {
    MemoryReading *reading = READING(file);
    s32 sectors = file->sectors_wanted - file->sectors_done;

    if (sectors <= 0)
        return READ_COMPLETE;
    if (sectors > file->step_limit)
        sectors = file->step_limit;
    file->sectors_done += sectors;
    sectors -= reading->window.count - reading->window.used;
    if (sectors > 0)
        reading->window.count += sectors;
    if (file->sectors_done < file->sectors_wanted)
        return READ_STARTED;
    return READ_COMPLETE;
}

void vector_file_read_stop(DiscFile *file, s32 drop) {
    if (drop != 0)
        WINDOW(file).used = WINDOW(file).count = 0;
}

s32 vector_file_seek(DiscFile *file, s32 sector) {
    MemoryReading *reading = READING(file);
    Window *window;
    s32 start;

    if (sector > file->info.sector_count)
        sector = file->info.sector_count;
    if (sector < 0)
        sector = 0;
    window = &reading->window;
    start = window->start;
    if (start <= sector && sector <= reading->window.count + start) {
        start = sector - start;
        if (file->read_mode == BUFFER_KEEPS) {
            reading->window.used = start;
        } else {
            window->start = sector;
            window->count -= start;
        }
    } else {
        window->start = sector;
        window->used = 0;
        window->count = 0;
    }
    return sector;
}

s32 vector_file_tell(DiscFile *file) {
    return WINDOW(file).start + WINDOW(file).used;
}

void vector_file_close(DiscReading *reading) {
    VECTOR_FILE_CLOSE(((MemoryReading *)reading)->window.place);
}
