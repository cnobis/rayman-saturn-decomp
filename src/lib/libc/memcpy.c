#include "common.h"
#include "lib/libc.h"

/* Incrementing a cast is an extension of old GCC versions. */
void *memcpy(void *dst, const void *src, size_t len) {
    void *start = dst;

    while (len--)
        *((char *)dst)++ = *((char *)src)++;
    return start;
}
