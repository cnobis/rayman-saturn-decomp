#include "common.h"
#include "lib/libc.h"

/* Needed before the first write to a stream and before the first one after a read. Returns EOF if the stream is
   read-only. */
int libc_stream_prepare_write(File *fp) {
    STREAM_CHECK_STATE(fp);

    if ((fp->flags & STREAM_WRITING) == 0) {
        if ((fp->flags & STREAM_READ_WRITE) == 0)
            return EOF;
        if (fp->flags & STREAM_READING) {
            if (fp->pushed_back != 0) {
                if (fp->pushed_back != fp->pushed_back_room)
                    libc_free_block(fp->state, fp->pushed_back);
                fp->pushed_back = 0;
            }
            fp->flags &= ~(STREAM_READING | STREAM_AT_END);
            fp->read_left = 0;
            fp->position = fp->buffer;
        }
        fp->flags |= STREAM_WRITING;
    }

    if (fp->buffer == 0)
        libc_stream_make_buffer(fp);

    if (fp->flags & STREAM_BY_LINES) {
        fp->write_left = 0;
        fp->line_buffer_size = -fp->buffer_size;
    } else
        fp->write_left = fp->flags & STREAM_UNBUFFERED ? 0 : fp->buffer_size;

    return 0;
}
