#include "common.h"
#include "lib/bigint.h"
#include "lib/libc.h"

#define FREE(state, memory) CALLED_AS(int (*)(), libc_free_block)(state, memory)

/* Bug: state is declared as a struct, but the caller passes a pointer. block is then read from the wrong place on the
   stack. The old-style definition hides this from the compiler, and nothing calls libc_free_state. */
void libc_free_stream_blocks(state, block)
Reent state;
StreamBlock *block;
{
    if (block->next)
        libc_free_stream_blocks(state, block->next);

    FREE(state, block);
}

/* Never called. */
void libc_free_state(Reent *state) {
    if (state != libc_current_state) {
        if (state->free_bigints) {
            Bigint *bigint, *freed;

            for (bigint = state->free_bigints[ALL_BIGINTS]; bigint;) {
                freed = bigint;
                bigint = bigint->chain;
                FREE(state, freed);
            }
            FREE(state, state->free_bigints);
        }

        if (state->atexit && state->atexit != &state->first_atexit) {
            Atexit *atexit, *freed;

            for (atexit = state->atexit; atexit != &state->first_atexit;) {
                freed = atexit;
                atexit = atexit->next;
                FREE(state, freed);
            }
        }

        if (state->text_buffer)
            FREE(state, state->text_buffer);

        if (state->streams_ready) {
            CALLED_AS(int (*)(), libc_streams_flush)(state);

            if (state->streams.next)
                libc_free_stream_blocks(state, state->streams.next);
        }
    }
}
