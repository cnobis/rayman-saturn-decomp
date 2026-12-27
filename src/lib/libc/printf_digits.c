/* Integer conversion for printf. buf has PRINTF_BUFFER_SIZE bytes and is filled from the end. The result points to
   the first digit in it. The caller adds the minus sign. */
#include "common.h"
#include "lib/libc.h"

static const char *const small_digits = "0123456789abcdef";
static const char *const large_digits = "0123456789ABCDEF";

#define LONG_LONG_MIN 0x8000000000000000LL
#define LONG_LONG_MAX 0x7fffffffffffffffLL
#define LONG_MIN 0x80000000L
#define LONG_MAX 0x7fffffffL

char *printf_long_long_digits(char *buf, long long val, char fmt) {
    int i;
    int base;
    long long digit;

    i = PRINTF_BUFFER_SIZE - 1;
    buf[i--] = '\0';
    switch (fmt) {
    case 'd':
    case 'i':
        base = 10;
        if (val < 0) {
            /* -LONG_LONG_MIN overflows, so its last digit is split off first */
            if (val == LONG_LONG_MIN) {
                digit = LONG_LONG_MAX % base + 1;
                val = LONG_LONG_MAX / base;
                if (digit == base) {
                    val++;
                    digit = 0;
                }
                buf[i--] = small_digits[digit];
            } else
                val = -val;
        }
        while (i >= 0) {
            buf[i--] = small_digits[val % base];
            val /= base;
            if (val == 0)
                break;
        }
        break;
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (fmt == 'u')
            base = 10;
        else if (fmt == 'o')
            base = 8;
        else
            base = 16;
        while (i >= 0) {
            if (fmt == 'X')
                buf[i--] = large_digits[(unsigned long long)val % base];
            else
                buf[i--] = small_digits[(unsigned long long)val % base];
            if ((val = (unsigned long long)val / base) == 0)
                break;
        }
        break;
    }
    return &buf[++i];
}

char *printf_long_digits(char *buf, long val, char fmt) {
    int i;
    int base;
    long digit;

    i = PRINTF_BUFFER_SIZE - 1;
    buf[i--] = '\0';
    switch (fmt) {
    case 'd':
    case 'i':
        base = 10;
        if (val < 0) {
            if (val == LONG_MIN) {
                digit = LONG_MAX % base + 1;
                val = LONG_MAX / base;
                if (digit == base) {
                    val++;
                    digit = 0;
                }
                buf[i--] = small_digits[digit];
            } else
                val = -val;
        }
        while (i >= 0) {
            buf[i--] = small_digits[val % base];
            val /= base;
            if (val == 0)
                break;
        }
        break;
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (fmt == 'u')
            base = 10;
        else if (fmt == 'o')
            base = 8;
        else
            base = 16;
        while (i >= 0) {
            if (fmt == 'X')
                buf[i--] = large_digits[(unsigned long)val % base];
            else
                buf[i--] = small_digits[(unsigned long)val % base];
            if ((val = (unsigned long)val / base) == 0)
                break;
        }
        break;
    }
    return &buf[++i];
}

/* Bug: u, o and x use a signed division here. A negative short gives negative remainders, which read in front of the
   digit table. -32768 fails the same way with d, because it stays negative. */
char *printf_short_digits(char *buf, short val, char fmt) {
    int i;
    int base;

    i = PRINTF_BUFFER_SIZE - 1;
    buf[i--] = '\0';
    switch (fmt) {
    case 'd':
    case 'i':
        base = 10;
        if (val < 0)
            val = -val;
        while (i >= 0) {
            buf[i--] = small_digits[val % base];
            val /= base;
            if (val == 0)
                break;
        }
        break;
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (fmt == 'u')
            base = 10;
        else if (fmt == 'o')
            base = 8;
        else
            base = 16;
        while (i >= 0) {
            if (fmt == 'X')
                buf[i--] = large_digits[val % base];
            else
                buf[i--] = small_digits[val % base];
            val /= base;
            if (val == 0)
                break;
        }
        break;
    }
    return &buf[++i];
}
