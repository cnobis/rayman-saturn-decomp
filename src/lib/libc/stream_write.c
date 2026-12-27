#include "common.h"
#include "lib/libc.h"

#define CANNOT_WRITE(fp) \
    ((((fp)->flags & STREAM_WRITING) == 0 || (fp)->buffer == 0) && libc_stream_prepare_write(fp))

#define COPY(n) libc_memmove(fp->position, p, n)

/* Skips empty pieces */
#define NEXT_PIECE(ON_NEXT)     \
    while (len == 0) {          \
        ON_NEXT;                \
        p = piece->iov_base;    \
        len = piece->iov_len;   \
        piece++;                \
    }

/* newlib's __sfvwrite. It has a loop each for unbuffered, fully buffered and line buffered streams. n is what one pass
   writes. */
int libc_stream_write_buffers(File *fp, struct suio *list) {
    size_t len;
    const char *p;
    struct siov *piece;
    int n, wanted;
    char *line_end;
    int line_known, line_left;

    if ((len = list->uio_resid) == 0)
        return 0;

    if (CANNOT_WRITE(fp))
        return EOF;

    piece = list->uio_iov;
    len = 0;
    if (fp->flags & STREAM_UNBUFFERED) {
        do {
            NEXT_PIECE(;);
            n = (*fp->write)(fp->cookie, p, MIN(len, BUFSIZ));
            if (n <= 0)
                goto err;
            p += n;
            len -= n;
        } while ((list->uio_resid -= n) != 0);
    } else if ((fp->flags & STREAM_BY_LINES) == 0) {
        do {
            NEXT_PIECE(;);
            n = fp->write_left;
            if (fp->flags & STREAM_TO_STRING) {
                /* what doesn't fit is dropped, but counts as written */
                if (len < n)
                    n = len;
                COPY(n);
                fp->write_left -= n;
                fp->position += n;
                n = len;
            } else if (fp->position > fp->buffer && len > n) {
                COPY(n);
                fp->position += n;
                if (libc_fflush(fp))
                    goto err;
            } else if (len >= (n = fp->buffer_size)) {
                /* bypass the buffer */
                n = (*fp->write)(fp->cookie, p, n);
                if (n <= 0)
                    goto err;
            } else {
                n = len;
                COPY(n);
                fp->write_left -= n;
                fp->position += n;
            }
            p += n;
            len -= n;
        } while ((list->uio_resid -= n) != 0);
    } else {
        line_known = 0;
        do {
            NEXT_PIECE(line_known = 0);
            if (!line_known) {
                line_end = libc_memchr(p, '\n', len);
                line_left = line_end ? line_end + 1 - p : len + 1;
                line_known = 1;
            }
            wanted = MIN(len, line_left);
            /* write_left is 0 or negative here */
            n = fp->write_left + fp->buffer_size;
            if (fp->position > fp->buffer && wanted > n) {
                COPY(n);
                fp->position += n;
                if (libc_fflush(fp))
                    goto err;
            } else if (wanted >= (n = fp->buffer_size)) {
                n = (*fp->write)(fp->cookie, p, n);
                if (n <= 0)
                    goto err;
            } else {
                n = wanted;
                COPY(n);
                fp->write_left -= n;
                fp->position += n;
            }
            if ((line_left -= n) == 0) {
                if (libc_fflush(fp))
                    goto err;
                line_known = 0;
            }
            p += n;
            len -= n;
        } while ((list->uio_resid -= n) != 0);
    }
    return 0;

err:
    fp->flags |= STREAM_ERROR;
    return EOF;
}

/* newlib's __swbuf (the slow path of libc_putc) */
int libc_putc_flush(int c, File *fp) {
    int n;

    STREAM_CHECK_STATE(fp);

    fp->write_left = fp->line_buffer_size;
    if (CANNOT_WRITE(fp))
        return EOF;
    c = (unsigned char)c;

    n = fp->position - fp->buffer;
    if (n >= fp->buffer_size) {
        if (libc_fflush(fp))
            return EOF;
        n = 0;
    }
    fp->write_left--;
    *fp->position++ = c;
    if (++n == fp->buffer_size || (fp->flags & STREAM_BY_LINES && c == '\n'))
        if (libc_fflush(fp))
            return EOF;
    return c;
}
