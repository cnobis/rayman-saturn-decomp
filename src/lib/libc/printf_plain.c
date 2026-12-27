/* printf without floating point (used by libc_fprintf) */
#define NO_FLOATING_POINT
#define printf_write_field printf_write_field_plain
#define libc_vfprintf libc_vfprintf_plain
#define libc_vfprintf_state libc_vfprintf_plain_state
#include "printf.c"
