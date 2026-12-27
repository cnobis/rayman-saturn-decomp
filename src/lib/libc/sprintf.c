/* sprintf prints to a stream whose buffer is the string and never fills up. */
#include "common.h"
#include "lib/libc.h"

#define INT_MAX 0x7fffffff

/* Never called. */
int libc_sprintf_state(Reent *state, char *str, const char *fmt, ...) {
    int count;
    va_list ap;
    File stream;

    stream.flags = STREAM_WRITING | STREAM_TO_STRING;
    stream.buffer = stream.position = (unsigned char *)str;
    stream.buffer_size = stream.write_left = INT_MAX;
    stream.state = state;
    va_start(ap, fmt);
    count = libc_vfprintf(&stream, fmt, ap);
    va_end(ap);
    *stream.position = '\0';
    return count;
}

int libc_sprintf(char *str, const char *fmt, ...) {
    int count;
    va_list ap;
    File stream;

    stream.flags = STREAM_WRITING | STREAM_TO_STRING;
    stream.buffer = stream.position = (unsigned char *)str;
    stream.buffer_size = stream.write_left = INT_MAX;
    stream.state = libc_current_state;
    va_start(ap, fmt);
    count = libc_vfprintf(&stream, fmt, ap);
    va_end(ap);
    *stream.position = '\0';
    return count;
}
