#include "common.h"
#include "lib/libc.h"

#define SEEK_END 2

/* Returns the old end of the heap. */
void *libc_sbrk_state(Reent *state, int increment) {
    void *ret;

    system_error_code = 0;
    ret = system_extend_heap(increment);
    if (system_error_code != 0)
        state->errno_ = system_error_code;
    return ret;
}

/* No floating point (see printf_plain.c). */
int libc_fprintf(File *fp, const char *fmt, ...) {
    int ret;
    va_list ap;

    va_start(ap, fmt);
    ret = libc_vfprintf_plain(fp, fmt, ap);
    va_end(ap);
    return ret;
}

/* libc_stream_init installs the next four functions as callbacks. The cookie is the stream. */
int libc_stream_read(void *cookie, char *buf, int n) {
    File *fp = cookie;
    int ret;

    ret = libc_read_state(fp->state, fp->file, buf, n);
    if (ret >= 0)
        fp->offset += ret;
    else
        fp->flags &= ~STREAM_OFFSET_KNOWN;
    return ret;
}

int libc_stream_write(void *cookie, const char *buf, int n) {
    File *fp = cookie;

    if (fp->flags & STREAM_APPENDS)
        libc_lseek_state(fp->state, fp->file, 0, SEEK_END);
    fp->flags &= ~STREAM_OFFSET_KNOWN;
    return libc_write_state(fp->state, fp->file, buf, n);
}

long libc_stream_seek(void *cookie, long offset, int whence) {
    File *fp = cookie;
    long ret;

    ret = libc_lseek_state(fp->state, fp->file, offset, whence);
    if (ret == -1)
        fp->flags &= ~STREAM_OFFSET_KNOWN;
    else {
        fp->flags |= STREAM_OFFSET_KNOWN;
        fp->offset = ret;
    }
    return ret;
}

int libc_stream_close(void *cookie) {
    File *fp = cookie;

    return libc_close_state(fp->state, fp->file);
}

/* With 0 it flushes all streams. */
int libc_fflush(File *fp) {
    unsigned char *p;
    int left, n;

    if (fp == 0)
        return libc_streams_walk(libc_current_state, libc_fflush);

    STREAM_CHECK_STATE(fp);

    n = fp->flags;
    if ((n & STREAM_WRITING) == 0 || (p = fp->buffer) == 0)
        return 0;
    left = fp->position - p;

    /* Reset the buffer before the write, so that an error leaves it empty. */
    fp->position = p;
    fp->write_left = n & (STREAM_BY_LINES | STREAM_UNBUFFERED) ? 0 : fp->buffer_size;

    while (left > 0) {
        n = (*fp->write)(fp->cookie, (char *)p, left);
        if (n <= 0) {
            fp->flags |= STREAM_ERROR;
            return EOF;
        }
        p += n;
        left -= n;
    }
    return 0;
}

/* Returns the results of all calls ORed together. */
int libc_streams_walk(Reent *state, int (*function)(File *)) {
    File *fp;
    int n, ret = 0;
    StreamBlock *block;

    for (block = &state->streams; block != 0; block = block->next)
        for (fp = block->streams, n = block->count; --n >= 0; fp++)
            if (fp->flags != 0)
                ret |= (*function)(fp);
    return ret;
}
