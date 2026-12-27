#include "common.h"
#include "lib/libc.h"

void *libc_memset(void *dst, int value, size_t len) {
    char *s = dst;

    if (value == 0) {
        int i;
        long *word;

        /* align, then clear whole words. The loop at the end does the rest */
        for (i = (int)s & 3; len != 0 && i > 0 && i != 4; i++, len--)
            *s++ = 0;
        word = (long *)s;
        while (len > 3) {
            *word++ = 0;
            len -= 4;
        }
        s = (char *)word;
    }
    while (len--)
        *s++ = value;
    return dst;
}
