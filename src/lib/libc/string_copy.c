#include "common.h"
#include "lib/libc.h"

char *strcpy(char *dst, const char *src) {
    char *start = dst;

    while ((*dst++ = *src++) != '\0')
        ;
    return start;
}

char *libc_strcat(char *dst, const char *src) {
    char *start = dst;

    while (*dst)
        dst++;
    while ((*dst++ = *src++) != '\0')
        ;
    return start;
}
