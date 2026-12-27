#include "common.h"
#include "lib/libc.h"

#define SIGABRT 6

/* Called by system_extend_heap when the heap runs into the stack. */
void libc_abort(void) {
    while (1) {
        libc_raise(SIGABRT);
        system_exit(1);
    }
}
