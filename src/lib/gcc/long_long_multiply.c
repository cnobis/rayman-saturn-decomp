/* 64-bit shift and multiplication from libgcc2.c of GCC 2.6.3 */
#include "common.h"
#include "lib/libgcc.h"

DItype __lshrdi3(DItype u, word_type b) {
    DIunion w;
    word_type bm;
    DIunion uu;

    if (b == 0)
        return u;

    uu.ll = u;

    bm = SI_TYPE_SIZE - b;
    if (bm <= 0) {
        w.s.high = 0;
        w.s.low = (USItype)uu.s.high >> -bm;
    } else {
        USItype carries = (USItype)uu.s.high << bm;

        w.s.high = (USItype)uu.s.high >> b;
        w.s.low = ((USItype)uu.s.low >> b) | carries;
    }
    return w.ll;
}

DItype __muldi3(DItype u, DItype v) {
    DIunion w;
    DIunion low_product;
    DIunion uu, vv;

    uu.ll = u;
    vv.ll = v;

    umul_ppmm(low_product.s.high, low_product.s.low, uu.s.low, vv.s.low);
    w.ll = low_product.ll;
    w.s.high += (USItype)uu.s.low * (USItype)vv.s.high + (USItype)uu.s.high * (USItype)vv.s.low;
    return w.ll;
}
