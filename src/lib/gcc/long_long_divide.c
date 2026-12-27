/* 64-bit division from libgcc2.c of GCC 2.6.3 */
#include "common.h"
#include "lib/libgcc.h"

static inline DItype negate(DItype u) {
    DIunion w;
    DIunion uu;

    uu.ll = u;
    w.s.low = -uu.s.low;
    w.s.high = -uu.s.high - ((USItype)w.s.low > 0);
    return w.ll;
}

DItype __divdi3(DItype u, DItype v) {
    word_type c = 0; /* result is negative */
    DIunion uu, vv;
    DItype w;

    uu.ll = u;
    vv.ll = v;
    if (uu.s.high < 0) {
        c = ~c;
        uu.ll = negate(uu.ll);
    }
    if (vv.s.high < 0) {
        c = ~c;
        vv.ll = negate(vv.ll);
    }
    w = __udivmoddi4(uu.ll, vv.ll, 0);
    if (c)
        w = negate(w);
    return w;
}

/* The remainder has the sign of u. */
DItype __moddi3(DItype u, DItype v) {
    word_type c = 0;
    DIunion uu, vv;
    DItype w;

    uu.ll = u;
    vv.ll = v;
    if (uu.s.high < 0) {
        c = ~c;
        uu.ll = negate(uu.ll);
    }
    if (vv.s.high < 0)
        vv.ll = negate(vv.ll);
    __udivmoddi4(uu.ll, vv.ll, (UDItype *)&w);
    if (c)
        w = negate(w);
    return w;
}

UDItype __udivdi3(UDItype n, UDItype d) {
    return __udivmoddi4(n, d, 0);
}

/* Number of significant bits of every byte value (__clz_tab in GCC's source) */
INCLUDE_ASM(main, bit_length_table);
extern const unsigned char bit_length_table[256];

#define count_leading_zeros(count, x)                                                \
    do {                                                                             \
        USItype __xr = (x);                                                          \
        USItype __a;                                                                 \
                                                                                     \
        __a = __xr < 1 << 16 ? (__xr < 1 << 8 ? 0 : 8) : (__xr < 1 << 24 ? 16 : 24); \
        (count) = SI_TYPE_SIZE - (bit_length_table[__xr >> __a] + __a);              \
    } while (0)

/* Schoolbook division with 32-bit digits. d is normalized by shifting its top bit into place, n is shifted along, and
   the remainder is shifted back at the end. *rp receives the remainder if rp is set. */
UDItype __udivmoddi4(UDItype n, UDItype d, UDItype *rp) {
    DIunion ww;
    DIunion nn, dd;
    DIunion rr;
    USItype d0, d1, n0, n1, n2;
    USItype q0, q1;
    USItype b, bm;

    nn.ll = n;
    dd.ll = d;

    d0 = dd.s.low;
    d1 = dd.s.high;
    n0 = nn.s.low;
    n1 = nn.s.high;

    if (d1 == 0) {
        if (d0 > n1) {
            /* one digit */
            count_leading_zeros(bm, d0);

            if (bm != 0) {
                d0 = d0 << bm;
                n1 = (n1 << bm) | (n0 >> (SI_TYPE_SIZE - bm));
                n0 = n0 << bm;
            }

            udiv_qrnnd(q0, n0, n1, n0, d0);
            q1 = 0;
        } else {
            if (d0 == 0)
                d0 = 1 / d0; /* divides by zero on purpose */

            count_leading_zeros(bm, d0);

            if (bm == 0) {
                /* The top bit of both d and n1 is set, so this digit is 1. */
                n1 -= d0;
                q1 = 1;
            } else {
                b = SI_TYPE_SIZE - bm;

                d0 = d0 << bm;
                n2 = n1 >> b;
                n1 = (n1 << bm) | (n0 >> b);
                n0 = n0 << bm;

                udiv_qrnnd(q1, n1, n2, n1, d0);
            }

            udiv_qrnnd(q0, n0, n1, n0, d0);
        }

        if (rp != 0) {
            rr.s.low = n0 >> bm;
            rr.s.high = 0;
            *rp = rr.ll;
        }
    } else {
        if (d1 > n1) {
            q0 = 0;
            q1 = 0;

            if (rp != 0) {
                rr.s.low = n0;
                rr.s.high = n1;
                *rp = rr.ll;
            }
        } else {
            count_leading_zeros(bm, d1);
            if (bm == 0) {
                /* The top bit of both is set, so the quotient is 0 or 1. */
                if (n1 > d1 || n0 >= d0) {
                    q0 = 1;
                    sub_ddmmss(n1, n0, n1, n0, d1, d0);
                } else
                    q0 = 0;

                q1 = 0;

                if (rp != 0) {
                    rr.s.low = n0;
                    rr.s.high = n1;
                    *rp = rr.ll;
                }
            } else {
                USItype m1, m0;

                b = SI_TYPE_SIZE - bm;

                d1 = (d1 << bm) | (d0 >> b);
                d0 = d0 << bm;
                n2 = n1 >> b;
                n1 = (n1 << bm) | (n0 >> b);
                n0 = n0 << bm;

                /* The estimate only uses the high half of d and can be one too large. */
                udiv_qrnnd(q0, n1, n2, n1, d1);
                umul_ppmm(m1, m0, q0, d0);

                if (m1 > n1 || (m1 == n1 && m0 > n0)) {
                    q0--;
                    sub_ddmmss(m1, m0, m1, m0, d1, d0);
                }

                q1 = 0;

                if (rp != 0) {
                    sub_ddmmss(n1, n0, n1, n0, m1, m0);
                    rr.s.low = (n1 << b) | (n0 >> bm);
                    rr.s.high = n1 >> bm;
                    *rp = rr.ll;
                }
            }
        }
    }

    ww.s.low = q0;
    ww.s.high = q1;
    return ww.ll;
}

UDItype __umoddi3(UDItype u, UDItype v) {
    UDItype w;

    __udivmoddi4(u, v, &w);
    return w;
}
