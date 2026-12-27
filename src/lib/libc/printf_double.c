/* %e, %f and %g. double_to_digits returns the digits and the position of the point, and the functions here put them
   together. The minus sign is up to the callers. */
#include "common.h"
#include "lib/bigint.h"
#include "lib/libc.h"

/* %f. type is never read, and mode is always DIGITS_AFTER_POINT. */
void printf_fixed_text(Reent *state, char *buf, double value, int places, char type, int point, int mode) {
    int point_place;
    int sign;
    char *p, *start, *end;

    start = p = double_to_digits(state, value, mode, places, &point_place, &sign, &end);

    if (point_place == NOT_FINITE) {
        strcpy(buf, p);
        return;
    }
    while (*p && point_place > 0) {
        *buf++ = *p++;
        point_place--;
    }
    while (point_place > 0) {
        *buf++ = '0';
        point_place--;
    }

    if (point || *p) {
        if (p == start)
            *buf++ = '0';
        *buf++ = '.';
        while (point_place < 0 && places > 0) {
            *buf++ = '0';
            point_place++;
            places--;
        }
        while (*p && places > 0) {
            *buf++ = *p++;
            places--;
        }
        while (places > 0) {
            *buf++ = '0';
            places--;
        }
    }
    *buf++ = '\0';
}

/* %e with an exponent of two or three digits. %g uses it too and gets no trailing zeros. */
void printf_exponent_text(Reent *state, char *buf, double value, int precision, char type, int point) {
    int sign;
    char *end;
    char *p;
    int exponent;
    int digit;
    int places = precision;

    p = double_to_digits(state, value, DIGITS_SIGNIFICANT, precision + 1, &exponent, &sign, &end);

    if (exponent == NOT_FINITE) {
        strcpy(buf, p);
        return;
    }

    *buf++ = *p++;
    if (point || places != 0)
        *buf++ = '.';

    while (*p && places > 0) {
        *buf++ = *p++;
        places--;
    }

    if (type == 'g')
        type = 'e';
    else if (type == 'G')
        type = 'E';
    else {
        while (places > 0) {
            *buf++ = '0';
            places--;
        }
    }

    *buf++ = type;
    /* double_to_digits counts from in front of the first digit */
    exponent--;
    if (exponent < 0) {
        *buf++ = '-';
        exponent = -exponent;
    } else {
        *buf++ = '+';
    }
    if (exponent > 99) {
        digit = exponent / 100;
        *buf++ = digit + '0';
        exponent -= digit * 100;
    }
    digit = exponent / 10;
    *buf++ = digit + '0';
    exponent -= digit * 10;
    *buf++ = exponent + '0';

    *buf++ = '\0';
}

/* fcvt, except that places counts all digits if the value is between -1 and 1. Without a buf the state's text_buffer
   is used. Its size allows only for the digits after the point, so a large value overflows it. Never called. */
char *libc_fcvt_digits(double value, int places, int *point_place, int *sign, char *buf) {
    char *start;
    char *p;
    char *end;
    int done = 0;

    if (buf == 0) {
        if (libc_current_state->text_buffer_size <= places) {
            buf = libc_realloc_state(libc_current_state, libc_current_state->text_buffer, places + 1);
            if (buf == 0)
                return 0;
            libc_current_state->text_buffer_size = places + 1;
            libc_current_state->text_buffer = buf;
        }

        buf = libc_current_state->text_buffer;
    }

    start = buf;

    if (value < 1.0 && value > -1.0) {
        p = double_to_digits(libc_current_state, value, DIGITS_SIGNIFICANT, places, point_place, sign, &end);
    } else {
        p = double_to_digits(libc_current_state, value, DIGITS_AFTER_POINT, places, point_place, sign, &end);
    }

    while (p < end) {
        *buf++ = *p++;
        done++;
    }
    while (done < places) {
        *buf++ = '0';
        done++;
    }
    *buf++ = '\0';
    return start;
}

/* ecvt. Never called. */
char *libc_ecvt_digits(double value, int count, int *point_place, int *sign, char *buf) {
    char *start;
    char *p;
    char *end;
    int done = 0;

    if (buf == 0) {
        if (libc_current_state->text_buffer_size <= count) {
            buf = libc_realloc_state(libc_current_state, libc_current_state->text_buffer, count + 1);
            if (buf == 0)
                return 0;
            libc_current_state->text_buffer_size = count + 1;
            libc_current_state->text_buffer = buf;
        }

        buf = libc_current_state->text_buffer;
    }

    start = buf;

    p = double_to_digits(libc_current_state, value, DIGITS_SIGNIFICANT, count, point_place, sign, &end);

    while (p < end) {
        *buf++ = *p++;
        done++;
    }
    while (done < count) {
        *buf++ = '0';
        done++;
    }
    *buf++ = '\0';
    return start;
}

/* %g. Unlike standard C it writes 0.0001 with an exponent. */
char *printf_general_text(Reent *state, double value, int count, char *buf, char type, int point) {
    char *start = buf;

    if (value < 0) {
        value = -value;
    }

    if (value == 0) {
        *buf++ = '0';
        *buf = '\0';
    } else if (0.0001 >= value || value >= power_of_ten(count)) {
        printf_exponent_text(state, buf, value, count - 1, type, point);
    } else {
        int point_place;
        int sign;
        char *end;
        char *p;

        if (value < 1.0) {
            p = double_to_digits(state, value, DIGITS_AFTER_POINT, count, &point_place, &sign, &end);
        } else {
            p = double_to_digits(state, value, DIGITS_SIGNIFICANT, count, &point_place, &sign, &end);
        }

        if (point_place == NOT_FINITE) {
            strcpy(buf, p);
            return start;
        }
        while (*p && point_place > 0) {
            *buf++ = *p++;
            point_place--;
            count--;
        }
        while (point_place > 0 && count > 0) {
            *buf++ = '0';
            point_place--;
            count--;
        }

        if (point || *p) {
            if (buf == start)
                *buf++ = '0';
            *buf++ = '.';
            while (point_place < 0 && count > 0) {
                *buf++ = '0';
                point_place++;
                count--;
            }
            while (*p && count > 0) {
                *buf++ = *p++;
                count--;
            }
            if (point) {
                while (count > 0) {
                    *buf++ = '0';
                    count--;
                }
            }
        }
        *buf++ = '\0';
    }

    return start;
}

/* point is the # flag. width is never read, since the caller does the padding. */
char *printf_double_text(Reent *state, char *buffer, double value, int precision, int width, char type, int point) {
    switch (type) {
    case 'f':
    case 'F':
        printf_fixed_text(state, buffer, value, precision, type, precision == 0 ? point : 1, DIGITS_AFTER_POINT);
        break;
    case 'g':
    case 'G':
        if (precision == 0)
            precision = 1;
        printf_general_text(state, value, precision, buffer, type, point);
        break;
    case 'e':
    case 'E':
        printf_exponent_text(state, buffer, value, precision, type, point);
    }
    return buffer;
}
