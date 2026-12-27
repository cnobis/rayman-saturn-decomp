/* printf. printf_plain.c includes this file to compile it a second time without floating point. */
#include "common.h"
#include "lib/libc.h"

/* Arguments take a multiple of 4 bytes, and small ones are at the end of theirs (big endian). */
#define ARGUMENT_SIZE(TYPE) (((sizeof(TYPE) + sizeof(int) - 1) / sizeof(int)) * sizeof(int))
#define va_arg(AP, TYPE) \
    (AP += ARGUMENT_SIZE(TYPE), \
     *(TYPE *)(AP - (sizeof(TYPE) < sizeof(int) ? sizeof(TYPE) : ARGUMENT_SIZE(TYPE))))

/* Flags of a conversion */
enum {
    IN_FIELD = 0x001,  /* set from the % on, so flags isn't 0 inside a conversion */
    LEFT = 0x002,      /* - */
    PLUS = 0x004,      /* + */
    SPACE = 0x008,     /* space */
    PREFIX = 0x010,    /* # */
    PRECISION = 0x020, /* . */
    ZEROS = 0x040,     /* 0 */
    SHORT = 0x080,     /* h */
    LONG = 0x100,      /* l */
    LONG_LONG = 0x200  /* L */
};

#define NO_PRECISION (-1)

#define NEXT_FIELD() (flags = 0, width = 0, precision = NO_PRECISION)

/* Returns the number of characters or EOF. Zeros used as padding go between the prefix and the text, spaces in front
   of the prefix or at the end. */
int printf_write_field(char *str, int len, int flags, int zeros, int pad, char *prefix, File *fp) {
    int i;

    if (pad && !(flags & LEFT)) {
        if (prefix && (flags & ZEROS))
            if (libc_fputs(prefix, fp) == EOF)
                return EOF;
        for (i = 0; i < pad; i++) {
            if (flags & ZEROS) {
                if (libc_putc('0', fp) == EOF)
                    return EOF;
            } else if (libc_putc(' ', fp) == EOF)
                return EOF;
        }
        if (prefix && !(flags & ZEROS))
            if (libc_fputs(prefix, fp))
                return EOF;
    } else if (prefix)
        if (libc_fputs(prefix, fp))
            return EOF;
    for (i = 0; i < zeros; i++)
        if (libc_putc('0', fp) == EOF)
            return EOF;
    for (i = 0; i < len; i++)
        if (libc_putc(*str++, fp) == EOF)
            return EOF;
    if (pad && (flags & LEFT))
        for (i = 0; i < pad; i++)
            if (libc_putc(' ', fp) == EOF)
                return EOF;
    i = len + zeros + pad;
    return prefix ? strlen(prefix) + i : i;
}

int libc_vfprintf_state(Reent *state, File *fp, const char *fmt, va_list ap);

int libc_vfprintf(File *fp, const char *fmt, va_list ap) {
    return libc_vfprintf_state(fp->state, fp, fmt, ap);
}

/* State machine over the format. While flags is 0 it copies text, otherwise each pass of the loop takes one character
   of the conversion. The state argument is overwritten with the one of the stream. */
int libc_vfprintf_state(Reent *state, File *fp, const char *fmt, va_list ap) {
    int flags, width, precision, count, len, zeros, pad, sign;
    char buf[PRINTF_BUFFER_SIZE];
    char ch;
    char *digits, *prefix, *str;
    long val;
    long long long_val;
    char type;
#ifndef NO_FLOATING_POINT
    double d;
#endif

    count = 0;
    NEXT_FIELD();
    STREAM_CHECK_STATE(fp);
    state = fp->state;
    for (;;) {
        if (!flags) {
            while (*fmt && *fmt != '%') {
                if (libc_putc(*fmt++, fp) == EOF)
                    return EOF;
                count++;
            }
            if (!*fmt)
                return count;
            flags |= IN_FIELD;
            fmt++;
        }
        switch (*fmt++) {
        case '\0':
            /* Bug: if the format ends inside a conversion, the loop runs on behind the terminator. */
            break;
        case '-':
            flags |= LEFT;
            continue;
        case '+':
            flags |= PLUS;
            continue;
        case ' ':
            flags |= SPACE;
            continue;
        case '#':
            flags |= PREFIX;
            continue;
        case '.':
            flags |= PRECISION;
            precision = 0;
            continue;
        case '0':
            if (!width && !(flags & PRECISION)) {
                flags |= ZEROS;
                continue;
            }
            /* otherwise a digit, falls through */
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            if (flags & PRECISION)
                precision = precision * 10 + fmt[-1] - '0';
            else
                width = width * 10 + fmt[-1] - '0';
            continue;
        case '*':
            if (flags & PRECISION)
                precision = va_arg(ap, int);
            else {
                width = va_arg(ap, int);
                if (width < 0) {
                    flags |= LEFT;
                    width = -width;
                }
            }
            continue;
        case 'h':
            flags |= SHORT;
            continue;
        case 'l':
            flags |= LONG;
            continue;
        case 'L':
            flags |= LONG_LONG;
            continue;
        case 'd':
        case 'i':
        case 'o':
        case 'u':
        case 'x':
        case 'X':
            if (flags & LONG_LONG) {
                long_val = va_arg(ap, long long);
                sign = (long_val > 0) - (long_val < 0);
            } else {
                /* LONG_LONG is never set in this branch */
                if (flags & (LONG | LONG_LONG))
                    val = va_arg(ap, long);
                else
                    val = va_arg(ap, int);
                sign = (val > 0) - (val < 0);
            }
            if (precision != NO_PRECISION)
                flags &= ~ZEROS;
            if (precision == NO_PRECISION)
                precision = 1;
            type = fmt[-1];
            /* 0 with a precision of 0 prints nothing, not even the padding */
            if (!precision && !sign)
                break;
            /* The goto and the len = 0 behind it have no effect, but are in the original. */
            if (flags & SHORT)
                digits = printf_short_digits(buf, (short)val, type);
            else {
                if (flags & LONG_LONG)
                    digits = printf_long_long_digits(buf, long_val, type);
                else
                    digits = printf_long_digits(buf, val, type);
                goto converted;
            }
            len = 0;
        converted:
            len = digits ? strlen(digits) : 0;
            zeros = 0;
            if (precision > len)
                zeros = precision - len;
            /* runs once (in the original too) */
            do {
                pad = 0;
                if (width > len + zeros)
                    pad = width - len - zeros;
            } while (0);
            if (type == 'd' || type == 'i') {
                if (sign < 0)
                    prefix = "-";
                else if (flags & PLUS)
                    prefix = "+";
                else if (flags & SPACE)
                    prefix = " ";
                else
                    prefix = 0;
            } else if (flags & PREFIX) {
                if (type == 'o')
                    prefix = "0";
                else if (type == 'x')
                    prefix = "0x";
                else if (type == 'X')
                    prefix = "0X";
                else
                    prefix = 0;
            } else
                prefix = 0;
            if (pad && prefix)
                pad -= strlen(prefix);
            len = printf_write_field(digits, len, flags, zeros, pad, prefix, fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
#ifndef NO_FLOATING_POINT
        case 'e':
        case 'f':
        case 'g':
        case 'E':
        case 'F':
        case 'G':
            d = va_arg(ap, double);
            if (precision == NO_PRECISION || precision < 0)
                precision = 6;
            digits = printf_double_text(state, buf, d, precision, width, fmt[-1], flags & PREFIX);
            len = digits ? strlen(digits) : 0;
            pad = 0;
            if (width > len)
                pad = width - len;
            if (d < 0.0)
                prefix = "-";
            else if (flags & PLUS)
                prefix = "+";
            else if (flags & SPACE)
                prefix = " ";
            else
                prefix = 0;
            if (pad && prefix)
                pad -= strlen(prefix);
            len = printf_write_field(digits, len, flags, 0, pad, prefix, fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
#endif
        case 's':
            str = va_arg(ap, char *);
            if (!str)
                str = "{null}";
            len = strlen(str);
            if (precision != NO_PRECISION && precision < len)
                len = precision;
            pad = 0;
            if (width > len)
                pad = width - len;
            len = printf_write_field(str, len, flags, 0, pad, "", fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
        case 'c':
            ch = va_arg(ap, char);
            pad = 0;
            if (width > 1)
                pad = width - 1;
            len = printf_write_field(&ch, 1, flags, 0, pad, "", fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
        case 'p':
            /* always 0x and eight digits, the width is ignored */
            digits = printf_long_digits(buf, va_arg(ap, long), 'x');
            precision = 8;
            len = digits ? strlen(digits) : 0;
            flags = ZEROS;
            zeros = 0;
            if (precision > len)
                zeros = precision - len;
            len = printf_write_field(digits, len, flags, zeros, 0, "0x", fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
        case 'n':
            if (flags & SHORT)
                *va_arg(ap, short *) = count;
            else
                *va_arg(ap, int *) = count;
            break;
        case '%':
            pad = 0;
            if (width > 1)
                pad = width - 1;
            len = printf_write_field("%", 1, flags, 0, pad, "", fp);
            if (len == EOF)
                return EOF;
            count += len;
            NEXT_FIELD();
            continue;
        default:
            /* unknown letters are skipped */
            continue;
        }
        NEXT_FIELD();
    }
}
