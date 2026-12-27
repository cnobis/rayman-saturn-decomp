/* Streams are kept in a linked list of blocks. The first block is part of the library's state and holds stdin, stdout
   and stderr. */
#include "common.h"
#include "lib/libc.h"

#define ENOMEM 12

/* The buffer is allocated at the first write. */
void libc_stream_init(File *fp, int flags, int file, Reent *state) {
    fp->position = 0;
    fp->read_left = 0;
    fp->write_left = 0;
    fp->flags = flags;
    fp->file = file;
    fp->buffer = 0;
    fp->line_buffer_size = 0;
    fp->cookie = fp;
    fp->read = libc_stream_read;
    fp->write = libc_stream_write;
    fp->seek = libc_stream_seek;
    fp->close = libc_stream_close;
    fp->state = state;
}

StreamBlock *libc_streams_allocate(Reent *state, int count) {
    StreamBlock *block;
    File *streams;

    block = libc_malloc_state(state, sizeof(*block) + count * sizeof(File));
    if (block == 0)
        return 0;
    streams = (File *)(block + 1);
    block->next = 0;
    block->count = count;
    block->streams = streams;
    libc_memset(streams, 0, count * sizeof(File));
    return block;
}

/* Adds a block of four if no stream is free. Never called, since the program opens no files. */
File *libc_stream_find_free(Reent *state) {
    File *fp;
    int n;
    StreamBlock *block;

    if (!state->streams_ready)
        libc_streams_init(state);
    for (block = &state->streams;; block = block->next) {
        for (fp = block->streams, n = block->count; --n >= 0; fp++)
            if (fp->flags == 0)
                goto found;
        if (block->next == 0 && (block->next = libc_streams_allocate(state, 4)) == 0)
            break;
    }
    state->errno_ = ENOMEM;
    return 0;
found:
    /* any value marks the stream as used */
    fp->flags = 1;
    fp->position = 0;
    fp->write_left = 0;
    fp->read_left = 0;
    fp->buffer = 0;
    fp->buffer_size = 0;
    fp->line_buffer_size = 0;
    fp->file = -1;
    fp->pushed_back = 0;
    fp->pushed_back_size = 0;
    fp->line = 0;
    fp->line_size = 0;
    fp->state = state;
    return fp;
}

void libc_streams_flush(Reent *state) {
    libc_streams_walk(state, libc_fflush);
}

/* Never called. */
void libc_streams_flush_default(void) {
    libc_streams_flush(libc_current_state);
}

void libc_streams_init(Reent *state) {
    state->cleanup = libc_streams_flush;
    state->streams_ready = 1;
    libc_stream_init(&state->standard_streams[0], STREAM_READING, 0, state);
    libc_stream_init(&state->standard_streams[1], STREAM_WRITING, 1, state);
    libc_stream_init(&state->standard_streams[2], STREAM_WRITING | STREAM_UNBUFFERED, 2, state);
    state->streams.next = 0;
    state->streams.count = 3;
    state->streams.streams = &state->standard_streams[0];
}

int libc_fputs(const char *s, File *fp) {
    struct suio list;
    struct siov piece;

    piece.iov_base = s;
    piece.iov_len = list.uio_resid = strlen(s);
    list.uio_iov = &piece;
    list.uio_iovcnt = 1;
    return libc_stream_write_buffers(fp, &list);
}

/* A line buffered stream has a write_left of 0 or less, which counts down to line_buffer_size. In that range only a
   newline needs libc_putc_flush. */
int libc_putc(int c, File *fp) {
    return --fp->write_left < 0 ?
        fp->write_left >= fp->line_buffer_size ?
            (*fp->position = c), *fp->position != '\n' ?
                (int)*fp->position++ :
                libc_putc_flush('\n', fp) :
            libc_putc_flush(c, fp) :
        (*fp->position = c, (int)*fp->position++);
}
