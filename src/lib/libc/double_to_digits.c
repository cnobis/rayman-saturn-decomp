/* newlib's _dtoa_r, after David M. Gay's dtoa.

   d is written as value / scale * 10^power with two big integers and 1 <= value / scale < 10. The integer part of the
   quotient is the first digit. The remainder times ten gives the next one, and so on.

   For the shortest result, margin_below and margin_above say how far a number can be from d and still read back as d.
   The loop ends as soon as the digits are within the margins.

   Big integers are slow, so two shortcuts are tried first. Up to 14 digits are computed in floating point together
   with an error bound, and if the bound can't rule out a wrong digit the result is thrown away. Whole numbers below
   1e15 are divided in floating point without any error. */
#include "common.h"
#include "lib/bigint.h"
#include "lib/libc.h"

#define LOG10_OF_2 0.301029995663981
#define LOG10_OF_1_5 0.1760912590558
#define LOG10_SLOPE_AT_1_5 0.289529654602168

#define EXACT_POWERS 22 /* largest power of ten that a double holds exactly */
#define QUICK_DIGITS 14 /* most digits to try in floating point */
#define WHOLE_POWER 14  /* for the whole number shortcut */
#define BIG_POWERS 5    /* entries of big_powers_of_ten */
#define BEYOND_BIG_POWERS 0x10
/* The smallest denormal is 2^-LOWEST_EXPONENT. */
#define LOWEST_EXPONENT (EXPONENT_BIAS + (DOUBLE_BITS - 1) - 1)

/* Returns value / scale and leaves the remainder in value. The quotient must be below 10. It is estimated from the
   highest words, and the estimate is at most 1 too low. */
int bigint_quotient_digit(Bigint *value, Bigint *scale) {
    int length;
    long borrow, low_rest;
    unsigned long carry, quotient, low;
    unsigned long *v, *v_end, *s, *s_end;
    long high_rest;
    unsigned long word, high;

    length = scale->length;
    if (value->length < length)
        return 0;
    s = scale->words;
    s_end = s + --length;
    v = value->words;
    v_end = v + length;
    quotient = *v_end / (*s_end + 1);
    if (quotient) {
        borrow = 0;
        carry = 0;
        do {
            word = *s++;
            low = (word & 0xffff) * quotient + carry;
            high = (word >> 16) * quotient + (low >> 16);
            carry = high >> 16;
            low_rest = (*v & 0xffff) - (low & 0xffff) + borrow;
            borrow = low_rest >> 16;
            high_rest = (*v >> 16) - (high & 0xffff) + borrow;
            borrow = high_rest >> 16;
            STORE_HALVES(v, high_rest, low_rest);
        } while (s <= s_end);
        if (!*v_end) {
            v = value->words;
            while (--v_end > v && !*v_end)
                --length;
            value->length = length;
        }
    }
    if (bigint_compare(value, scale) >= 0) {
        quotient++;
        borrow = 0;
        carry = 0;
        v = value->words;
        s = scale->words;
        do {
            word = *s++;
            low = (word & 0xffff) + carry;
            high = (word >> 16) + (low >> 16);
            carry = high >> 16;
            low_rest = (*v & 0xffff) - (low & 0xffff) + borrow;
            borrow = low_rest >> 16;
            high_rest = (*v >> 16) - (high & 0xffff) + borrow;
            borrow = high_rest >> 16;
            STORE_HALVES(v, high_rest, low_rest);
        } while (s <= s_end);
        v = value->words;
        v_end = v + length;
        if (!*v_end) {
            while (--v_end > v && !*v_end)
                --length;
            value->length = length;
        }
    }
    return quotient;
}

/* The result has no point and no trailing zeros. *point_place is the number of digits in front of the point. It can be
   negative or larger than the length of the string.

   Modes 0, 2 and 3 are named in bigint.h. Mode 1 is mode 0 without results that lie exactly on a margin, which mode 0
   accepts if the last bit of d is 0. 4 and 5 are like 2 and 3 but stop early at the shortest result. 6 to 9 are 2 to 5
   without the floating point attempt.

   The string is stored in state->digits and is valid until the next call. i, j and high are reused for unrelated values
   (in the original too). */
char *double_to_digits(Reent *state, double d, int mode, int count, int *point_place, int *sign, char **end) {
    int bits, value_twos, value_fives, exponent, digit, i, errors, wanted, first_wanted, wanted_if_lower, j, high,
        power, first_power, power_unsure, use_margins, margin_twos, margin_fives, scale_twos, scale_fives,
        margins_differ, try_quick, sixteens;
    long whole;
    int denormal;
    unsigned long fraction;
    Bigint *value, *product, *to_next, *margin_below, *margin_above, *scale;
    double d2, ds, tolerance;
    char *s, *start;

    if (state->digits) {
        state->digits->size_class = state->digits_size_class;
        state->digits->capacity = 1 << state->digits_size_class;
        bigint_free(state, state->digits);
        state->digits = 0;
    }

    if (HIGH_WORD(d) & SIGN_BIT) {
        *sign = 1;
        HIGH_WORD(d) &= ~SIGN_BIT;
    } else
        *sign = 0;

    if ((HIGH_WORD(d) & EXPONENT_MASK) == EXPONENT_MASK) {
        *point_place = NOT_FINITE;
        s = !LOW_WORD(d) && !(HIGH_WORD(d) & FRACTION_MASK) ? "Infinity" : "NaN";
        if (end)
            *end = s[3] ? s + 8 : s + 3;
        return s;
    }
    if (!d) {
        *point_place = 1;
        s = "0";
        if (end)
            *end = s + 1;
        return s;
    }

    /* d = value * 2^exponent. i becomes the exponent of the leading bit and d2 the fraction, from 1 to 2. */
    value = bigint_from_double(state, d, &exponent, &bits);
    if ((i = (int)(HIGH_WORD(d) >> EXPONENT_SHIFT & (EXPONENT_MASK >> EXPONENT_SHIFT))) != 0) {
        d2 = d;
        HIGH_WORD(d2) &= FRACTION_MASK;
        HIGH_WORD(d2) |= EXPONENT_OF_ONE;

        i -= EXPONENT_BIAS;
        denormal = 0;
    } else {
        /* denormal */
        i = bits + exponent + LOWEST_EXPONENT;
        fraction = i > 32 ? HIGH_WORD(d) << 64 - i | LOW_WORD(d) >> i - 32 : LOW_WORD(d) << 32 - i;
        /* fraction has its leading bit at the top, so this is d2 * 2^31 */
        d2 = fraction;
        HIGH_WORD(d2) -= 31 * EXPONENT_STEP;
        i -= LOWEST_EXPONENT + 1;
        denormal = 1;
    }

    /* power is log10(d) rounded down (estimated with the tangent at 1.5). The estimate may be 1 too high. The table
       corrects it up to 1e22, above that the comparison of value and scale does. */
    ds = (d2 - 1.5) * LOG10_SLOPE_AT_1_5 + LOG10_OF_1_5 + i * LOG10_OF_2;
    power = (int)ds;
    if (ds < 0. && ds != power)
        power--;
    power_unsure = 1;
    if (power >= 0 && power <= EXACT_POWERS) {
        if (d < powers_of_ten[power])
            power--;
        power_unsure = 0;
    }

    /* Powers of 2 and 5 that go into value and scale */
    j = bits - i - 1;
    if (j >= 0) {
        value_twos = 0;
        scale_twos = j;
    } else {
        value_twos = -j;
        scale_twos = 0;
    }
    if (power >= 0) {
        value_fives = 0;
        scale_fives = power;
        scale_twos += power;
    } else {
        value_twos -= power;
        value_fives = -power;
        scale_fives = 0;
    }

    /* wanted is the number of digits, or -1 for no limit. */
    if (mode < 0 || mode > 9)
        mode = DIGITS_SHORTEST;
    try_quick = 1;
    if (mode > 5) {
        mode -= 4;
        try_quick = 0;
    }
    use_margins = 1;
    switch (mode) {
    case DIGITS_SHORTEST:
    case 1:
        wanted = wanted_if_lower = -1;
        i = 18;
        count = 0;
        break;
    case DIGITS_SIGNIFICANT:
        use_margins = 0;
    case 4:
        if (count <= 0)
            count = 1;
        wanted = wanted_if_lower = i = count;
        break;
    case DIGITS_AFTER_POINT:
        use_margins = 0;
    case 5:
        i = count + power + 1;
        wanted = i;
        wanted_if_lower = i - 1;
        if (i <= 0)
            i = 1;
    }

    /* The string is allocated as a Bigint with room for i digits. */
    j = sizeof(unsigned long);
    for (state->digits_size_class = 0; sizeof(Bigint) - sizeof(unsigned long) + j < i; j <<= 1)
        state->digits_size_class++;
    state->digits = bigint_allocate(state, state->digits_size_class);
    s = start = (char *)state->digits;

    /* Floating point attempt. errors counts the operations that may have rounded. */
    if (wanted >= 0 && wanted <= QUICK_DIGITS && try_quick) {
        i = 0;
        d2 = d;
        first_power = power;
        first_wanted = wanted;
        errors = 2;
        if (power > 0) {
            ds = powers_of_ten[power & 0xf];
            sixteens = power >> 4;
            if (sixteens & BEYOND_BIG_POWERS) {
                sixteens &= BEYOND_BIG_POWERS - 1;
                d /= big_powers_of_ten[BIG_POWERS - 1];
                errors++;
            }
            for (; sixteens; sixteens >>= 1, i++)
                if (sixteens & 1) {
                    errors++;
                    ds *= big_powers_of_ten[i];
                }
            d /= ds;
        } else if ((high = -power) != 0) {
            d *= powers_of_ten[high & 0xf];
            for (sixteens = high >> 4; sixteens; sixteens >>= 1, i++)
                if (sixteens & 1) {
                    errors++;
                    d *= big_powers_of_ten[i];
                }
        }
        if (power_unsure && d < 1. && wanted > 0) {
            if (wanted_if_lower <= 0)
                goto quick_failed;
            wanted = wanted_if_lower;
            power--;
            d *= 10.;
            errors++;
        }
        /* divide by 2^52 */
        tolerance = errors * d + 7.;
        HIGH_WORD(tolerance) -= (DOUBLE_BITS - 1) * EXPONENT_STEP;
        if (wanted == 0) {
            scale = margin_above = 0;
            d -= 5.;
            if (d > tolerance)
                goto one_digit;
            if (d < -tolerance)
                goto no_digits;
            goto quick_failed;
        }
        if (use_margins) {
            tolerance = 0.5 / powers_of_ten[wanted - 1] - tolerance;
            for (i = 0;;) {
                whole = d;
                d -= whole;
                *s++ = '0' + (int)whole;
                if (d < tolerance)
                    goto free_value;
                if (1. - d < tolerance)
                    goto bump_up;
                if (++i >= wanted)
                    break;
                tolerance *= 10.;
                d *= 10.;
            }
        } else {
            tolerance *= powers_of_ten[wanted - 1];
            for (i = 1;; i++, d *= 10.) {
                whole = d;
                d -= whole;
                *s++ = '0' + (int)whole;
                if (i == wanted) {
                    if (d > 0.5 + tolerance)
                        goto bump_up;
                    else if (d < 0.5 - tolerance) {
                        while (*--s == '0')
                            ;
                        s++;
                        goto free_value;
                    }
                    break;
                }
            }
        }
    quick_failed:
        s = start;
        d = d2;
        power = first_power;
        wanted = first_wanted;
    }

    /* Whole number */
    if (exponent >= 0 && power <= WHOLE_POWER) {
        ds = powers_of_ten[power];
        if (count < 0 && wanted <= 0) {
            scale = margin_above = 0;
            if (wanted < 0 || d <= 5 * ds)
                goto no_digits;
            goto one_digit;
        }
        for (i = 1;; i++) {
            whole = d / ds;
            d -= whole * ds;
            *s++ = '0' + (int)whole;
            if (i == wanted) {
                /* round half to even */
                d += d;
                if (d > ds || d == ds && whole & 1) {
                bump_up:
                    while (*--s == '9')
                        if (s == start) {
                            power++;
                            *s = '0';
                            break;
                        }
                    ++*s++;
                }
                break;
            }
            if (!(d *= 10.))
                break;
        }
        goto free_value;
    }

    /* Big integers from here on. The margins get the same factors as value. */
    margin_twos = value_twos;
    margin_fives = value_fives;
    margin_above = margin_below = 0;
    if (use_margins) {
        if (mode < 2) {
            i = denormal ? exponent + (LOWEST_EXPONENT + 1) : 1 + DOUBLE_BITS - bits;
        } else {
            j = wanted - 1;
            if (margin_fives >= j)
                margin_fives -= j;
            else {
                scale_fives += j -= margin_fives;
                value_fives += j;
                margin_fives = 0;
            }
            if ((i = wanted) < 0) {
                margin_twos -= i;
                i = 0;
            }
        }
        value_twos += i;
        scale_twos += i;
        margin_above = bigint_from_int(state, 1);
    }
    /* cancel common powers of 2 */
    if (margin_twos > 0 && scale_twos > 0) {
        i = margin_twos < scale_twos ? margin_twos : scale_twos;
        value_twos -= i;
        margin_twos -= i;
        scale_twos -= i;
    }
    if (value_fives > 0) {
        if (use_margins) {
            if (margin_fives > 0) {
                margin_above = bigint_multiply_power_of_five(state, margin_above, margin_fives);
                product = bigint_multiply(state, margin_above, value);
                bigint_free(state, value);
                value = product;
            }
            if ((j = value_fives - margin_fives) != 0)
                value = bigint_multiply_power_of_five(state, value, j);
        } else
            value = bigint_multiply_power_of_five(state, value, value_fives);
    }
    scale = bigint_from_int(state, 1);
    if (scale_fives > 0)
        scale = bigint_multiply_power_of_five(state, scale, scale_fives);

    /* The doubles below a power of 2 are twice as dense as those above it, so margin_above is twice margin_below
       there. In modes 4 and 5 margins_differ is read uninitialized. */
    if (mode < 2) {
        if (!LOW_WORD(d) && !(HIGH_WORD(d) & FRACTION_MASK) && HIGH_WORD(d) & EXPONENT_MASK) {
            value_twos += 1;
            scale_twos += 1;
            margins_differ = 1;
        } else
            margins_differ = 0;
    }

    /* Shift everything until the highest word of scale starts with four zero bits. bigint_quotient_digit relies on
       that, and it leaves room for value * 10. */
    if ((i = ((scale_fives ? 32 - count_leading_zero_bits(scale->words[scale->length - 1]) : 1) +
              scale_twos) & 0x1f) != 0)
        i = 32 - i;
    if (i > 4) {
        i -= 4;
        value_twos += i;
        margin_twos += i;
        scale_twos += i;
    } else if (i < 4) {
        i += 28;
        value_twos += i;
        margin_twos += i;
        scale_twos += i;
    }
    if (value_twos > 0)
        value = bigint_shift_left(state, value, value_twos);
    if (scale_twos > 0)
        scale = bigint_shift_left(state, scale, scale_twos);
    if (power_unsure) {
        if (bigint_compare(value, scale) < 0) {
            power--;
            value = bigint_multiply_add(state, value, 10, 0);
            if (use_margins)
                margin_above = bigint_multiply_add(state, margin_above, 10, 0);
            wanted = wanted_if_lower;
        }
    }
    /* Every digit is behind the last place asked for, but d may round up to a 1 in that place. */
    if (wanted <= 0 && mode > 2) {
        if (wanted < 0 || bigint_compare(value, scale = bigint_multiply_add(state, scale, 5, 0)) <= 0) {
        no_digits:
            power = -1 - count;
            goto free_all;
        }
    one_digit:
        *s++ = '1';
        power++;
        goto free_all;
    }
    if (use_margins) {
        if (margin_twos > 0)
            margin_above = bigint_shift_left(state, margin_above, margin_twos);

        margin_below = margin_above;
        if (margins_differ) {
            margin_above = bigint_allocate(state, margin_above->size_class);
            COPY_BIGINT(margin_above, margin_below);
            margin_above = bigint_shift_left(state, margin_above, 1);
        }

        /* j < 0: the digits so far are within margin_below. high > 0: they are within margin_above if the last one is
           raised. */
        for (i = 1;; i++) {
            digit = bigint_quotient_digit(value, scale) + '0';
            j = bigint_compare(value, margin_below);
            to_next = bigint_subtract(state, scale, margin_above);
            high = to_next->sign ? 1 : bigint_compare(value, to_next);
            bigint_free(state, to_next);
            if (high == 0 && !mode && !(LOW_WORD(d) & 1)) {
                if (digit == '9')
                    goto round_9_up;
                if (j > 0)
                    digit++;
                *s++ = digit;
                goto free_all;
            }
            if (j < 0 || j == 0 && !mode && !(LOW_WORD(d) & 1)) {
                if (high > 0) {
                    /* both fit, take the nearer one */
                    value = bigint_shift_left(state, value, 1);
                    high = bigint_compare(value, scale);
                    if ((high > 0 || high == 0 && digit & 1) && digit++ == '9')
                        goto round_9_up;
                }
                *s++ = digit;
                goto free_all;
            }
            if (high > 0) {
                if (digit == '9') {
                round_9_up:
                    *s++ = '9';
                    goto round_up;
                }
                *s++ = digit + 1;
                goto free_all;
            }
            *s++ = digit;
            if (i == wanted)
                break;
            value = bigint_multiply_add(state, value, 10, 0);
            if (margin_below == margin_above)
                margin_below = margin_above = bigint_multiply_add(state, margin_above, 10, 0);
            else {
                margin_below = bigint_multiply_add(state, margin_below, 10, 0);
                margin_above = bigint_multiply_add(state, margin_above, 10, 0);
            }
        }
    } else
        for (i = 1;; i++) {
            *s++ = digit = bigint_quotient_digit(value, scale) + '0';
            if (i >= wanted)
                break;
            value = bigint_multiply_add(state, value, 10, 0);
        }

    /* Round by comparing the remainder with half of scale (half to even). */
    value = bigint_shift_left(state, value, 1);
    j = bigint_compare(value, scale);
    if (j > 0 || j == 0 && digit & 1) {
    round_up:
        while (*--s == '9')
            if (s == start) {
                power++;
                *s++ = '1';
                goto free_all;
            }
        ++*s++;
    } else {
        while (*--s == '0')
            ;
        s++;
    }
free_all:
    bigint_free(state, scale);
    if (margin_above) {
        if (margin_below && margin_below != margin_above)
            bigint_free(state, margin_below);
        bigint_free(state, margin_above);
    }
free_value:
    bigint_free(state, value);
    *s = '\0';
    *point_place = power + 1;
    if (end)
        *end = s;
    return start;
}
