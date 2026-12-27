#include "common.h"
#include "lib/libc.h"

/* The low bits of this generator repeat after a few steps, so it returns bits 16 to 30. */
int libc_rand_state(Reent *state) {
    state->random = state->random * 1103515245 + 12345;
    return (state->random >> 16) & 0x7fff;
}

void libc_srand_state(Reent *state, unsigned int seed) {
    state->random = seed;
}

int libc_rand(void) {
    return libc_rand_state(libc_current_state);
}

/* Never called. */
void libc_srand(unsigned int seed) {
    libc_srand_state(libc_current_state, seed);
}
