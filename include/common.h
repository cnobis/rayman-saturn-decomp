#ifndef COMMON_H
#define COMMON_H

#include "calls.h"
#include "include_asm.h"
#include "types.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define SIGN(x) ((x) < 0 ? -1 : (x) > 0)

#endif
