#include "common.h"
#include "lib/libc.h"

/* Streams with an open file end up line buffered, because system_file_status and system_is_terminal report a terminal
   for every file. An unbuffered stream uses the single byte in its own struct, and so does one for which malloc
   fails. */
void libc_stream_make_buffer(File *fp) {
    size_t size, may_be_terminal;
    void *buffer;
    struct stat st;

    if (fp->flags & STREAM_UNBUFFERED) {
        fp->buffer = fp->position = fp->own_buffer;
        fp->buffer_size = 1;
        return;
    }
    if (fp->file < 0 || libc_fstat_state(fp->state, fp->file, &st) < 0) {
        may_be_terminal = 0;
        size = BUFSIZ;
        fp->flags |= STREAM_SEEKS_PLAIN;
    } else {
        may_be_terminal = (st.st_mode & S_IFMT) == S_IFCHR;
        size = BUFSIZ;
        if ((st.st_mode & S_IFMT) == S_IFREG && fp->seek == libc_stream_seek) {
            fp->flags |= STREAM_SEEKS_BLOCKS;
            fp->block_size = BUFSIZ;
        } else
            fp->flags |= STREAM_SEEKS_PLAIN;
    }
    if ((buffer = libc_malloc_state(fp->state, size)) == 0) {
        fp->flags |= STREAM_UNBUFFERED;
        fp->buffer = fp->position = fp->own_buffer;
        fp->buffer_size = 1;
    } else {
        fp->state->cleanup = libc_streams_flush;
        fp->flags |= STREAM_HEAP_BUFFER;
        fp->buffer = fp->position = buffer;
        fp->buffer_size = size;
        if (may_be_terminal && system_is_terminal(fp->file))
            fp->flags |= STREAM_BY_LINES;
    }
}
