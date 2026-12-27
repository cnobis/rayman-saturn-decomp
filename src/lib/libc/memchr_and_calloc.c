#include "common.h"
#include "lib/libc.h"

void *libc_memchr(const void *memory, int c, size_t len) {
    const unsigned char *p = memory;

    while (len--) {
        if (*p == c)
            return (char *)p;
        p++;
    }
    return 0;
}

void *libc_calloc_state(Reent *state, size_t count, size_t size) {
    char *memory;
    size_t total = count * size;

    if ((memory = libc_malloc_state(state, total)) == 0)
        return 0;
    libc_memset(memory, 0, total);
    return memory;
}
