#include "common.h"
#include "lib/libc.h"

void *libc_memmove(void *dst, const void *src, size_t len) {
    char *to = dst;
    const char *from = src;

    if (from < to && to < from + len) {
        from += len;
        to += len;
        while (len--)
            *--to = *--from;
    } else {
        while (len--)
            *to++ = *from++;
    }
    return dst;
}
