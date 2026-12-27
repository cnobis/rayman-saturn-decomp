/* Arbitrary-length integers and the layout of a double. Both are for converting a double to digits. From David M. Gay's
   code in newlib. */
#ifndef LIB_BIGINT_H
#define LIB_BIGINT_H

#include "lib/libc.h"

/* Freed integers go to a free list for their size class and are reused. */
typedef struct Bigint {
    struct Bigint *next;    /* next in the free list, or the next larger power of five */
    int size_class;
    int capacity;           /* 1 << size_class (in words) */
    int sign;               /* 1 if negative */
    int length;             /* words in use (at least 1) */
    struct Bigint *chain;   /* see ALL_BIGINTS */
    unsigned long words[1]; /* least significant first */
} Bigint;

/* free_bigints[15] chains every integer that was ever allocated. None gets large enough to need that size class. */
#define ALL_BIGINTS 15

/* The high word of a double holds the sign, the exponent and 20 of the 52 fraction bits. The leading 1 of the
   fraction is implied. */
#define HIGH_WORD(d) ((unsigned long *)&d)[0]
#define LOW_WORD(d) ((unsigned long *)&d)[1]
#define SIGN_BIT 0x80000000
#define EXPONENT_MASK 0x7ff00000
#define EXPONENT_SHIFT 20
#define EXPONENT_STEP 0x100000     /* 1 in the exponent (also the position of the implied 1) */
#define EXPONENT_OF_ONE 0x3ff00000 /* of numbers from 1 up to 2 */
#define EXPONENT_BIAS 1023
#define EXPONENT_BITS 11
#define FRACTION_MASK 0xfffff
#define DOUBLE_BITS 53             /* fraction bits with the implied 1 */

/* All arithmetic is done on 16-bit halves, whose products and carries fit into 32 bits. */
#define STORE_HALVES(to, high, low) \
    (((unsigned short *)to)[0] = (unsigned short)high, ((unsigned short *)to)[1] = (unsigned short)low, to++)

/* The cast keeps GCC from expanding memcpy inline. */
#define COPY_BIGINT(to, from)                                                  \
    CALLED_AS(void *(*)(void *, const void *, unsigned long), memcpy)          \
    (&to->sign, &from->sign, from->length * sizeof(long) + 2 * sizeof(int))

/* 1 to 1e24, and 1e16, 1e32, 1e64, 1e128, 1e256 */
extern const double powers_of_ten[];
extern const double big_powers_of_ten[];

/* Modes of double_to_digits. The digits after the last one asked for are rounded. */
#define DIGITS_SHORTEST 0 /* fewest digits that read back as the same double */
#define DIGITS_SIGNIFICANT 2
#define DIGITS_AFTER_POINT 3

/* Position of the point for infinity and NaN */
#define NOT_FINITE 9999

/* lib/libc/double_to_digits.c */
char *double_to_digits(Reent *state, double d, int mode, int count, int *point_place, int *sign, char **end);

/* lib/libc/bigint.c */
Bigint *bigint_allocate(Reent *state, int size_class);
void bigint_free(Reent *state, Bigint *a);
Bigint *bigint_multiply_add(Reent *state, Bigint *a, int factor, int addend);
int count_leading_zero_bits(unsigned long x);
Bigint *bigint_from_int(Reent *state, int i);
Bigint *bigint_multiply(Reent *state, Bigint *a, Bigint *b);
Bigint *bigint_multiply_power_of_five(Reent *state, Bigint *a, int power);
Bigint *bigint_shift_left(Reent *state, Bigint *a, int bits);
int bigint_compare(Bigint *a, Bigint *b);
Bigint *bigint_subtract(Reent *state, Bigint *a, Bigint *b);
Bigint *bigint_from_double(Reent *state, double d, int *exponent, int *bits);
double power_of_ten(int power);

#endif
