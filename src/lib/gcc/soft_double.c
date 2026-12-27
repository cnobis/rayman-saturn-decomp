/* Software floating point (config/fp-bit.c of GCC 2.6.3). The SH-2 has no FPU, so the compiler calls these for every
   operation on a float or double. As in GCC's own makefile the file is compiled twice: directly for double, and through
   soft_float.c, which defines FLOAT, for float.

   Operands are unpacked, processed and packed again. In the unpacked form the implicit leading bit is explicit (at
   IMPLICIT_1). Below the fraction are NGARDS guard bits for rounding. */
#include "common.h"
#include "lib/fp_bit.h"

#ifdef FLOAT

#define FLO_type float
#define intfrac int            /* signed fraction */
#define FRAC_NBITS 32          /* width of an unpacked fraction, and of the stored one */
#define FRACBITS 23
#define NGARDS 7               /* guard bits */
#define GARDMASK 0x7f
#define GARDMSB 0x40
#define GARDROUND 0x3f
#define EXPBIAS 127
#define EXPMAX 0xff            /* exponent of infinities and NaNs */
#define QUIET_NAN 0x100000L

#define not_a_number float_not_a_number
#define pack float_pack
#define unpack float_unpack
#define add_parts float_add_parts
#define add __addsf3
#define subtract __subsf3
#define multiply_parts float_multiply_parts
#define multiply __mulsf3
#define divide_parts float_divide_parts
#define divide __divsf3
#define compare_parts float_compare_parts
#define compare __cmpsf2
#define test_equal __eqsf2
#define test_unequal __nesf2
#define test_greater __gtsf2
#define test_greater_or_equal __gesf2
#define test_less __ltsf2
#define test_less_or_equal __lesf2
#define from_long __floatsisf
#define to_long __fixsfsi
#define negate __negsf2
#define from_parts __make_fp

#else

#define FLO_type double
#define intfrac long long
#define FRAC_NBITS 64
#define FRACBITS 52
#define NGARDS 8
#define GARDMASK 0xff
#define GARDMSB 0x80
#define GARDROUND 0x7f
#define EXPBIAS 1023
#define EXPMAX 0x7ff
#define QUIET_NAN 0x8000000000000LL

#define not_a_number double_not_a_number
#define pack double_pack
#define unpack double_unpack
#define add_parts double_add_parts
#define add __adddf3
#define subtract __subdf3
#define multiply_parts double_multiply_parts
#define multiply __muldf3
#define divide_parts double_divide_parts
#define divide __divdf3
#define compare_parts double_compare_parts
#define compare __cmpdf2
#define test_equal __eqdf2
#define test_unequal __nedf2
#define test_greater __gtdf2
#define test_greater_or_equal __gedf2
#define test_less __ltdf2
#define test_less_or_equal __ledf2
#define from_long __floatsidf
#define to_long __fixdfsi
#define negate __negdf2
#define from_parts __make_dp

#endif

#define NORMAL_EXPMIN (-EXPBIAS + 1)
#define POINT (FRACBITS + NGARDS)                 /* position of the leading bit */
#define IMPLICIT_1 ((fractype)1 << POINT)
#define IMPLICIT_2 ((fractype)1 << (POINT + 1))   /* overflow: the fraction needs a shift to the right */
#define FRACHIGH ((fractype)1 << (FRAC_NBITS - 1))
#define DOUBLE_FRACTION_SHIFT 30                  /* distance between the leading bits of the two formats */

/* Shifts right by one and keeps the lost bit as a sticky bit for rounding. */
#define LSHIFT(a) { a = (a & 1) | (a >> 1); }

extern fp_number_type not_a_number;

static __inline__ fp_number_type *nan(void) {
    return &not_a_number;
}

static __inline__ int isnan(fp_number_type *x) {
    return x->class == CLASS_SNAN || x->class == CLASS_QNAN;
}

static __inline__ int isinf(fp_number_type *x) {
    return x->class == CLASS_INFINITY;
}

static __inline__ int iszero(fp_number_type *x) {
    return x->class == CLASS_ZERO;
}

/* Rounds half to even. Denormals are truncated. */
FLO_type pack(fp_number_type *src) {
    FLO_union_type dst;
    fractype fraction = src->fraction.ll;

    dst.bits.sign = src->sign;
    if (isnan(src)) {
        dst.bits.exp = EXPMAX;
        dst.bits.fraction = src->fraction.ll;
        dst.bits.fraction |= QUIET_NAN;
    } else if (isinf(src)) {
        dst.bits.exp = EXPMAX;
        dst.bits.fraction = 0;
    } else if (iszero(src)) {
        dst.bits.exp = 0;
        dst.bits.fraction = 0;
    } else if (fraction == 0) {
        dst.value = 0;
    } else if (src->normal_exp < NORMAL_EXPMIN) {
        /* Denormal: the fraction is shifted until the exponent fits. */
        int shift = NORMAL_EXPMIN - src->normal_exp;

        dst.bits.exp = 0;
        if (shift > FRAC_NBITS - NGARDS)
            fraction = 0;
        else
            fraction >>= shift;
        fraction >>= NGARDS;
        dst.bits.fraction = fraction;
    } else if (src->normal_exp > EXPBIAS) {
        dst.bits.exp = EXPMAX;
        dst.bits.fraction = 0;
    } else {
        dst.bits.exp = src->normal_exp + EXPBIAS;
        if ((fraction & GARDMASK) == GARDMSB) {
            if (fraction & (1 << NGARDS))
                fraction += GARDROUND + 1;
        } else {
            fraction += GARDROUND;
        }
        if (fraction >= IMPLICIT_2) {
            fraction >>= 1;
            dst.bits.exp += 1;
        }
        fraction >>= NGARDS;
        dst.bits.fraction = fraction;
    }
    return dst.value;
}

void unpack(FLO_union_type *src, fp_number_type *dst) {
    fractype fraction = src->bits.fraction;

    dst->sign = src->bits.sign;
    if (src->bits.exp == 0) {
        if (fraction == 0) {
            dst->class = CLASS_ZERO;
        } else {
            /* Denormal (normalized here) */
            dst->normal_exp = src->bits.exp - EXPBIAS + 1;
            fraction <<= NGARDS;
            dst->class = CLASS_NUMBER;
            while (fraction < IMPLICIT_1) {
                fraction <<= 1;
                dst->normal_exp--;
            }
            dst->fraction.ll = fraction;
        }
    } else if (src->bits.exp == EXPMAX) {
        if (fraction == 0) {
            dst->class = CLASS_INFINITY;
        } else {
            /* Bug in this version of GCC: the sign decides between the two kinds of NaN, where it should be the
               QUIET_NAN bit. pack sets that bit in either case. */
            if (dst->sign)
                dst->class = CLASS_SNAN;
            else
                dst->class = CLASS_QNAN;
            dst->fraction.ll = fraction;
        }
    } else {
        dst->normal_exp = src->bits.exp - EXPBIAS;
        dst->class = CLASS_NUMBER;
        dst->fraction.ll = (fraction << NGARDS) | IMPLICIT_1;
    }
}

/* Returns a, b or tmp. */
fp_number_type *add_parts(fp_number_type *a, fp_number_type *b, fp_number_type *tmp) {
    intfrac tfraction;
    int a_normal_exp, b_normal_exp;
    fractype a_fraction, b_fraction;
    int diff;

    if (isnan(a))
        return a;
    if (isnan(b))
        return b;
    if (isinf(a))
        return a;
    if (isinf(b))
        return b;
    if (iszero(b))
        return a;
    if (iszero(a))
        return b;

    a_normal_exp = a->normal_exp;
    b_normal_exp = b->normal_exp;
    a_fraction = a->fraction.ll;
    b_fraction = b->fraction.ll;

    /* Align the exponents by shifting the smaller number down. */
    diff = a_normal_exp - b_normal_exp;
    if (diff < 0)
        diff = -diff;
    if (diff < FRAC_NBITS) {
        while (a_normal_exp > b_normal_exp) {
            b_normal_exp++;
            LSHIFT(b_fraction);
        }
        while (b_normal_exp > a_normal_exp) {
            a_normal_exp++;
            LSHIFT(a_fraction);
        }
    } else if (a_normal_exp > b_normal_exp) {
        b_normal_exp = a_normal_exp;
        b_fraction = 0;
    } else {
        a_normal_exp = b_normal_exp;
        a_fraction = 0;
    }

    if (a->sign != b->sign) {
        if (a->sign)
            tfraction = -a_fraction + b_fraction;
        else
            tfraction = a_fraction - b_fraction;
        if (tfraction > 0) {
            tmp->sign = 0;
            tmp->normal_exp = a_normal_exp;
            tmp->fraction.ll = tfraction;
        } else {
            tmp->sign = 1;
            tmp->normal_exp = a_normal_exp;
            tmp->fraction.ll = -tfraction;
        }
        while (tmp->fraction.ll < IMPLICIT_1 && tmp->fraction.ll) {
            tmp->fraction.ll <<= 1;
            tmp->normal_exp--;
        }
    } else {
        tmp->sign = a->sign;
        tmp->normal_exp = a_normal_exp;
        tmp->fraction.ll = a_fraction + b_fraction;
    }
    tmp->class = CLASS_NUMBER;

    if (tmp->fraction.ll >= IMPLICIT_2) {
        LSHIFT(tmp->fraction.ll);
        tmp->normal_exp++;
    }
    return tmp;
}

FLO_type add(FLO_type arg_a, FLO_type arg_b) {
    fp_number_type a;
    fp_number_type b;
    fp_number_type tmp;
    fp_number_type *res;
    FLO_union_type au, bu;

    au.value = arg_a;
    bu.value = arg_b;
    unpack(&au, &a);
    unpack(&bu, &b);
    res = add_parts(&a, &b, &tmp);
    return pack(res);
}

FLO_type subtract(FLO_type arg_a, FLO_type arg_b) {
    fp_number_type a;
    fp_number_type b;
    fp_number_type tmp;
    fp_number_type *res;
    FLO_union_type au, bu;

    au.value = arg_a;
    bu.value = arg_b;
    unpack(&au, &a);
    unpack(&bu, &b);
    b.sign ^= 1;
    res = add_parts(&a, &b, &tmp);
    return pack(res);
}

/* The product of the fractions has twice their width (in high and low). */
fp_number_type *multiply_parts(fp_number_type *a, fp_number_type *b, fp_number_type *tmp) {
    fractype low = 0;
    fractype high = 0;

    if (isnan(a)) {
        a->sign = a->sign != b->sign;
        return a;
    }
    if (isnan(b)) {
        b->sign = a->sign != b->sign;
        return b;
    }
    if (isinf(a)) {
        if (iszero(b))
            return nan();
        a->sign = a->sign != b->sign;
        return a;
    }
    if (isinf(b)) {
        if (iszero(a))
            return nan();
        b->sign = a->sign != b->sign;
        return b;
    }
    if (iszero(a)) {
        a->sign = a->sign != b->sign;
        return a;
    }
    if (iszero(b)) {
        b->sign = a->sign != b->sign;
        return b;
    }

#ifdef FLOAT
    {
        long long answer = (unsigned long long)a->fraction.ll * (unsigned long long)b->fraction.ll;

        high = answer >> 32;
        low = answer;
    }
#else
    {
        /* No type holds 128 bits, so the product is put together from four 64-bit ones. */
        fractype nl = a->fraction.ll & 0xffffffff;
        fractype nh = a->fraction.ll >> 32;
        fractype ml = b->fraction.ll & 0xffffffff;
        fractype mh = b->fraction.ll >> 32;
        fractype pp_ll = ml * nl;
        fractype pp_hl = mh * nl;
        fractype pp_lh = ml * nh;
        fractype pp_hh = mh * nh;
        fractype res2 = 0;
        fractype res0 = 0;
        fractype ps_hh__ = pp_hl + pp_lh;

        if (ps_hh__ < pp_hl)
            res2 += 0x100000000LL;
        pp_hl = (ps_hh__ << 32) & 0xffffffff00000000LL;
        res0 = pp_ll + pp_hl;
        if (res0 < pp_ll)
            res2++;
        res2 += ((ps_hh__ >> 32) & 0xffffffffL) + pp_hh;
        high = res2;
        low = res0;
    }
#endif

    tmp->normal_exp = a->normal_exp + b->normal_exp;
    tmp->sign = a->sign != b->sign;
    /* Taking only the high word drops FRAC_NBITS of the product's 2 * POINT fraction bits. */
    tmp->normal_exp += FRAC_NBITS - POINT;

    while (high >= IMPLICIT_2) {
        tmp->normal_exp++;
        if (high & 1) {
            low >>= 1;
            low |= FRACHIGH;
        }
        high >>= 1;
    }
    while (high < IMPLICIT_1) {
        tmp->normal_exp--;
        high <<= 1;
        if (low & FRACHIGH)
            high |= 1;
        low <<= 1;
    }

    /* Exactly half as far as the guard bits show. Round up to even, or because low has further bits. */
    if ((high & GARDMASK) == GARDMSB) {
        if (high & (1 << NGARDS))
            high += GARDROUND + 1;
        else if (low)
            high += GARDROUND + 1;
    }

    tmp->fraction.ll = high;
    tmp->class = CLASS_NUMBER;
    return tmp;
}

FLO_type multiply(FLO_type arg_a, FLO_type arg_b) {
    fp_number_type a;
    fp_number_type b;
    fp_number_type tmp;
    fp_number_type *res;
    FLO_union_type au, bu;

    au.value = arg_a;
    bu.value = arg_b;
    unpack(&au, &a);
    unpack(&bu, &b);
    res = multiply_parts(&a, &b, &tmp);
    return pack(res);
}

/* Shift and subtract (one quotient bit per iteration). The result goes into a. */
fp_number_type *divide_parts(fp_number_type *a, fp_number_type *b, fp_number_type *tmp) {
    fractype bit, numerator, denominator, quotient;

    if (isnan(a))
        return a;
    if (isnan(b))
        return b;
    if (isinf(a) || iszero(a)) {
        if (a->class == b->class)
            return nan();
        return a;
    }
    a->sign = a->sign ^ b->sign;
    if (isinf(b)) {
        a->fraction.ll = 0;
        a->normal_exp = 0;
        return a;
    }
    if (iszero(b)) {
        /* Bug in this version of GCC: a is made infinite, but b, the zero, is returned. x / 0 gives 0. */
        a->class = CLASS_INFINITY;
        return b;
    }

    a->normal_exp = a->normal_exp - b->normal_exp;
    numerator = a->fraction.ll;
    denominator = b->fraction.ll;
    if (numerator < denominator) {
        numerator *= 2;
        a->normal_exp--;
    }
    bit = IMPLICIT_1;
    quotient = 0;
    while (bit) {
        if (numerator >= denominator) {
            quotient |= bit;
            numerator -= denominator;
        }
        bit >>= 1;
        numerator *= 2;
    }

    if ((quotient & GARDMASK) == GARDMSB) {
        if (quotient & (1 << NGARDS))
            quotient += GARDROUND + 1;
        else if (numerator)
            quotient += GARDROUND + 1;
    }
    a->fraction.ll = quotient;
    return a;
}

FLO_type divide(FLO_type arg_a, FLO_type arg_b) {
    fp_number_type a;
    fp_number_type b;
    fp_number_type tmp;
    fp_number_type *res;
    FLO_union_type au, bu;

    au.value = arg_a;
    bu.value = arg_b;
    unpack(&au, &a);
    unpack(&bu, &b);
    res = divide_parts(&a, &b, &tmp);
    return pack(res);
}

/* Returns -1, 0 or 1. With a NaN on either side it returns 1. */
int compare_parts(fp_number_type *a, fp_number_type *b) {
    if (isnan(a) || isnan(b))
        return 1;
    if (isinf(a) && isinf(b))
        return b->sign - a->sign;
    if (isinf(a))
        return a->sign ? -1 : 1;
    if (isinf(b))
        return b->sign ? 1 : -1;
    if (iszero(a) && iszero(b))
        return 0;
    if (iszero(a))
        return b->sign ? 1 : -1;
    if (iszero(b))
        return a->sign ? -1 : 1;
    if (a->sign != b->sign)
        return a->sign ? -1 : 1;
    if (a->normal_exp > b->normal_exp)
        return a->sign ? -1 : 1;
    if (a->normal_exp < b->normal_exp)
        return a->sign ? 1 : -1;
    if (a->fraction.ll > b->fraction.ll)
        return a->sign ? -1 : 1;
    if (a->fraction.ll < b->fraction.ll)
        return a->sign ? 1 : -1;
    return 0;
}

int compare(FLO_type arg_a, FLO_type arg_b) {
    fp_number_type a;
    fp_number_type b;
    FLO_union_type au, bu;

    au.value = arg_a;
    bu.value = arg_b;
    unpack(&au, &a);
    unpack(&bu, &b);
    return compare_parts(&a, &b);
}

/* The compiler compares the result with 0 using the same operator. UNORDERED is chosen so that every comparison with a
   NaN is false except !=. */
#define COMPARISON(NAME, UNORDERED)            \
    int NAME(FLO_type arg_a, FLO_type arg_b) { \
        fp_number_type a;                      \
        fp_number_type b;                      \
        FLO_union_type au, bu;                 \
                                               \
        au.value = arg_a;                      \
        bu.value = arg_b;                      \
        unpack(&au, &a);                       \
        unpack(&bu, &b);                       \
        if (isnan(&a) || isnan(&b))            \
            return UNORDERED;                  \
        return compare_parts(&a, &b);          \
    }

COMPARISON(test_equal, 1)
COMPARISON(test_unequal, 1)
COMPARISON(test_greater, -1)
COMPARISON(test_greater_or_equal, -1)
COMPARISON(test_less, 1)
COMPARISON(test_less_or_equal, 1)

FLO_type from_long(long arg_a) {
    fp_number_type in;

    in.class = CLASS_NUMBER;
    in.sign = arg_a < 0;
    if (!arg_a) {
        in.class = CLASS_ZERO;
    } else {
        in.normal_exp = POINT;
        if (in.sign) {
            /* -(LONG_MIN) overflows */
            if (arg_a == 0x80000000)
                return -2147483648.0;
            in.fraction.ll = (-arg_a);
        } else
            in.fraction.ll = arg_a;
        while (in.fraction.ll < IMPLICIT_1) {
            in.fraction.ll <<= 1;
            in.normal_exp -= 1;
        }
    }
    return pack(&in);
}

/* Truncates. Out of range values saturate, but this version of GCC has the limits for the two infinities swapped. */
long to_long(FLO_type arg_a) {
    fp_number_type a;
    long tmp;
    FLO_union_type au;

    au.value = arg_a;
    unpack(&au, &a);
    if (iszero(&a))
        return 0;
    if (isnan(&a))
        return 0;
    if (isinf(&a))
        return a.sign ? 0x7fffffff : (-0x7fffffff - 1);
    if (a.normal_exp < 0)
        return 0;
    if (a.normal_exp > 30)
        return a.sign ? (-0x7fffffff - 1) : 0x7fffffff;
    tmp = a.fraction.ll >> (POINT - a.normal_exp);
    return a.sign ? (-tmp) : (tmp);
}

FLO_type negate(FLO_type arg_a) {
    fp_number_type a;
    FLO_union_type au;

    au.value = arg_a;
    unpack(&au, &a);
    a.sign = !a.sign;
    return pack(&a);
}

/* Second half of the conversions between float and double, which exchange the unpacked parts */
FLO_type from_parts(fp_class_type class, unsigned int sign, int exp, fractype frac) {
    fp_number_type in;

    in.class = class;
    in.sign = sign;
    in.normal_exp = exp;
    in.fraction.ll = frac;
    return pack(&in);
}

#ifdef FLOAT
double __extendsfdf2(float arg_a) {
    fp_number_type in;
    FLO_union_type au;

    au.value = arg_a;
    unpack(&au, &in);
    return __make_dp(in.class, in.sign, in.normal_exp, (unsigned long long)in.fraction.ll << DOUBLE_FRACTION_SHIFT);
}
#else
float __truncdfsf2(double arg_a) {
    fp_number_type in;
    FLO_union_type au;

    au.value = arg_a;
    unpack(&au, &in);
    return __make_fp(in.class, in.sign, in.normal_exp, in.fraction.ll >> DOUBLE_FRACTION_SHIFT);
}
#endif
