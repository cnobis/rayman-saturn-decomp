/* The public functions of the file library.

   A read is started with file_read_start and carried on by calling file_read_step until that returns 0. file_read_wait
   does both. Positions and sizes are in sectors unless the name says bytes.

   Nearly every function stores its result for file_get_error. The functions that only return information about a file
   call the error callback when there is no file, but then store FILE_OK. */
#include "common.h"
#include "lib/bios.h"
#include "lib/sega_file.h"

/* Mask bit of the SCU's DMA 0 end interrupt. A set bit disables the interrupt. */
#define SCU_FIRST_DMA_END 0x800

#define MAX_OPEN_FILES 24 /* the CD block has 24 partitions */

/* work has to have room for max_open files. The disc's root directory is read into table and becomes the current
   directory. Returns the number of entries or an error.

   In the older library table may be 0. Files are then found by the CD block's own directory functions. main rejects
   that, so its second test for a table is dead code. main also goes on when the drive fails to start, and the directory
   then has only memory files and vector files. */
#ifdef PROGRAM_cpk
s32 file_library_init(s32 max_open, FileWork *work, DirectoryTable *table) {
    s32 result;
    s32 error;

    if ((u32)(max_open - 1) > MAX_OPEN_FILES - 1)
        return FILE_ERROR_MAX_OPEN;
    if ((s32)work & 3)
        return FILE_ERROR_ALIGNMENT;
    if (table != 0 && ((u32)table->type > NAMED_ENTRIES || table->max_entries <= 1 || table->entries == 0))
        return FILE_ERROR_TABLE;
    SYS_CHGSCUIM(~SCU_FIRST_DMA_END, 0);
    file_library_work = work;
    file_work_init(max_open);
    error = cd_library_init(table == 0);
    if (error)
        return file_set_error(error);
    if (!(file_library_work->flags & LIBRARY_HAS_DRIVE))
        return file_set_error(FILE_ERROR_NO_DISC);
    if (table == 0) {
        result = cd_change_to_root_directory();
        if (result < 0)
            return file_set_error(FILE_ERROR_NO_TABLE);
    } else {
        result = file_read_root_directory(table);
        if (result <= 0)
            return file_set_error(result);
    }
    file_set_directory(table);
    file_set_error(FILE_OK);
    return result;
}
#else
s32 file_library_init(s32 max_open, FileWork *work, DirectoryTable *table) {
    s32 result;

    if ((u32)(max_open - 1) > MAX_OPEN_FILES - 1)
        return FILE_ERROR_MAX_OPEN;
    if ((s32)work & 3)
        return FILE_ERROR_ALIGNMENT;
    if (table != 0 && ((u32)table->type > NAMED_ENTRIES || table->max_entries <= 1 || table->entries == 0))
        return FILE_ERROR_TABLE;
    SYS_CHGSCUIM(~SCU_FIRST_DMA_END, 0);
    file_library_work = work;
    file_work_init(max_open);
    cd_library_init(table == 0);
    if (table == 0)
        return file_set_error(FILE_ERROR_NO_TABLE);
    memory_files_init();
    vector_files_init();
    if (table == 0) {
        result = cd_change_to_root_directory();
        if (result < 0)
            return file_set_error(FILE_ERROR_NO_TABLE);
    } else {
        result = file_read_root_directory(table);
        if (result <= 0)
            return file_set_error(result);
    }
    file_set_directory(table);
    file_set_error(FILE_OK);
    return result;
}
#endif

/* id is an index in the current directory. table may be 0 only while no table is current, and then the CD block changes
   its own directory. */
s32 file_read_directory(s32 id, DirectoryTable *table) {
    FileRecord *file;
    s32 size;
    s32 count;

    if (table == 0) {
        CurrentDirectory *current = &file_library_work->directory;

        if (current->table.entries)
            return file_set_error(FILE_ERROR_NO_TABLE);
        count = cd_change_directory(id);
        if (count < 0)
            return file_set_error(count);
        return count;
    }
    file = file_open(id);
    if (file == 0) {
        FileError *error = &file_library_work->error;

        return error->code;
    }
    file_get_size(file, 0, &size, 0);
    count = directory_read(file, table, size);
    file_close(file);
    return count;
}

s32 file_set_directory(DirectoryTable *table) {
    CurrentDirectory *current = &file_library_work->directory;

    if (table == 0) {
        if (current->table.entries != 0)
            return file_set_error(FILE_ERROR_NO_TABLE);
        current->table.entries = 0;
        current->count = 0;
        current->table.max_entries = 0;
    } else {
        current->table = *table;
        current->count = file_directory_count(table);
    }
    return file_set_error(FILE_OK);
}

s32 file_find_name(const char *name) {
    CurrentDirectory *current = &file_library_work->directory;
    s32 id;

    if (current->table.entries == 0 || current->table.type != NAMED_ENTRIES)
        return file_set_error(FILE_ERROR_NO_NAMES);
    id = directory_find_name(current->table.entries, name, current->table.max_entries);
    if (id < 0)
        return file_set_error(FILE_ERROR_NOT_FOUND);
    file_set_error(FILE_OK);
    return id;
}

/* Never called. */
u8 *file_get_name(s32 id) {
    CurrentDirectory *current = &file_library_work->directory;
    NamedDirectoryEntry *entry;

    if (current->table.entries == 0 || current->table.type != NAMED_ENTRIES) {
        file_set_error(FILE_ERROR_NO_NAMES);
        return 0;
    }
    if (id < 0 || current->count <= id) {
        file_set_error(FILE_ERROR_NOT_FOUND);
        return 0;
    }
    entry = directory_named_entry(id, current->table.entries);
    file_set_error(FILE_OK);
    return entry->name;
}

/* Returns 0 on an error. */
FileRecord *file_open(s32 id) {
    CurrentDirectory *current = &file_library_work->directory;
    FileRecord *file;
    DirectoryEntry *entry;

    if (current->table.entries && (id < 0 || id >= current->count)) {
        file_set_error(FILE_ERROR_FILE_ID);
        return 0;
    }
    file = file_record_allocate();
    if (file == 0) {
        file_set_error(FILE_ERROR_TOO_MANY);
        return 0;
    }
    if (current->table.entries == 0)
        entry = 0;
    else if (current->table.type == PLAIN_ENTRIES)
        entry = directory_plain_entry(id, current->table.entries);
    else
        entry = &directory_named_entry(id, current->table.entries)->entry;
    file = file_record_init(file, entry, id);
    if (file == 0)
        file_set_error(FILE_ERROR_FILE_ID);
    else
        file_set_error(FILE_OK);
    return file;
}

void file_close(FileRecord *file) {
    if (file) {
        file_transfer_end(file);
        file_record_release(file);
    }
    file_set_error(FILE_OK);
}

/* The end of the file is a valid position. Returns the new one or an error. */
s32 file_seek(FileRecord *file, s32 offset, s32 origin) {
    DiscFile *disc;
    DeviceRoutines *device;
    s32 size, result;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    device = &file_library_work->devices[disc->reading.source_type];
    file_get_size(file, 0, &size, 0);
    if (origin == FILE_FROM_POSITION)
        offset += device->position(disc);
    else if (origin == FILE_FROM_END)
        offset += size;
    else if (origin != FILE_FROM_START)
        return file_set_error(FILE_ERROR_ORIGIN);
    if (offset >= 0 && offset <= size) {
        result = device->seek(disc, offset);
        file_set_error(FILE_OK);
        return result;
    }
    return file_set_error(FILE_ERROR_POSITION);
}

s32 file_tell(FileRecord *file) {
    s32 position;
    DiscFile *disc;
    DeviceRoutines *device;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    device = &file_library_work->devices[disc->reading.source_type];
    position = device->position(disc);
    file_set_error(FILE_OK);
    return position;
}

/* Never called. */
s32 file_at_end(FileRecord *file) {
    s32 position;
    s32 size;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    position = file_tell(file);
    file_get_size(file, 0, &size, 0);
    file_set_error(FILE_OK);
    return position >= size;
}

/* Never called. */
s32 file_bytes_to_sectors(FileRecord *file, s32 bytes) {
    s32 sector_bytes;

    if (!file)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_get_size(file, &sector_bytes, 0, 0);
    if (!sector_bytes)
        return 0;
    file_set_error(FILE_OK);
    return (bytes + sector_bytes - 1) / (u32)sector_bytes;
}

/* Each pointer may be 0, except sector_bytes if the file has sectors of both forms. */
void file_get_size(FileRecord *file, s32 *sector_bytes, s32 *sectors, s32 *last_sector_bytes) {
    s32 attributes;

    if (file == 0)
        file_set_error(FILE_ERROR_NO_FILE);
    else {
        file_record_read(&file->disc, 0, 0, sector_bytes, sectors, last_sector_bytes, 0, &attributes);
        if ((attributes & ATTRIBUTE_FORM_1) && (attributes & ATTRIBUTE_FORM_2))
            *sector_bytes = 0;
    }
    file_set_error(FILE_OK);
}

/* file_number is the CD-ROM XA number that separates interleaved files. */
void file_get_info(FileRecord *file, s32 *file_id, s32 *file_number, s32 *bytes, s32 *attributes) {
    s32 size_parts[2]; /* sectors, bytes in the last one */

    if (file == 0)
        file_set_error(FILE_ERROR_NO_FILE);
    else {
        file_record_read(&file->disc, file_id, 0, 0, &size_parts[0], &size_parts[1], file_number, attributes);
        if (attributes != 0)
            *attributes &= ~(ATTRIBUTE_VECTOR_FILE | ATTRIBUTE_MEMORY_FILE);
        if (bytes != 0)
            *bytes = (size_parts[0] - 1) * SECTOR_BYTES + size_parts[1];
    }
    file_set_error(FILE_OK);
}

/* offset is in sectors, and bytes may be -1 for the rest of the file. An offset outside the file leaves it open. Never
   called. */
s32 file_load_by_number(s32 id, s32 offset, void *target, s32 bytes) {
    FileRecord *file = file_open(id);
    DiscFile *disc;
    s32 sector_bytes, counted_bytes, left, needed, result;

    if (file == 0) {
        FileError *error = &file_library_work->error;

        return error->code;
    }
    if (file_seek(file, offset, FILE_FROM_START) < 0)
        return file_set_error(FILE_ERROR_OFFSET);
    disc = &file->disc;
    sector_bytes = counted_bytes = disc->info.sector_bytes;
    if (sector_bytes == 0) {
        /* Both forms: the larger size for the buffer, the smaller for the number of sectors */
        sector_bytes = FORM_2_SECTOR_BYTES;
        counted_bytes = SECTOR_BYTES;
    }
    left = disc->info.sector_count - offset;
    if (bytes == -1)
        bytes = left * sector_bytes;
    needed = (bytes + sector_bytes - 1) / counted_bytes;
    if (left > needed)
        left = needed;
    result = file_read_wait(file, left, target, bytes);
    file_close(file);
    if (result >= 0)
        file_set_error(FILE_OK);
    return result;
}

/* Returns the number of bytes read, or an error. If nothing has arrived after 3000 rounds it times out, except for
   audio files and as long as the disc is not spinning.

   The step limit is not restored properly: any value except 0 comes back as NO_LIMIT. */
s32 file_read_wait(FileRecord *file, s32 sectors, void *target, s32 bytes) {
    CdStatus drive;
    s32 attributes, mode, amount;
    DiscFile *disc;
    DiscReading *reading;
    Transfer *transfer;
    s32 limit;
    s32 rounds;
    s32 result;

    if (!file)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    limit = file_set_step_limit(file, NO_LIMIT);
    if (limit)
        limit = NO_LIMIT;
    result = file_read_start(file, sectors, target, bytes);
    if (result != 0) {
        disc->step_limit = limit;
        return result;
    }

    reading = &disc->reading;
    transfer = &file->transfer;
    file_get_info(file, 0, 0, 0, &attributes);
    rounds = -1;
    for (;;) {
        result = file_read_step(file);
        if (!result)
            break;
        if (result < 0) {
            disc->step_limit = limit;
            return result;
        }
        if (transfer->stage == TRANSFER_ENDED)
            break;
        if (reading->source_type != FILE_ON_DISC)
            continue;
        if (rounds < 0) {
            cd_drive_get_status(&drive);
            if ((drive.status & CD_STATUS_MASK) != CD_STATUS_STANDBY && !(attributes & ATTRIBUTE_CD_AUDIO))
                rounds = 0;
        }
        cd_status_wait_report();
        if (rounds > 3000) {
            file_read_progress(file, &mode, &amount);
            if (amount <= 0) {
                disc->step_limit = limit;
                return file_set_error(FILE_ERROR_TIMEOUT);
            }
        }
        if (rounds >= 0)
            ++rounds;
    }
    file_read_progress(file, &mode, &amount);
    file_set_error(FILE_OK);
    disc->step_limit = limit;
    return amount;
}

/* sectors is cut at the end of the file. If the file is already buffering, this only adds the target. An audio file
   gets no target because it is only played. */
s32 file_read_start(FileRecord *file, s32 sectors, void *target, s32 bytes) {
    s32 started = 0;
    s32 attributes;
    s32 left;
    DiscFile *disc;
    Transfer *transfer;

    if (!file)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    transfer = &file->transfer;
    left = disc->info.sector_count - file_tell(file);
    if (left > sectors)
        left = sectors;
    if (left < 0)
        return file_set_error(FILE_ERROR_ARGUMENT);

    if (file->mode == FILE_IDLE) {
        file_set_wanted_sectors(disc, left);
        started = 1;
    }
    file->mode = FILE_READS;
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO) {
        transfer_set_sectors(transfer, 0);
        transfer_set_target(transfer, 0, 0, 1);
    } else if (transfer->stage == TRANSFER_TAKES_SOURCE || transfer->stage == TRANSFER_ENDED) {
        transfer_set_sectors(transfer, left);
        transfer_set_target(transfer, target, bytes, 1);
        transfer_run(transfer);
        started = 1;
    }
    if (!started)
        return file_set_error(FILE_ERROR_FILE_BUSY);
    file_busy_list_add(file);
    file->state = 1;
    return file_set_error(FILE_OK);
}

/* Reads ahead into the CD block's buffer. file_read_start can follow while this is running. */
s32 file_buffering_start(FileRecord *file, s32 sectors) {
    s32 left;
    DiscFile *disc;
    DiscFileInfo *info;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    info = &disc->info;
    if (file->mode != FILE_IDLE)
        return file_set_error(FILE_ERROR_FILE_BUSY);
    left = info->sector_count - file_tell(file);
    if (left > sectors)
        left = sectors;
    file_set_wanted_sectors(disc, left);
    file->mode = FILE_BUFFERS;
    file->state = 1;
    file_busy_list_add(file);
    return file_set_error(FILE_OK);
}

/* Never called. */
s32 file_is_idle(FileRecord *file) {
    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_set_error(FILE_OK);
    return file->state == 0;
}

/* Returns the position. Never called. */
s32 file_read_stop(FileRecord *file) {
    s32 position;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file->mode = FILE_IDLE;
    file->state = 0;
    file_busy_list_remove(file);
    file_transfer_end(file);
    position = file_tell(file);
    file_set_error(FILE_OK);
    return position;
}

/* *amount is in bytes, or in sectors while the file is only buffering. It stays 0 for audio. */
void file_read_progress(FileRecord *file, s32 *mode, s32 *amount) {
    Transfer *transfer;
    s32 attributes;

    if (file == 0)
        file_set_error(FILE_ERROR_NO_FILE);
    else {
        transfer = &file->transfer;
        *mode = file->mode;
        file_get_info(file, 0, 0, 0, &attributes);
        if (attributes & ATTRIBUTE_CD_AUDIO)
            *amount = 0;
        else if (file->mode == FILE_BUFFERS)
            *amount = transfer_source_held_all(file);
        else
            *amount = transfer->written;
    }
    file_set_error(FILE_OK);
}

s32 file_try_resume(FileRecord *file) {
    DiscFile *disc = &file->disc;

    if (disc->reading.source_type == FILE_ON_DISC) {
        if (disc_file_resume_play(disc) == READ_GOES_ON)
            file->state = 1;
    }
    return file->state;
}

/* Returns 1 while the read goes on, 0 at its end, or an error. After FILE_ERROR_READ the next call only restarts the
   drive. */
s32 file_read_step(FileRecord *file) {
    s32 result;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    if (file->state != 0) {
        if (file->state == FILE_ERROR_READ)
            return file_try_resume(file);
        result = file_device_step(file);
        if (result < 0)
            return result;
        if (file_transfer_step(file) == TRANSFER_ENDED) {
            result = file_device_step(file);
            if (result < 0)
                return result;
            if (file_is_read_complete(file)) {
                file->mode = FILE_IDLE;
                file->state = 0;
                file_busy_list_remove(file);
            }
        }
    }
    file_set_error(FILE_OK);
    return file->state;
}

/* Stops at the first error. *current gets the first file that is still being read, or 0.

   The result comes from the last file stepped, so it can be 0 while others are still being read. FILE_ERROR_DRIVE_TAKEN
   is reported only for the first file in the list. Never called. */
s32 file_step_all(FileRecord **current) {
    BusyFiles *busy;
    s32 i;
    s32 result;

    busy = &file_library_work->busy;
    for (i = 0; i < busy->count; i++) {
        result = file_read_step(busy->files[i]);
        if (result < 0)
            break;
        if (result == 0)
            i--;
    }
    if (busy->count == 0) {
        *current = 0;
        return 0;
    }
    *current = busy->files[0];
    if (result == FILE_ERROR_DRIVE_TAKEN && i > 0)
        result = 1;
    return result;
}

/* Returns the old mode. The functions from here to file_set_transfer_limit refuse audio files without storing the
   error. */
s32 file_set_buffer_mode(FileRecord *file, s32 mode) {
    s32 attributes;
    s32 old;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO)
        return FILE_ERROR_ARGUMENT;
    old = file->disc.read_mode;
    file->disc.read_mode = mode;
    file_set_error(FILE_OK);
    return old;
}

/* copy_type is overwritten before transfer_set_copy_type reads the old value, so this returns the new type. Never
   called. */
s32 file_set_copy_type(FileRecord *file, s32 type) {
    s32 attributes;
    Transfer *transfer;
    s32 result;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO)
        return FILE_ERROR_ARGUMENT;
    transfer = &file->transfer;
    transfer->copy_type = type;
    result = transfer_set_copy_type(transfer, type);
    file_set_error(FILE_OK);
    return result;
}

/* Limits the sectors per play command. Returns the old limit. */
s32 file_set_step_limit(FileRecord *file, s32 sectors) {
    s32 attributes;
    s32 old;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO)
        return FILE_ERROR_ARGUMENT;
    old = file->disc.step_limit;
    file->disc.step_limit = sectors;
    file_set_error(FILE_OK);
    return old;
}

/* Limits the sectors per copy. Returns the old limit. */
s32 file_set_transfer_limit(FileRecord *file, s32 sectors) {
    s32 attributes;
    s32 result;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    file_get_info(file, 0, 0, 0, &attributes);
    if (attributes & ATTRIBUTE_CD_AUDIO)
        return FILE_ERROR_ARGUMENT;
    result = transfer_set_step_limit(&file->transfer, sectors);
    file_set_error(FILE_OK);
    return result;
}

/* Seeks ahead so that a later read starts sooner. Other files cannot use the drive until this one was read or closed.
   Never called. */
s32 file_seek_drive(FileRecord *file) {
    DiscFile *disc;
    s32 result;

    if (file == 0)
        return file_set_error(FILE_ERROR_NO_FILE);
    disc = &file->disc;
    if (disc->reading.source_type == FILE_ON_DISC) {
        result = disc_file_seek_drive(disc, file_tell(file));
        if (result != 0)
            return file_set_error(result);
        file_library_work->transfer_file = file;
    }
    return file_set_error(FILE_OK);
}

/* The callback gets argument and the error code. */
void file_set_error_callback(void (*routine)(), s32 argument) {
    FileError *error = &file_library_work->error;

    error->routine = routine;
    error->argument = argument;
    file_set_error(FILE_OK);
}

void file_get_error(FileError *out) {
    *out = file_library_work->error;
}

s32 file_get_directory_entry(s32 id, DirectoryEntry *out) {
    CurrentDirectory *current = &file_library_work->directory;

    if (current->table.entries == 0 || id < 0 || id >= current->count)
        return file_set_error(FILE_ERROR_FILE_ID);
    if (current->table.type == NAMED_ENTRIES)
        *out = directory_named_entry(id, current->table.entries)->entry;
    else
        *out = *directory_plain_entry(id, current->table.entries);
    return file_set_error(FILE_OK);
}
