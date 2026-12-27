/* From config/fp-bit.c of GCC 2.6.3. The file is compiled twice, for doubles and with FLOAT defined for floats. */
#ifndef LIB_FP_BIT_H
#define LIB_FP_BIT_H

#ifdef FLOAT
typedef unsigned long fractype;
typedef unsigned short halffractype;
#else
typedef unsigned long long fractype;
typedef unsigned long halffractype;
#endif

typedef enum {
    CLASS_SNAN,
    CLASS_QNAN,
    CLASS_ZERO,
    CLASS_NUMBER,
    CLASS_INFINITY
} fp_class_type;

typedef struct {
    fp_class_type class;
    unsigned int sign;
    int normal_exp;
    union {
        fractype ll;
        halffractype l[2];
    } fraction;
} fp_number_type;

typedef union {
#ifdef FLOAT
    float value;
#else
    double value;
#endif
    fractype value_raw;
    struct {
        unsigned int sign : 1;
#ifdef FLOAT
        unsigned int exp : 8;
        fractype fraction : 23;
#else
        unsigned int exp : 11;
        fractype fraction : 52;
#endif
    } bits;
} FLO_union_type;

/* lib/gcc/soft_double.c */
double __make_dp(fp_class_type class, unsigned int sign, int exp, unsigned long long frac);

/* lib/gcc/soft_float.c */
float __make_fp(fp_class_type class, unsigned int sign, int exp, unsigned long frac);

#endif
