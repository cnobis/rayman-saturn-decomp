/* Reading files from the disc. Most are read in one go while the game waits. The three files of a level are opened
   early, and the drive buffers them while a transition runs. */
#include "common.h"
#include "console.h"
#include "lib/sega_file.h"
#include "loading.h"

#define MAX_OPEN_FILES 5
#define MAX_DIRECTORY_ENTRIES 300

/* .DTA has the objects of a level, .IMG their sprites, .XMP the map. */
extern FileRecord *level_dta_file;
extern s32 level_dta_directory_number;
extern s32 level_dta_bytes;
extern s32 level_dta_sectors;
extern FileRecord *level_img_file;
extern s32 level_img_directory_number;
extern s32 level_img_bytes;
extern s32 level_img_sectors;
extern FileRecord *level_xmp_file;
extern s32 level_xmp_directory_number;
extern s32 level_xmp_bytes;
extern s32 level_xmp_sectors;

/* By world. The .DTA files go to work RAM low, the .IMG files to VDP1 memory. */
extern u8 *world_dta_addresses[7];
extern u8 *world_img_addresses[7];

extern DirectoryTable file_directory_info;
extern NamedDirectoryEntry file_directory_records[MAX_DIRECTORY_ENTRIES];
extern u8 file_library_memory[4008];

/* used by file_start_load together with started_file */
extern s32 started_file_bytes;
extern void *started_file_target;
extern s32 started_file_sectors;

/* If a name is not found, the remaining files stay closed. */
void level_files_open(const char *dta_name, const char *img_name, const char *xmp_name) {
    s32 sector_size;
    s32 sectors;
    s32 last_size;

    if (level_dta_file != 0)
        file_close(level_dta_file);
    if ((level_dta_directory_number = file_find_name(dta_name)) < 0)
        return;
    level_dta_file = file_open(level_dta_directory_number);
    file_get_size(level_dta_file, &sector_size, &sectors, &last_size);
    level_dta_bytes = (sectors - 1) * sector_size + last_size;
    level_dta_sectors = sectors;
    file_set_transfer_limit(level_dta_file, level_dta_sectors);
    file_buffering_start(level_dta_file, level_dta_sectors);

    if (level_img_file != 0)
        file_close(level_img_file);
    if ((level_img_directory_number = file_find_name(img_name)) < 0)
        return;
    level_img_file = file_open(level_img_directory_number);
    file_get_size(level_img_file, &sector_size, &sectors, &last_size);
    level_img_bytes = (sectors - 1) * sector_size + last_size;
    level_img_sectors = sectors;
    file_set_transfer_limit(level_img_file, level_img_sectors);
    file_buffering_start(level_img_file, level_img_sectors);

    if (level_xmp_file != 0)
        file_close(level_xmp_file);
    if ((level_xmp_directory_number = file_find_name(xmp_name)) < 0)
        return;
    level_xmp_file = file_open(level_xmp_directory_number);
    file_get_size(level_xmp_file, &sector_size, &sectors, &last_size);
    level_xmp_bytes = (sectors - 1) * sector_size + last_size;
    level_xmp_sectors = sectors;
    file_set_transfer_limit(level_xmp_file, level_xmp_sectors);
    file_buffering_start(level_xmp_file, level_xmp_sectors);

    file_read_step(level_dta_file);
    file_read_step(level_img_file);
    file_read_step(level_xmp_file);
}

void level_files_read(s16 world) {
    file_read_wait(level_dta_file, level_dta_sectors, world_dta_addresses[world], level_dta_bytes);
    file_read_wait(level_img_file, level_img_sectors, world_img_addresses[world], level_img_bytes);
    file_read_wait(level_xmp_file, level_xmp_sectors, LEVEL_MAP_FILE, level_xmp_bytes);
    file_close(level_dta_file);
    file_close(level_img_file);
    file_close(level_xmp_file);
}

/* Returns 0, or 255 if the root directory has no more than one entry. After this call, every error of the file library
   ends the game, even a file that does not exist. */
u8 file_system_start(void) {
    DirectoryTable *directory = &file_directory_info;
    u8 names;

    directory->type = NAMED_ENTRIES;
    directory->max_entries = MAX_DIRECTORY_ENTRIES;
    directory->entries = file_directory_records;
    names = file_library_init(MAX_OPEN_FILES, (FileWork *)file_library_memory, directory);
    file_set_error_callback(file_library_on_error, 0);
    in_subdirectory = 0;
    if (names <= 1)
        return 255;
    return 0;
}

/* ".." leads to the parent. The error check is wrong: a missing directory gives a negative id, and 0 is the directory
   itself. */
u8 file_enter_directory(const char *name) {
    s32 id = file_find_name(name);

    if (id == 0)
        return 255;
    file_read_directory(id, &file_directory_info);
    file_set_directory(&file_directory_info);
    return 0;
}

/* size is an upper limit. Returns -1 if the file cannot be opened. */
s32 file_load(const char *name, void *target, u32 size) {
    s32 id = file_find_name(name);
    FileRecord *file = 0;
    s32 result;

    if (id >= 0)
        file = file_open(id);
    if (file == 0)
        return -1;
    result = file_read_wait(file, (size + SECTOR_BYTES - 1) / SECTOR_BYTES, target, size);
    file_close(file);
    return result;
}

/* Never called. The result is not initialized. */
s32 file_start_load(const char *name, void *target) {
    s32 result;
    s32 id;
    s32 sector_size;
    s32 sectors;
    s32 last_size;

    started_file_target = target;
    if (started_file != 0)
        file_close(started_file);
    id = file_find_name(name);
    if (id < 0)
        return -1;
    started_file = file_open(id);
    file_get_size(started_file, &sector_size, &sectors, &last_size);
    started_file_bytes = (sectors - 1) * sector_size + last_size;
    started_file_sectors = sectors;
    file_read_start(started_file, sectors, started_file_target, started_file_bytes);
    return result;
}

/* Never called. */
s32 file_finish_load(void) {
    return file_read_wait(started_file, started_file_sectors, started_file_target, started_file_bytes);
}
