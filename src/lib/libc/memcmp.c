#include "common.h"
#include "lib/libc.h"

int libc_memcmp(const void *m1, const void *m2, size_t len) {
    const unsigned char *s1 = m1;
    const unsigned char *s2 = m2;

    while (len--) {
        if (*s1 != *s2)
            return *s1 - *s2;
        s1++;
        s2++;
    }
    return 0;
}
