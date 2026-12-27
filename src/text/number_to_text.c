#include "common.h"
#include "text.h"

/* Works for bases up to 10. The number 0 comes out wrong, because '0' is added to its digit twice. */
void number_to_text(s16 number, u8 *text, s16 base) {
    u8 digits[12];
    s16 count;
    u8 *out;

    count = 0;
    out = text;
    if (number == 0) {
        count = 1;
        digits[0] = '0';
    }
    while (number) {
        digits[count++] = number % base;
        number /= base;
    }
    while (count)
        *out++ = digits[--count] + '0';
    *out = 0;
}
