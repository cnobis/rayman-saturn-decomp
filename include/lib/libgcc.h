/* 64-bit integer support from libgcc2.c and longlong.h of GCC 2.6.3 (GNU General Public License). The macro names are
   GCC's own. */
#ifndef LIB_LIBGCC_H
#define LIB_LIBGCC_H

typedef int SItype;
typedef unsigned int USItype;
typedef long long DItype;
typedef unsigned long long UDItype;
typedef int word_type;

struct DIstruct {
    SItype high, low;
};

typedef union {
    struct DIstruct s;
    DItype ll;
} DIunion;

#define SI_TYPE_SIZE 32

#define __ll_B (1L << (SI_TYPE_SIZE / 2))
#define __ll_lowpart(t) ((USItype)(t) % __ll_B)
#define __ll_highpart(t) ((USItype)(t) / __ll_B)

/* sh:sl = ah:al - bh:bl */
#define sub_ddmmss(sh, sl, ah, al, bh, bl) \
    do {                                   \
        USItype __x;                       \
        __x = (al) - (bl);                 \
        (sh) = (ah) - (bh) - (__x > (al)); \
        (sl) = __x;                        \
    } while (0)

/* w1:w0 = u * v */
#define umul_ppmm(w1, w0, u, v)                                  \
    do {                                                         \
        USItype __x0, __x1, __x2, __x3;                          \
        USItype __ul, __vl, __uh, __vh;                          \
                                                                 \
        __ul = __ll_lowpart(u);                                  \
        __uh = __ll_highpart(u);                                 \
        __vl = __ll_lowpart(v);                                  \
        __vh = __ll_highpart(v);                                 \
                                                                 \
        __x0 = (USItype)__ul * __vl;                             \
        __x1 = (USItype)__ul * __vh;                             \
        __x2 = (USItype)__uh * __vl;                             \
        __x3 = (USItype)__uh * __vh;                             \
                                                                 \
        __x1 += __ll_highpart(__x0);                             \
        __x1 += __x2;                                            \
        if (__x1 < __x2)                                         \
            __x3 += __ll_B;                                      \
                                                                 \
        (w1) = __x3 + __ll_highpart(__x1);                       \
        (w0) = __ll_lowpart(__x1) * __ll_B + __ll_lowpart(__x0); \
    } while (0)

/* q = n1:n0 / d, r = n1:n0 % d. Requires n1 < d and the top bit of d set. Each 16-bit digit of the quotient is
   estimated from the high half of d and is at most two too large. */
#define udiv_qrnnd(q, r, n1, n0, d)               \
    do {                                          \
        USItype __d1, __d0, __q1, __q0;           \
        USItype __r1, __r0, __m;                  \
        __d1 = __ll_highpart(d);                  \
        __d0 = __ll_lowpart(d);                   \
                                                  \
        __r1 = (n1) % __d1;                       \
        __q1 = (n1) / __d1;                       \
        __m = (USItype)__q1 * __d0;               \
        __r1 = __r1 * __ll_B | __ll_highpart(n0); \
        if (__r1 < __m) {                         \
            __q1--, __r1 += (d);                  \
            if (__r1 >= (d))                      \
                if (__r1 < __m)                   \
                    __q1--, __r1 += (d);          \
        }                                         \
        __r1 -= __m;                              \
                                                  \
        __r0 = __r1 % __d1;                       \
        __q0 = __r1 / __d1;                       \
        __m = (USItype)__q0 * __d0;               \
        __r0 = __r0 * __ll_B | __ll_lowpart(n0);  \
        if (__r0 < __m) {                         \
            __q0--, __r0 += (d);                  \
            if (__r0 >= (d))                      \
                if (__r0 < __m)                   \
                    __q0--, __r0 += (d);          \
        }                                         \
        __r0 -= __m;                              \
                                                  \
        (q) = (USItype)__q1 * __ll_B | __q0;      \
        (r) = __r0;                               \
    } while (0)

/* lib/gcc/global_constructors.c */
void run_constructors_once(void);

/* lib/gcc/long_long_multiply.c */
DItype __lshrdi3(DItype u, word_type b);

/* lib/gcc/long_long_divide.c */
DItype __divdi3(DItype u, DItype v);
DItype __moddi3(DItype u, DItype v);
UDItype __udivdi3(UDItype n, UDItype d);
UDItype __udivmoddi4(UDItype n, UDItype d, UDItype *rp);

#endif
