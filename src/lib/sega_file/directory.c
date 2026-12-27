/* Reads ISO 9660 directories into tables of fixed-size entries.

   In main, memory files and vector files (memory_file.c) are added to the table, and one with the name of a file on the
   disc is meant to replace it. The movie player's older library has neither. */
#include "common.h"

#include "lib/libc.h"
#include "lib/sega_file.h"

#define NAME_BYTES 12 /* 8.3, ends with a 0 only if shorter */

/* Installed by the program that provides the vector files */
#define VECTOR_FILE_COUNT (*(s32 (**)())0x060003C4)
#define VECTOR_FILE_ENTRY (*(s32 (**)())0x060003C8)

/* Filled in by VECTOR_FILE_ENTRY */
typedef struct {
    s32 size;
    u8 name[NAME_BYTES];
} VectorFileEntry;

typedef struct {
    FileRecord *file;
    u8 *sector;
    s32 position; /* in the sector (-1 before the first one is read) */
    s32 sectors_done;
    s32 sector_count;
} DirectoryReader;

/* Unpacked directory record of the disc */
typedef struct {
    s32 first_sector;
    s32 size;
    u8 length; /* of the record on the disc (0 after the last one) */
    u8 attributes;
    u8 run_length;
    u8 gap;
    s8 name[NAME_BYTES];
    u8 unk_18; /* never used */
    u8 file_number;
} DirectoryRecord;

#define RECORD_BYTES_BEFORE_NAME 33
#define RECORD_IS_DIRECTORY 2

s32 directory_read_plain(FileRecord *file, DirectoryEntry *entries, s32 max_entries);
s32 directory_read_named(FileRecord *file, NamedDirectoryEntry *entries, s32 max_entries);
void directory_reader_init(DirectoryReader *reader, FileRecord *file);
s32 directory_read_next_entry(DirectoryReader *reader, DirectoryRecord *record);
void directory_entry_from_disc(DirectoryEntry *entry, DirectoryRecord *record);
void directory_entry_from_memory_file(DirectoryEntry *entry, s32 index, s32 size);
void directory_entry_from_vector_file(DirectoryEntry *entry, s32 number, s32 size);
s32 vector_file_find_name(u8 *name, s32 *number, s32 *size);
s32 directory_has_vector_file(DirectoryEntry *entry, DirectoryEntry *end, s32 number);
NamedDirectoryEntry *directory_find_named_entry(NamedDirectoryEntry *entry, s32 count, u8 *name);
void memory_files_clear_marks(s32 count);

/* Returns the number of entries or a FILE_ERROR_. */
#ifdef PROGRAM_cpk
/* The older library starts the read here, main leaves that to file_read_wait. */
s32 directory_read(FileRecord *file, DirectoryTable *table, s32 sectors) {
    s32 attributes;
    s32 error;

    if (file) {
        file_get_info(file, 0, 0, 0, &attributes);
        if (!(attributes & ATTRIBUTE_DIRECTORY))
            return FILE_ERROR_NOT_A_DIRECTORY;
        error = file_buffering_start(file, sectors);
        if (error)
            return error;
    }
    if (table->type)
        return directory_read_named(file, table->entries, table->max_entries);
    return directory_read_plain(file, table->entries, table->max_entries);
}
#else
s32 directory_read(FileRecord *file, DirectoryTable *table, s32 unused) {
    if (table->type)
        return directory_read_named(file, table->entries, table->max_entries);
    return directory_read_plain(file, table->entries, table->max_entries);
}
#endif

s32 directory_find_name(NamedDirectoryEntry *entry, const char *name, s32 count) {
    s32 i;

    for (i = 0; i < count; i++, entry++) {
        if (libc_strncmp(name, entry->name, NAME_BYTES) == 0)
            return i;
        if (entry->entry.attributes & ATTRIBUTE_LAST)
            break;
    }
    return -1;
}

DirectoryEntry *directory_plain_entry(s32 i, DirectoryEntry *entries) {
    return &entries[i];
}

NamedDirectoryEntry *directory_named_entry(s32 i, NamedDirectoryEntry *entries) {
    return &entries[i];
}

u8 directory_plain_attributes(s32 i, DirectoryEntry *entries) {
    return entries[i].attributes;
}

s32 directory_named_attributes(s32 i, NamedDirectoryEntry *entries) {
    return entries[i].entry.attributes;
}

s32 cd_change_to_root_directory(void) {
    return cd_change_directory(CD_ROOT_DIRECTORY);
}

/* Returns the number of entries that the CD block has loaded, or a FILE_ERROR_.

   Errors of a job do not end the loop. cd_jobs_step reports a timeout and a fatal error as CD_JOBS_TIMED_OUT and
   CD_JOBS_FATAL, so the two tests for CD_ERROR_ values never match, and an open lid keeps this looping. */
s32 cd_change_directory(s32 file_id) {
    s32 count;
    s32 result;

    cd_jobs_set_limit(CD_STEP_LIMIT);
    for (;;) {
        if (cd_directory_change_request(file_id, CD_SELECTOR_LIBRARY, &count) == CD_ERROR_IN_USE)
            return FILE_ERROR_NO_TABLE;
        result = cd_jobs_step();
        if (result == CD_ERROR_TIME)
            return FILE_ERROR_TIMEOUT;
        if (result == CD_ERROR_FATAL)
            return FILE_ERROR_FATAL;
        if (result == CD_JOBS_DONE)
            break;
    }
    result = cd_jobs_finish();
    if (result == CD_ERROR_FATAL)
        return FILE_ERROR_FATAL;
    if (result != 0)
        return FILE_ERROR_READ;
    return count;
}

#ifdef PROGRAM_cpk

s32 directory_read_plain(FileRecord *file, DirectoryEntry *entries, s32 max_entries) {
    DirectoryReader reader;
    DirectoryRecord record;
    DirectoryEntry *entry;
    s32 count;
    s32 error;

    entry = entries;
    directory_reader_init(&reader, file);
    for (count = 0; max_entries > 0; count++) {
        error = directory_read_next_entry(&reader, &record);
        if (error != 0)
            return error;
        if (record.length == 0)
            break;
        directory_entry_from_disc(entry, &record);
        entry++;
        max_entries--;
    }
    entry--;
    entry->attributes |= ATTRIBUTE_LAST;
    return count;
}

/* A record with the same name as the one before it is counted, but its slot in the table is not written. The first
   three records are exempt. */
s32 directory_read_named(FileRecord *file, NamedDirectoryEntry *entries, s32 max_entries) {
    DirectoryReader reader;
    DirectoryRecord record;
    NamedDirectoryEntry *entry;
    s32 count;
    s32 error;

    entry = entries;
    directory_reader_init(&reader, file);
    for (count = 0; max_entries > 0; count++, max_entries--) {
        error = directory_read_next_entry(&reader, &record);
        if (error != 0)
            return error;
        if (record.length == 0)
            break;
        if (count <= 2 || libc_strncmp(entry[-1].name, record.name, NAME_BYTES) != 0) {
            directory_entry_from_disc(&entry->entry, &record);
            libc_strncpy(entry->name, record.name, NAME_BYTES);
        }
        entry++;
    }
    entry--;
    entry->entry.attributes |= ATTRIBUTE_LAST;
    return count;
}

#else

/* A vector file replaces the file of the same name. The same is intended for memory files, but the search calls
   libc_strncpy instead of libc_strncmp, which overwrites record.name and never finds a match.

   Memory files and vector files that replaced nothing are appended. A vector file that did replace one still uses up a
   slot at the end, which is left unwritten. */
s32 directory_read_plain(FileRecord *file, DirectoryEntry *entries, s32 max_entries) {
    DirectoryReader reader;
    DirectoryRecord record;
    VectorFileEntry vector_file;
    s32 data;
    s32 size;
    s32 word;
    s32 i;
    s32 vector_file_count;
    DirectoryEntry *entry;
    s32 memory_file_count;
    s32 count;
    s32 error;

    entry = entries;
    memory_file_count = memory_files_count();
    for (i = 0; i < memory_file_count; i++)
        memory_file_set_mark(i, 0);

    directory_reader_init(&reader, file);
    for (count = 0; max_entries > 0; count++, max_entries--) {
        error = directory_read_next_entry(&reader, &record);
        if (error != 0)
            return error;
        if (record.length == 0)
            break;
        for (i = 0; i < memory_file_count; i++) {
            if (libc_strncpy(record.name, memory_file_name(i), NAME_BYTES) == 0) {
                memory_file_info(i, &data, &size, &word);
                directory_entry_from_memory_file(entry, i, size);
                break;
            }
        }
        if (i == memory_file_count) {
            if (vector_file_find_name((u8 *)record.name, &i, &size) == 1)
                directory_entry_from_vector_file(entry, i, size);
            else
                directory_entry_from_disc(entry, &record);
        }
        entry++;
    }

    for (i = 0; i < memory_file_count; i++) {
        if (max_entries <= 0)
            break;
        if (memory_file_get_mark(i) != 1) {
            max_entries--;
            memory_file_info(i, &data, &size, &word);
            directory_entry_from_memory_file(entry, i, size);
            entry++;
            count++;
        }
    }
    memory_files_clear_marks(memory_file_count);

    if (file_library_work->flags & LIBRARY_HAS_VECTOR_FILES) {
        VECTOR_FILE_COUNT(&vector_file_count);
        for (i = 0; i < vector_file_count; i++) {
            if (max_entries <= 0)
                break;
            if (directory_has_vector_file(entries, entry, i) != 1) {
                VECTOR_FILE_ENTRY(i, &vector_file);
                directory_entry_from_vector_file(entry, i, vector_file.size);
            }
            entry++;
            count++;
        }
    }

    entry[-1].attributes |= ATTRIBUTE_LAST;
    return count;
}

/* Repeated names are treated as in the movie player's version. Vector files and then memory files replace the entry
   with their name or are appended. */
s32 directory_read_named(FileRecord *file, NamedDirectoryEntry *entries, s32 max_entries) {
    DirectoryReader reader;
    DirectoryRecord record;
    VectorFileEntry vector_file;
    s32 vector_file_count;
    s32 data, size, word;
    NamedDirectoryEntry *entry;
    NamedDirectoryEntry *same_name;
    s32 count;
    s32 i;
    s32 memory_files_added;
    s32 memory_file_count;
    s32 error;

    entry = entries;
    directory_reader_init(&reader, file);
    for (count = 0; max_entries > 0; count++) {
        error = directory_read_next_entry(&reader, &record);
        if (error != 0)
            return error;
        if (record.length == 0)
            break;
        if (count <= 2 || libc_strncmp(entry[-1].name, record.name, NAME_BYTES) != 0) {
            directory_entry_from_disc(&entry->entry, &record);
            libc_strncpy(entry->name, record.name, NAME_BYTES);
        }
        entry++;
        max_entries--;
    }

    if (file_library_work->flags & LIBRARY_HAS_VECTOR_FILES) {
        s32 vector_files_added;

        VECTOR_FILE_COUNT(&vector_file_count);
        for (i = 0, vector_files_added = 0; i < vector_file_count && vector_files_added < max_entries; i++) {
            VECTOR_FILE_ENTRY(i, &vector_file);
            same_name = directory_find_named_entry(entries, count, vector_file.name);
            if (same_name == 0) {
                entry = &entries[count + vector_files_added];
                directory_entry_from_vector_file(&entry->entry, i, vector_file.size);
                libc_strncpy(entry->name, vector_file.name, NAME_BYTES);
                vector_files_added++;
            } else
                directory_entry_from_vector_file(&same_name->entry, i, vector_file.size);
        }
        count += vector_files_added;
    }

    memory_file_count = memory_files_count();
    memory_files_added = 0;
    for (i = 0; i < memory_file_count; i++) {
        if (memory_files_added >= max_entries)
            break;
        same_name = directory_find_named_entry(entries, count, memory_file_name(i));
        memory_file_info(i, &data, &size, &word);
        if (same_name == 0) {
            entry = &entries[count + memory_files_added];
            directory_entry_from_memory_file(&entry->entry, i, size);
            libc_strncpy(entry->name, memory_file_name(i), NAME_BYTES);
            memory_files_added++;
        } else
            directory_entry_from_memory_file(&same_name->entry, i, size);
    }
    memory_files_clear_marks(memory_file_count);
    count += memory_files_added;

    entry = &entries[count];
    entry[-1].entry.attributes |= ATTRIBUTE_LAST;
    return count;
}

#endif

void directory_reader_init(DirectoryReader *reader, FileRecord *file) {
    reader->file = file;
    reader->sector = file_library_work->sector_buffer;
    reader->position = -1;
    reader->sector_count = file->disc.info.sector_count;
    reader->sectors_done = 0;
}

/* A record may continue in the next sector. Without a file the result is all zeros. */
s32 directory_read_bytes(DirectoryReader *reader, void *to, u32 bytes) {
    s32 got;
    u32 in_sector;
    u32 first_part;
    u8 *rest;

    if (reader->file == 0) {
        libc_memset(to, 0, bytes);
        return 0;
    }
    if (reader->position == -1 || reader->position >= SECTOR_BYTES) {
        got = file_read_wait(reader->file, 1, reader->sector, SECTOR_BYTES);
        if (got != SECTOR_BYTES) {
            if (got < 0)
                return got;
            return FILE_ERROR_READ;
        }
        reader->position = 0;
    }
    in_sector = SECTOR_BYTES - reader->position;
    if (in_sector < bytes)
        first_part = in_sector;
    else
        first_part = bytes;
    in_sector = first_part;
    memcpy(to, reader->sector + reader->position, in_sector);
    reader->position += in_sector;
    if (in_sector < bytes) {
        bytes -= in_sector;
        got = file_read_wait(reader->file, 1, reader->sector, SECTOR_BYTES);
        if (got != SECTOR_BYTES) {
            if (got < 0)
                return got;
            return FILE_ERROR_READ;
        }
        rest = (u8 *)to + in_sector;
        memcpy(rest, reader->sector, bytes);
        reader->position = bytes;
    }
    return 0;
}


u8 directory_read_byte(DirectoryReader *reader, s32 *error) {
    u8 value;

    *error = directory_read_bytes(reader, &value, 1);
    return value;
}

u16 directory_read_halfword(DirectoryReader *reader, s32 *error) {
    u16 value;

    *error = directory_read_bytes(reader, &value, 2);
    return value;
}

/* ISO 9660 stores most numbers twice (little-endian first). These two return the big-endian copy. */

s32 directory_read_halfword_pair(DirectoryReader *reader, s32 *error) {
    u16 values[2];

    if ((*error = directory_read_bytes(reader, &values[0], 2)) != 0)
        return 0;
    if ((*error = directory_read_bytes(reader, &values[1], 2)) != 0)
        return 0;
    return values[1];
}

s32 directory_read_long_pair(DirectoryReader *reader, s32 *error) {
    s32 values[2];

    if ((*error = directory_read_bytes(reader, &values[0], 4)) != 0)
        return 0;
    if ((*error = directory_read_bytes(reader, &values[1], 4)) != 0)
        return 0;
    return values[1];
}

s32 directory_read_long(DirectoryReader *reader, s32 *error) {
    s32 value;

    *error = directory_read_bytes(reader, &value, 4);
    return value;
}

/* A length of 0 means that the rest of the sector is unused, so reading goes on in the next one. After the last sector
   it ends the directory. */
s32 directory_read_entry_length(DirectoryReader *reader, s32 *error) {
    s32 length;
    s32 got;

    length = directory_read_byte(reader, error);
    if (*error != 0)
        return 0;
    if (length != 0)
        return length;
    reader->sectors_done++;
    if (reader->sectors_done >= reader->sector_count)
        return length;
    got = file_read_wait(reader->file, 1, reader->sector, SECTOR_BYTES);
    if (got != SECTOR_BYTES) {
        if (got > 0)
            *error = FILE_ERROR_READ;
        else
            *error = got;
        return 0;
    }
    reader->position = 0;
    length = directory_read_byte(reader, error);
    if (*error != 0)
        return 0;
    return length;
}

/* Returns from the function on an error */
#define READ(STATEMENT)   \
    {                     \
        STATEMENT;        \
        if (error != 0)   \
            return error; \
    }

#define NEXT_BYTE directory_read_byte(reader, &error)

/* Unpacks one directory record. The version after the semicolon is cut from the name. On a Saturn disc the name is
   followed by the CD-ROM XA fields, which hold the attributes and the file number. The CD block needs the latter to
   separate interleaved files. */
s32 directory_read_next_entry(DirectoryReader *reader, DirectoryRecord *record) {
    s32 error;
#ifdef PROGRAM_cpk
    s32 bytes_read; /* The position of this declaration is the only difference. */
#endif
    u8 flags;
    s8 *behind_dot;
    s8 *to;
    s32 i;
    u8 name_length;
#ifndef PROGRAM_cpk
    s32 bytes_read;
#endif
    s8 character;

    if (reader->file == 0) {
        record->length = 0;
        return 0;
    }
    READ(record->length = directory_read_entry_length(reader, &error));
    if (record->length == 0)
        return 0;
    READ(NEXT_BYTE);
    READ(record->first_sector = directory_read_long_pair(reader, &error) + FIRST_SECTOR);
    READ(record->size = directory_read_long_pair(reader, &error));
    for (i = 0; i < 7; i++) /* date and time */
        READ(NEXT_BYTE);
    READ(flags = NEXT_BYTE);
    READ(record->run_length = NEXT_BYTE);
    READ(record->gap = NEXT_BYTE);
    READ(directory_read_halfword_pair(reader, &error));
    READ(name_length = NEXT_BYTE);
    bytes_read = name_length + RECORD_BYTES_BEFORE_NAME;

    /* The base name (eight characters at most) */
    to = record->name;
    i = 0;
    while (i < (name_length > 8 ? 8 : name_length)) {
        character = NEXT_BYTE;
        i++;
        if (error != 0)
            return error;
        if (character == ';')
            break;
        *to++ = character;
        if (character == '.') {
            behind_dot = to;
            break;
        }
    }
    if (character == ';') {
        while (i < name_length) {
            READ(NEXT_BYTE);
            i++;
        }
    } else if (character != '.') {
        while (i < name_length) {
            character = NEXT_BYTE;
            i++;
            if (error != 0)
                return error;
            if (character == '.') {
                *to++ = character;
                behind_dot = to;
                break;
            }
        }
    }

    /* The extension. The test lets a fourth character pass. */
    while (i < name_length) {
        character = NEXT_BYTE;
        i++;
        if (error != 0)
            return error;
        if (character == ';') {
            while (i < name_length) {
                READ(NEXT_BYTE);
                i++;
            }
            break;
        }
        if (to - behind_dot <= 3 && to - record->name < NAME_BYTES)
            *to++ = character;
    }
    if (to - record->name < NAME_BYTES)
        *to = 0;
    if ((name_length + 1) & 1) { /* padding after a name of even length */
        READ(NEXT_BYTE);
        bytes_read++;
    }

    if (record->name[0] == 0)
        strcpy((char *)record->name, ".");
    else if (record->name[0] == 1)
        strcpy((char *)record->name, "..");

    if (bytes_read < record->length) {
        READ(directory_read_long(reader, &error));      /* owner id */
        /* The low bits are read permissions. The library uses them for ATTRIBUTE_LAST and the source types. */
        READ(record->attributes = NEXT_BYTE & 0xF8);
        READ(NEXT_BYTE);
        READ(directory_read_halfword(reader, &error));  /* "XA" */
        READ(record->file_number = NEXT_BYTE);
        for (i = bytes_read + 9; i < record->length; i++)
            READ(NEXT_BYTE);
    } else {
        record->attributes = flags & RECORD_IS_DIRECTORY ? ATTRIBUTE_DIRECTORY : 0;
        record->file_number = 0;
    }
    return 0;
}

void directory_entry_from_disc(DirectoryEntry *entry, DirectoryRecord *record) {
    entry->first_sector = record->first_sector;
    entry->size = record->size;
    entry->file_number = record->file_number;
    entry->attributes = record->attributes;
    entry->run_length = record->run_length;
    entry->gap = record->gap;
}

#ifndef PROGRAM_cpk

/* The mark keeps directory_read_plain from appending the file a second time. */
void directory_entry_from_memory_file(DirectoryEntry *entry, s32 index, s32 size) {
    entry->first_sector = index;
    entry->size = size;
    entry->file_number = 0;
    entry->attributes = ATTRIBUTE_MEMORY_FILE;
    entry->run_length = 0;
    entry->gap = 0;
    memory_file_set_mark(index, 1);
}

void directory_entry_from_vector_file(DirectoryEntry *entry, s32 number, s32 size) {
    entry->first_sector = number;
    entry->size = size;
    entry->file_number = 0;
    entry->attributes = ATTRIBUTE_VECTOR_FILE;
    entry->run_length = 0;
    entry->gap = 0;
}

s32 vector_file_find_name(u8 *name, s32 *number, s32 *size) {
    VectorFileEntry vector_file;
    s32 count;
    s32 i;

    if (file_library_work->flags & LIBRARY_HAS_VECTOR_FILES) {
        VECTOR_FILE_COUNT(&count);
        for (i = 0; i < count; i++) {
            VECTOR_FILE_ENTRY(i, &vector_file);
            if (libc_strncmp(name, vector_file.name, NAME_BYTES) == 0) {
                *number = i;
                *size = vector_file.size;
                return 1;
            }
        }
    }
    return 0;
}

s32 directory_has_vector_file(DirectoryEntry *entry, DirectoryEntry *end, s32 number) {
    for (; entry < end; entry++) {
        if (entry->attributes == ATTRIBUTE_VECTOR_FILE && entry->first_sector == number)
            return 1;
    }
    return 0;
}

NamedDirectoryEntry *directory_find_named_entry(NamedDirectoryEntry *entry, s32 count, u8 *name) {
    s32 i;

    for (i = 0; i < count; i++, entry++) {
        if (libc_strncmp(entry->name, name, NAME_BYTES) == 0)
            return entry;
    }
    return 0;
}

void memory_files_clear_marks(s32 count) {
    s32 i;

    for (i = 0; i < count; i++)
        memory_file_set_mark(i, 0);
}

#endif
