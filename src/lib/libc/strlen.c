#include "common.h"
#include "lib/libc.h"

size_t strlen(const char *str) {
    const char *start = str;

    while (*str)
        str++;
    return str - start;
}
