/* Arbitrary-length integers. This is newlib's mprec.c by David M. Gay.

   bigint_multiply_add, bigint_multiply_power_of_five and bigint_shift_left may free their argument, so only the
   result can be used after the call. A failed allocation is only noticed in bigint_allocate itself. */
#include "common.h"
#include "lib/bigint.h"
#include "lib/libc.h"

/* A new integer is larger than necessary, because sizeof(Bigint) is passed to calloc as a number of words. */
Bigint *bigint_allocate(Reent *state, int size_class) {
    int capacity;
    Bigint *a;

    if (state->free_bigints == 0) {
        state->free_bigints = libc_calloc_state(state, sizeof(Bigint *), ALL_BIGINTS + 1);
        if (state->free_bigints == 0)
            return 0;
    }
    if ((a = state->free_bigints[size_class]) != 0) {
        state->free_bigints[size_class] = a->next;
    } else {
        capacity = 1 << size_class;
        a = libc_calloc_state(state, sizeof(Bigint) + (capacity - 1), sizeof(long));
        if (a == 0)
            return 0;
        a->size_class = size_class;
        a->capacity = capacity;
        a->chain = state->free_bigints[ALL_BIGINTS];
        state->free_bigints[ALL_BIGINTS] = a;
    }
    a->sign = a->length = 0;
    return a;
}

void bigint_free(Reent *state, Bigint *a) {
    if (a) {
        a->next = state->free_bigints[a->size_class];
        state->free_bigints[a->size_class] = a;
    }
}

Bigint *bigint_multiply_add(Reent *state, Bigint *a, int factor, int addend) {
    int i, length;
    unsigned long *x, low;
    unsigned long word, high;
    Bigint *larger;

    length = a->length;
    x = a->words;
    i = 0;
    do {
        word = *x;
        low = (word & 0xffff) * factor + addend;
        high = (word >> 16) * factor + (low >> 16);
        addend = (int)(high >> 16);
        *x++ = (high << 16) + (low & 0xffff);
    } while (++i < length);
    if (addend) {
        if (length >= a->capacity) {
            larger = bigint_allocate(state, a->size_class + 1);
            COPY_BIGINT(larger, a);
            bigint_free(state, a);
            a = larger;
        }
        a->words[length++] = addend;
        a->length = length;
    }
    return a;
}

/* s has count digits with a point behind the first before_point. first_nine is the value of the first nine digits,
   which the caller has parsed already. Never called. */
Bigint *bigint_from_digits(Reent *state, const char *s, int before_point, int count, unsigned long first_nine) {
    Bigint *a;
    int i, size_class;
    long words, room;

    words = (count + 8) / 9;
    for (size_class = 0, room = 1; words > room; room <<= 1, size_class++)
        ;
    a = bigint_allocate(state, size_class);
    a->words[0] = first_nine;
    a->length = 1;
    i = 9;
    if (9 < before_point) {
        s += 9;
        do
            a = bigint_multiply_add(state, a, 10, *s++ - '0');
        while (++i < before_point);
        s++;
    } else
        s += 10;
    for (; i < count; i++)
        a = bigint_multiply_add(state, a, 10, *s++ - '0');
    return a;
}

int count_leading_zero_bits(unsigned long x) {
    int count = 0;

    if (!(x & 0xffff0000)) {
        count = 16;
        x <<= 16;
    }
    if (!(x & 0xff000000)) {
        count += 8;
        x <<= 8;
    }
    if (!(x & 0xf0000000)) {
        count += 4;
        x <<= 4;
    }
    if (!(x & 0xc0000000)) {
        count += 2;
        x <<= 2;
    }
    if (!(x & 0x80000000)) {
        count++;
        if (!(x & 0x40000000))
            return 32;
    }
    return count;
}

/* Returns the shift, or 32 if the word is 0. */
int strip_trailing_zero_bits(unsigned long *word) {
    int count;
    unsigned long x = *word;

    if (x & 7) {
        if (x & 1)
            return 0;
        if (x & 2) {
            *word = x >> 1;
            return 1;
        }
        *word = x >> 2;
        return 2;
    }
    count = 0;
    if (!(x & 0xffff)) {
        count = 16;
        x >>= 16;
    }
    if (!(x & 0xff)) {
        count += 8;
        x >>= 8;
    }
    if (!(x & 0xf)) {
        count += 4;
        x >>= 4;
    }
    if (!(x & 0x3)) {
        count += 2;
        x >>= 2;
    }
    if (!(x & 1)) {
        count++;
        x >>= 1;
        if (!x)
            return 32;
    }
    *word = x;
    return count;
}

Bigint *bigint_from_int(Reent *state, int i) {
    Bigint *a;

    a = bigint_allocate(state, 1);
    a->words[0] = i;
    a->length = 1;
    return a;
}

Bigint *bigint_multiply(Reent *state, Bigint *a, Bigint *b) {
    Bigint *product;
    int size_class, a_length, b_length, length;
    unsigned long carry, factor, low;
    unsigned long *x, *x_start, *x_end, *xb, *xb_end, *to, *row;
    unsigned long high;

    if (a->length < b->length) {
        product = a;
        a = b;
        b = product;
    }
    size_class = a->size_class;
    a_length = a->length;
    b_length = b->length;
    length = a_length + b_length;
    if (length > a->capacity)
        size_class++;
    product = bigint_allocate(state, size_class);
    for (x = product->words, x_start = x + length; x < x_start; x++)
        *x = 0;
    x_start = a->words;
    x_end = x_start + a_length;
    xb = b->words;
    xb_end = xb + b_length;
    row = product->words;
    for (; xb < xb_end; xb++, row++) {
        if ((factor = *xb & 0xffff) != 0) {
            x = x_start;
            to = row;
            carry = 0;
            do {
                low = (*x & 0xffff) * factor + (*to & 0xffff) + carry;
                carry = low >> 16;
                high = (*x++ >> 16) * factor + (*to >> 16) + carry;
                carry = high >> 16;
                STORE_HALVES(to, high, low);
            } while (x < x_end);
            *to = carry;
        }
        /* the high half of b's word (16 bits further left in the product) */
        if ((factor = *xb >> 16) != 0) {
            x = x_start;
            to = row;
            carry = 0;
            high = *to;
            do {
                low = (*x & 0xffff) * factor + (*to >> 16) + carry;
                carry = low >> 16;
                STORE_HALVES(to, low, high);
                high = (*x++ >> 16) * factor + (*to & 0xffff) + carry;
                carry = high >> 16;
            } while (x < x_end);
            *to = high;
        }
    }
    for (row = product->words, to = row + length; length > 0 && !*--to; --length)
        ;
    product->length = length;
    return product;
}

INCLUDE_ASM(main, small_powers_of_five);
extern const int small_powers_of_five[3]; /* 5 to the powers 1 to 3 */

/* The low two bits of power are handled by a table, the rest by repeated squaring. The squares 5^4, 5^8, 5^16 and so
   on are cached in the state. */
Bigint *bigint_multiply_power_of_five(Reent *state, Bigint *a, int power) {
    Bigint *product, *five, *square;
    int i;

    if ((i = power & 3) != 0)
        a = bigint_multiply_add(state, a, small_powers_of_five[i - 1], 0);

    if (!(power >>= 2))
        return a;
    if (!(five = state->powers_of_five)) {
        five = state->powers_of_five = bigint_from_int(state, 625);
        five->next = 0;
    }
    for (;;) {
        if (power & 1) {
            product = bigint_multiply(state, a, five);
            bigint_free(state, a);
            a = product;
        }
        if (!(power >>= 1))
            break;
        if (!(square = five->next)) {
            square = five->next = bigint_multiply(state, five, five);
            square->next = 0;
        }
        five = square;
    }
    return a;
}

Bigint *bigint_shift_left(Reent *state, Bigint *a, int bits) {
    int i, size_class, words, length;
    Bigint *shifted;
    unsigned long *x, *to, *x_end, carry;

    words = bits >> 5;
    size_class = a->size_class;
    length = words + a->length + 1;
    for (i = a->capacity; length > i; i <<= 1)
        size_class++;
    shifted = bigint_allocate(state, size_class);
    to = shifted->words;
    for (i = 0; i < words; i++)
        *to++ = 0;
    x = a->words;
    x_end = x + a->length;
    if (bits &= 0x1f) {
        /* size_class is reused for the opposite shift */
        size_class = 32 - bits;
        carry = 0;
        do {
            *to++ = *x << bits | carry;
            carry = *x++ >> size_class;
        } while (x < x_end);
        if ((*to = carry) != 0)
            ++length;
    } else
        do
            *to++ = *x++;
        while (x < x_end);
    shifted->length = length - 1;
    bigint_free(state, a);
    return shifted;
}

/* Ignores the signs. */
int bigint_compare(Bigint *a, Bigint *b) {
    unsigned long *xa, *a_start, *xb, *b_start;
    int i, length;

    i = a->length;
    length = b->length;
    if (i -= length)
        return i;
    a_start = a->words;
    xa = a_start + length;
    b_start = b->words;
    xb = b_start + length;
    for (;;) {
        if (*--xa != *--xb)
            return *xa < *xb ? -1 : 1;
        if (xa <= a_start)
            break;
    }
    return 0;
}

/* Returns the absolute difference. The sign is set if b is greater. */
Bigint *bigint_subtract(Reent *state, Bigint *a, Bigint *b) {
    Bigint *difference;
    int i, a_length, b_length;
    long borrow, low;
    unsigned long *xa, *a_end, *xb, *b_end, *to;
    long high;

    i = bigint_compare(a, b);
    if (!i) {
        difference = bigint_allocate(state, 0);
        difference->length = 1;
        difference->words[0] = 0;
        return difference;
    }
    if (i < 0) {
        difference = a;
        a = b;
        b = difference;
        i = 1;
    } else
        i = 0;
    difference = bigint_allocate(state, a->size_class);
    difference->sign = i;
    a_length = a->length;
    xa = a->words;
    a_end = xa + a_length;
    b_length = b->length;
    xb = b->words;
    b_end = xb + b_length;
    to = difference->words;
    borrow = 0;
    do {
        low = (*xa & 0xffff) - (*xb & 0xffff) + borrow;
        borrow = low >> 16;
        high = (*xa++ >> 16) - (*xb++ >> 16) + borrow;
        borrow = high >> 16;
        STORE_HALVES(to, high, low);
    } while (xb < b_end);
    while (xa < a_end) {
        low = (*xa & 0xffff) + borrow;
        borrow = low >> 16;
        high = (*xa++ >> 16) + borrow;
        borrow = high >> 16;
        STORE_HALVES(to, high, low);
    }
    while (!*--to)
        a_length--;
    difference->length = a_length;
    return difference;
}

/* Distance to the next larger double. Never called. */
double double_last_place_unit(double d) {
    long high;
    double unit;

    high = (HIGH_WORD(d) & EXPONENT_MASK) - (DOUBLE_BITS - 1) * EXPONENT_STEP;
    if (high > 0) {
        HIGH_WORD(unit) = high;
        LOW_WORD(unit) = 0;
    } else {
        /* denormal: a single bit of the fraction */
        high = -high >> EXPONENT_SHIFT;
        if (high < EXPONENT_SHIFT) {
            HIGH_WORD(unit) = 0x80000 >> high;
            LOW_WORD(unit) = 0;
        } else {
            HIGH_WORD(unit) = 0;
            high -= EXPONENT_SHIFT;
            LOW_WORD(unit) = high >= 31 ? 1 : 1 << 31 - high;
        }
    }
    return unit;
}

/* Returns the top 53 bits scaled to the range from 1 to 2. *bits is the number of bits in the highest word. */
double bigint_to_double(Bigint *a, int *bits) {
    unsigned long *x, *start, low, high, next;
    int shift;
    double d;

    start = a->words;
    x = start + a->length;
    high = *--x;
    shift = count_leading_zero_bits(high);
    *bits = 32 - shift;
    if (shift < EXPONENT_BITS) {
        HIGH_WORD(d) = EXPONENT_OF_ONE | high >> EXPONENT_BITS - shift;
        low = x > start ? *--x : 0;
        LOW_WORD(d) = high << (32 - EXPONENT_BITS) + shift | low >> EXPONENT_BITS - shift;
        goto done;
    }
    next = x > start ? *--x : 0;
    if (shift -= EXPONENT_BITS) {
        HIGH_WORD(d) = EXPONENT_OF_ONE | high << shift | next >> 32 - shift;
        high = x > start ? *--x : 0;
        LOW_WORD(d) = next << shift | high >> 32 - shift;
    } else {
        HIGH_WORD(d) = EXPONENT_OF_ONE | high;
        LOW_WORD(d) = next;
    }
done:
    return d;
}

/* d = result * 2^*exponent, and the result is odd. *bits is its length in bits. */
Bigint *bigint_from_double(Reent *state, double d, int *exponent, int *bits) {
    Bigint *a;
    int biased, words, shift;
    unsigned long *x, low, high;

    a = bigint_allocate(state, 1);
    x = a->words;

    high = HIGH_WORD(d) & FRACTION_MASK;
    HIGH_WORD(d) &= ~SIGN_BIT;
    if ((biased = (int)(HIGH_WORD(d) >> EXPONENT_SHIFT)) != 0)
        high |= EXPONENT_STEP;
    if ((low = LOW_WORD(d)) != 0) {
        if ((shift = strip_trailing_zero_bits(&low)) != 0) {
            x[0] = low | high << 32 - shift;
            high >>= shift;
        } else
            x[0] = low;
        words = a->length = (x[1] = high) ? 2 : 1;
    } else {
        shift = strip_trailing_zero_bits(&high);
        x[0] = high;
        words = a->length = 1;
        shift += 32;
    }
    if (biased) {
        *exponent = biased - EXPONENT_BIAS - (DOUBLE_BITS - 1) + shift;
        *bits = DOUBLE_BITS - shift;
    } else {
        *exponent = biased - EXPONENT_BIAS - (DOUBLE_BITS - 1) + 1 + shift;
        *bits = 32 * words - count_leading_zero_bits(x[words - 1]);
    }
    return a;
}

/* Never called. */
double bigint_ratio(Bigint *a, Bigint *b) {
    double a_part, b_part;
    int exponent, a_bits, b_bits;

    a_part = bigint_to_double(a, &a_bits);
    b_part = bigint_to_double(b, &b_bits);
    exponent = a_bits - b_bits + 32 * (a->length - b->length);
    if (exponent > 0)
        HIGH_WORD(a_part) += exponent * EXPONENT_STEP;
    else {
        exponent = -exponent;
        HIGH_WORD(b_part) += exponent * EXPONENT_STEP;
    }
    return a_part / b_part;
}

/* powers_of_ten, big_powers_of_ten and the reciprocals of the latter, which are never read */
INCLUDE_ASM(main, powers_of_ten);

/* power must not be negative. 1e24 is in the table but still goes through the loop. */
double power_of_ten(int power) {
    double result = 1.0;

    if (power < 24)
        return powers_of_ten[power];
    while (power > 0) {
        result *= 10;
        power--;
    }
    return result;
}
