/* Internals of the file library: the work area, the file records, the root directory and error handling.

   One file at a time can use the drive (transfer_file), and one can copy (request_file). They may be different files,
   so the next file can already be read while the previous one is still being copied out of the buffer. */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_file.h"

/* Sector 16 holds the ISO 9660 volume descriptor, which contains the record of the root directory. The offsets of the
   two fields are those of the big-endian copies. */
#define DESCRIPTOR_SECTOR (FIRST_SECTOR + 16)
#define DESCRIPTOR_ROOT_ENTRY 156
#define ENTRY_FIRST_SECTOR 6
#define ENTRY_SIZE 14

#define DEVICE_BITS (ATTRIBUTE_VECTOR_FILE | ATTRIBUTE_MEMORY_FILE)

extern u8 volume_descriptor_mark[6];

#ifdef PROGRAM_cpk
/* never read */
extern s32 root_directory_result;
#endif

s32 file_state_to_error(FileRecord *file, s32 state);

/* In the order of FILE_ON_DISC, FILE_IN_MEMORY and FILE_BEHIND_VECTORS */
#ifdef PROGRAM_cpk
void file_devices_init(void) {
    DeviceRoutines *device = file_library_work->devices;

    device->read_step = disc_file_read_step;
    device->read_stop = disc_file_read_stop;
    device->seek = disc_file_seek_from_start;
    device->position = disc_file_tell;
}
#else
void file_devices_init(void) {
    DeviceRoutines *device = file_library_work->devices;

    device->read_step = disc_file_read_step;
    device->read_stop = disc_file_read_stop;
    device->seek = disc_file_seek_from_start;
    device->position = disc_file_tell;
    device++;
    device->read_step = memory_file_read_step;
    device->read_stop = memory_file_read_stop;
    device->seek = memory_file_seek;
    device->position = memory_file_tell;
    device++;
    device->read_step = vector_file_read_step;
    device->read_stop = vector_file_read_stop;
    device->seek = vector_file_seek;
    device->position = vector_file_tell;
}
#endif

/* The current directory is not reset. */
void file_work_init(s32 max_open) {
    s32 i;
    BusyFiles *busy;
    DirectTransfer *piece;
    FileRecord *file;

    file_library_work->max_open = max_open;
    file_devices_init();
    busy = &file_library_work->busy;
    busy->count = 0;
    file_library_work->transfer_file = file_library_work->request_file = 0;
    file_library_work->span_start = file_library_work->span_end = 0;
    file_library_work->error.routine = 0;
    file_library_work->flags = 0;
    file = file_library_work->files;
    for (i = 0; i < max_open; i++) {
        file->in_use = 0;
        file++;
    }
    piece = &file_library_work->transfer;
    piece->address = 0;
    piece->step = piece->size = piece->sectors = 0;
    piece->in_use = 0;
    piece = &file_library_work->room;
    piece->address = 0;
    piece->step = piece->size = piece->sectors = 0;
    piece->in_use = 0;
}

/* Counts up to the entry with ATTRIBUTE_LAST. Without one the result is max_entries + 1, because the test after the
   loop should be >=. */
s32 file_directory_count(DirectoryTable *table) {
    s32 i;

    for (i = 0; i < table->max_entries; i++) {
        if ((table->type == PLAIN_ENTRIES ? directory_plain_attributes(i, table->entries)
                              : directory_named_attributes(i, table->entries)) & ATTRIBUTE_LAST)
            break;
    }
    if (i > table->max_entries)
        return 0;
    return i + 1;
}

FileRecord *file_record_allocate(void) {
    FileRecord *file = file_library_work->files;
    s32 i;

    for (i = 0; i < file_library_work->max_open; i++) {
        if (file->in_use == 0)
            break;
        file++;
    }
    if (i != file_library_work->max_open) {
        file->in_use = 1;
        return file;
    }
    return 0;
}

void file_record_free(FileRecord *file) {
    file->in_use = 0;
}

/* Stops the device if the drive serves this file or none, and aborts the file's copy. */
void file_transfer_end(FileRecord *file) {
    DiscFile *disc = &file->disc;
    DeviceRoutines *device;

    if (file_library_work->transfer_file == file || file_library_work->transfer_file == 0) {
        file_library_work->transfer_file = 0;
        device = &file_library_work->devices[disc->reading.source_type];
        device->read_stop(disc, 1);
        disc->read_state = READ_NOT_STARTED;
        disc->sectors_done = 0;
    }
    if (file_library_work->request_file == file) {
        file_library_work->request_file = 0;
        transfer_abort(file, -1);
    }
}

/* Returns code. The callback is only called for real errors. */
s32 file_set_error(s32 code) {
    FileError *error = &file_library_work->error;

    error->code = code;
    if (code && error->routine)
        error->routine(error->argument, code);
    return code;
}

s32 file_busy_list_find(FileRecord *file) {
    BusyFiles *busy;
    s32 i;

    busy = &file_library_work->busy;
    for (i = 0; i < busy->count; i++) {
        if (file == busy->files[i])
            break;
    }
    if (i == busy->count)
        i = -1;
    return i;
}

void file_busy_list_add(FileRecord *file) {
    BusyFiles *busy;

    if (file_busy_list_find(file) == -1) {
        busy = &file_library_work->busy;
        busy->files[busy->count] = file;
        busy->count++;
    }
}

void file_busy_list_remove(FileRecord *file) {
    BusyFiles *busy;
    s32 i;
    s32 count;

    if (file == 0)
        return;
    i = file_busy_list_find(file);
    if (i == -1)
        return;
    busy = &file_library_work->busy;
    count = --busy->count;
    for (; i < count; i++)
        busy->files[i] = busy->files[i + 1];
    busy->files[i] = 0;
}

/* Returns 0 on failure. entry may be 0 if no directory table is set (see file_open). */
#ifdef PROGRAM_cpk
FileRecord *file_record_init(FileRecord *file, DirectoryEntry *entry, s32 id) {
    if (file == 0)
        return 0;
    transfer_init(&file->transfer);
    if (disc_file_init(&file->disc, entry, id) == 0)
        return 0;
    file->mode = FILE_IDLE;
    file->state = 0;
    return file;
}
#else
FileRecord *file_record_init(FileRecord *file, DirectoryEntry *entry, s32 id) {
    s32 opened;

    if (file == 0)
        return 0;
    transfer_init(&file->transfer);
    if (entry == 0)
        opened = disc_file_init(&file->disc, entry, id);
    else if ((entry->attributes & DEVICE_BITS) == ATTRIBUTE_MEMORY_FILE) {
        memory_file_init(&file->disc, entry, id);
        opened = 1;
    } else if ((entry->attributes & DEVICE_BITS) == ATTRIBUTE_VECTOR_FILE)
        opened = vector_file_init(&file->disc, entry, id);
    else
        opened = disc_file_init(&file->disc, entry, id);
    if (opened == 0)
        return 0;
    file->mode = FILE_IDLE;
    file->state = 0;
    return file;
}
#endif

INCLUDE_ASM(PROGRAM, volume_descriptor_mark);

/* Opens the sector as a file, since there is no directory yet. result is uninitialized if file_record_init fails. After
   a short read the file is left open. */
s32 file_read_volume_descriptor(u8 *buffer) {
    DirectoryEntry entry;
    FileError error;
    FileRecord *file;
    s32 result;

    switch (cd_drive_state(0, 0)) {
    case DRIVE_FAILED:
        return FILE_ERROR_READ;
    case DRIVE_EMPTY:
        return FILE_ERROR_NO_DISC;
    case DRIVE_BROKEN:
        return FILE_ERROR_FATAL;
    }
    entry.first_sector = cd_last_session_start() + DESCRIPTOR_SECTOR;
    entry.size = SECTOR_BYTES;
    entry.file_number = 0;
    entry.attributes = 0;
    entry.run_length = 0;
    entry.gap = 0;
    file = file_record_allocate();
    file = file_record_init(file, &entry, 0);
    if (file != 0) {
        result = file_read_wait(file, 1, buffer, SECTOR_BYTES);
        if (result != SECTOR_BYTES)
            return FILE_ERROR_READ;
        file_get_error(&error);
        result = error.code;
    }
    if (result == FILE_OK && libc_memcmp(buffer, volume_descriptor_mark, 6) != 0)
        result = FILE_ERROR_FORMAT;
    file_close(file);
    return result;
}

/* The fields are not aligned. */
static __inline__ void copy_long(u8 *to, u8 *from) {
    *to++ = from[0];
    *to++ = from[1];
    *to++ = from[2];
    *to++ = from[3];
}

/* Fills in root as if the directory were an ordinary file. main rounds its size up to whole sectors, the older library
   does not. */
#ifdef PROGRAM_cpk
s32 file_find_root_directory(DirectoryEntry *root) {
    u8 *entry;
    s32 result;

    if ((file_library_work->flags & LIBRARY_HAS_DRIVE) == 0)
        return FILE_ERROR_NO_DISC;
    result = file_read_volume_descriptor(file_library_work->sector_buffer);
    if (result != 0)
        return result;
    entry = &file_library_work->sector_buffer[DESCRIPTOR_ROOT_ENTRY];
    copy_long((u8 *)&root->first_sector, entry + ENTRY_FIRST_SECTOR);
    root->first_sector += FIRST_SECTOR;
    if (root->first_sector < DESCRIPTOR_SECTOR)
        return FILE_ERROR_FORMAT;
    copy_long((u8 *)&root->size, entry + ENTRY_SIZE);
    if (root->size <= 0)
        return FILE_ERROR_FORMAT;
    root->file_number = 0;
    root->attributes = ATTRIBUTE_DIRECTORY;
    root->run_length = 0;
    root->gap = 0;
    return 0;
}
#else
s32 file_find_root_directory(DirectoryEntry *root) {
    u8 *entry;
    s32 bytes;
    s32 result;

    if ((file_library_work->flags & LIBRARY_HAS_DRIVE) == 0)
        return FILE_ERROR_NO_DISC;
    result = file_read_volume_descriptor(file_library_work->sector_buffer);
    if (result != 0)
        return result;
    entry = &file_library_work->sector_buffer[DESCRIPTOR_ROOT_ENTRY];
    copy_long((u8 *)&root->first_sector, entry + ENTRY_FIRST_SECTOR);
    root->first_sector += FIRST_SECTOR;
    if (root->first_sector < DESCRIPTOR_SECTOR)
        return FILE_ERROR_FORMAT;
    copy_long((u8 *)&bytes, entry + ENTRY_SIZE);
    if (bytes <= 0)
        return FILE_ERROR_FORMAT;
    root->size = (bytes + SECTOR_BYTES - 1) / SECTOR_BYTES * SECTOR_BYTES;
    root->file_number = 0;
    root->attributes = ATTRIBUTE_DIRECTORY;
    root->run_length = 0;
    root->gap = 0;
    return 0;
}
#endif

/* If the drive did not start, directory_read is called with no file, and root.size is uninitialized. */
s32 file_read_root_directory(DirectoryTable *table) {
    DirectoryEntry root;
    s32 result;
    FileRecord *file;

    result = file_find_root_directory(&root);
    file = 0;
    if (result == 0) {
        file = file_record_allocate();
        file = file_record_init(file, &root, 0);
    }
    if (!(file_library_work->flags & LIBRARY_HAS_DRIVE) || file != 0) {
        result = directory_read(file, table, root.size);
        if (file)
            file_close(file);
#ifdef PROGRAM_cpk
        root_directory_result = result;
#endif
    }
    return result;
}

/* Skipped while another file uses the drive. The caller only checks for a negative result. */
s32 file_device_step(FileRecord *file) {
    DiscFile *disc = &file->disc;
    s32 state;
    DeviceRoutines *device;

    if (disc->read_state == READ_COMPLETE)
        return disc->read_state;
    if (file_library_work->transfer_file != 0 && file_library_work->transfer_file != file)
        return READ_DRIVE_TAKEN;
    device = &file_library_work->devices[disc->reading.source_type];
    state = device->read_step(disc);
    if (state == READ_STARTED)
        file_library_work->transfer_file = file;
    else if (state == READ_COMPLETE && file_library_work->transfer_file == file) {
        file_library_work->transfer_file = 0;
        file_library_work->span_start = file_library_work->span_end = 0;
    }
    disc->read_state = state;
    return file_state_to_error(file, state);
}

/* Returns the stage. Skipped while another file is copying. If the target is full, the remaining sectors are
   discarded. */
s32 file_transfer_step(FileRecord *file) {
    s32 attributes;
    s32 copied;
    s32 stage;

    if (file_library_work->request_file != file && file_library_work->request_file)
        return 1; /* any stage but TRANSFER_ENDED */
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO)
        return TRANSFER_ENDED;
    if (transfer_room_left(&file->transfer) == 0)
        stage = transfer_step_without_copy(file);
    else
        stage = transfer_advance(file, &copied);
    if (stage == TRANSFER_ENDED) {
        if (file_library_work->request_file == file)
            file_library_work->request_file = 0;
    } else if (file_library_work->request_file == 0)
        file_library_work->request_file = file;
    return stage;
}

/* For an interleaved file this gives the start of the run that contains the sector, unlike disc_file_sector_offset. The
   older library does not check id. Never called. */
#ifdef PROGRAM_cpk
s32 file_sector_on_disc(s32 id, s32 sector) {
    DirectoryEntry entry;
    s32 run;

    file_get_directory_entry(id, &entry);
    run = entry.run_length;
    if (run == 0)
        return sector + entry.first_sector;
    return sector / run * (entry.gap + run) + entry.first_sector;
}
#else
s32 file_sector_on_disc(s32 id, s32 sector) {
    DirectoryEntry entry;
    s32 result;
    s32 run;

    result = file_get_directory_entry(id, &entry);
    if (result < 0)
        return result;
    run = entry.run_length;
    if (run == 0)
        return sector + entry.first_sector;
    return sector / run * (entry.gap + run) + entry.first_sector;
}
#endif

void file_set_wanted_sectors(DiscFile *file, s32 sectors) {
    if (file->reading.source_type == FILE_ON_DISC) {
        disc_file_set_wanted_sectors(file, sectors);
    } else {
        file->sectors_wanted = sectors;
        file->sectors_done = 0;
    }
    file->read_state = READ_NOT_STARTED;
}

void file_record_read(DiscFile *file, s32 *file_id, s32 *first_sector, s32 *sector_bytes, s32 *sector_count,
                      s32 *last_sector_bytes, s32 *file_number, s32 *attributes) {
    DiscFileInfo *info = &file->info;

    if (file_id)
        *file_id = info->file_id;
    if (first_sector)
        *first_sector = info->first_sector;
    if (sector_bytes)
        *sector_bytes = info->sector_bytes;
    if (sector_count)
        *sector_count = info->sector_count;
    if (last_sector_bytes)
        *last_sector_bytes = info->sector_bytes - info->unused_bytes;
    if (file_number)
        *file_number = info->file_number;
    if (attributes)
        *attributes = info->attributes;
}

#ifdef PROGRAM_cpk
void file_record_release(FileRecord *file) {
    DiscReading *reading;

    if (file == 0)
        return;
    reading = &file->disc.reading;
    file_busy_list_remove(file);
    file_record_free(file);
    disc_file_reader_free(reading);
}
#else
void file_record_release(FileRecord *file) {
    DiscReading *reading;

    if (file == 0)
        return;
    reading = &file->disc.reading;
    file_busy_list_remove(file);
    file_record_free(file);
    if (reading->source_type == FILE_ON_DISC)
        disc_file_reader_free(reading);
    else if (reading->source_type == FILE_BEHIND_VECTORS)
        vector_file_close(reading);
}
#endif

s32 file_get_buffer_mode(FileRecord *file) {
    return file->disc.read_mode;
}

/* The device has delivered everything and nothing is left in the buffer. Audio is never copied out of the buffer, so
   only the first condition applies to it. */
s32 file_is_read_complete(FileRecord *file) {
    s32 attributes;

    file_get_info(file, 0, 0, 0, &attributes);
    if (file->disc.read_state == READ_COMPLETE) {
        if (transfer_source_held_all(file) == 0 || (attributes & ATTRIBUTE_CD_AUDIO))
            return 1;
        return 0;
    }
    return 0;
}

/* Also stores the error in file->state. A full buffer is normal with BUFFER_DROPS, but with BUFFER_KEEPS it can never
   drain. */
s32 file_state_to_error(FileRecord *file, s32 state) {
    switch (state) {
    case READ_FATAL:
        file->state = FILE_ERROR_FATAL;
        return file_set_error(FILE_ERROR_FATAL);
    case READ_FAILED:
        file->state = FILE_ERROR_READ;
        return file_set_error(FILE_ERROR_READ);
    case READ_TRAY_OPEN:
        file->state = FILE_ERROR_TRAY_OPEN;
        return file_set_error(FILE_ERROR_TRAY_OPEN);
    case READ_NO_DISC:
        file->state = FILE_ERROR_NO_DISC;
        return file_set_error(FILE_ERROR_NO_DISC);
    case READ_DRIVE_TAKEN:
        file->state = FILE_ERROR_DRIVE_TAKEN;
        return file_set_error(FILE_ERROR_DRIVE_TAKEN);
    case READ_BUFFER_FULL:
        if (file_get_buffer_mode(file) != BUFFER_KEEPS)
            return 0;
        file->state = FILE_ERROR_BUFFER_FULL;
        return file_set_error(FILE_ERROR_BUFFER_FULL);
    default:
        file->state = 1;
        return 0;
    }
}
