#include "common.h"
#include "lib/libc.h"

int libc_strncmp(const char *s1, const char *s2, size_t count) {
    if (count == 0)
        return 0;
    while (count-- != 0 && *s1 == *s2) {
        if (count == 0 || *s1 == '\0' || *s2 == '\0')
            break;
        s1++;
        s2++;
    }
    return *(unsigned char *)s1 - *(unsigned char *)s2;
}

char *libc_strncpy(char *dst, const char *src, size_t count) {
    char *to = dst;
    const char *from = src;

    while (count > 0) {
        --count;
        if ((*to++ = *from++) == '\0')
            break;
    }
    while (count-- > 0)
        *to++ = '\0';
    return dst;
}
