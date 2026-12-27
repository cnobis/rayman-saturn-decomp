/* Calls through transfer_sources by the source type of a file */
#include "common.h"
#include "lib/sega_file.h"

/* Columns of transfer_sources */
enum {
    SOURCE_HELD,
    SOURCE_OPEN,
    SOURCE_IS_READY,
    SOURCE_CLOSE
};

/* The movie player reads only from the disc. main's table is in file_transfer.c. */
#ifdef PROGRAM_cpk
#define ROUTINE(name) ((s32 (*)())name)

s32 (*const transfer_sources[3][4])() = {
    {ROUTINE(disc_file_held_sectors), ROUTINE(disc_file_transfer_open), ROUTINE(disc_file_request_data),
     ROUTINE(disc_file_transfer_close)}
};
#endif

/* bytes may be 0. */
s32 transfer_source_held(FileRecord *file, s32 limit, s32 *bytes) {
    DiscFile *disc = &file->disc;

    return transfer_sources[disc->reading.source_type][SOURCE_HELD](disc, limit, bytes);
}

s32 transfer_source_held_all(FileRecord *file) {
    DiscFile *disc = &file->disc;

    return transfer_sources[disc->reading.source_type][SOURCE_HELD](disc, CD_ALL_SECTORS, 0);
}

/* Returns 0 if no sectors are held. */
DirectTransfer *transfer_source_open(FileRecord *file, s32 limit) {
    DiscFile *disc = &file->disc;

    return (DirectTransfer *)transfer_sources[disc->reading.source_type][SOURCE_OPEN](disc, limit);
}

s32 transfer_source_is_ready(DirectTransfer *piece, DiscFile *file) {
    DiscReading *reading = &file->reading;

    return transfer_sources[reading->source_type][SOURCE_IS_READY](piece, reading);
}

/* used_sectors moves the file position, -1 stands for the whole piece. */
void transfer_source_close(FileRecord *file, DirectTransfer *piece, s32 used_sectors) {
    DiscFile *disc = &file->disc;

    CALLED_AS(void (*)(), transfer_sources[disc->reading.source_type][SOURCE_CLOSE])(disc, piece, used_sectors);
}

/* For memory files and vector files. Never called in the movie player. */
s32 transfer_source_always_ready(void) {
    return 1;
}
