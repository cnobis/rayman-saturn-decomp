/* The malloc of 4.2BSD. Requests are rounded up to a power of two, and each size has its own free list. Blocks are
   never merged or returned to the heap.

   Only the C library itself allocates memory. The game's buffers are at fixed addresses. */
#include "common.h"
#include "lib/libc.h"

#define SMALLEST_SHIFT 3 /* size class 0 has 8 bytes */
#define REFILL_SHIFT 11  /* refill by 2048 bytes, or by one block if that is larger */
#define HEAP_UNIT 1024   /* alignment of a refill */
#define BLOCK_IN_USE 0xff

#define BLOCK_HEAD(memory) ((BlockHead *)((char *)(memory) - sizeof(BlockHead)))

void libc_malloc_refill(Reent *state, int size_class) {
    BlockHead *block;
    int shift, blocks, size;

    if (state->free_blocks[size_class])
        return;
    block = libc_sbrk_state(state, 0);
    if ((int)block & (HEAP_UNIT - 1))
        libc_sbrk_state(state, HEAP_UNIT - ((int)block & (HEAP_UNIT - 1)));
    shift = (size_class <= REFILL_SHIFT - SMALLEST_SHIFT) ? REFILL_SHIFT : size_class + SMALLEST_SHIFT;
    blocks = 1 << (shift - (size_class + SMALLEST_SHIFT));
    /* never true */
    if (shift < size_class)
        shift = size_class;
    block = libc_sbrk_state(state, 1 << shift);
    if ((int)block == -1)
        return;
    /* Never true after the alignment above. It would also round down, to an address below the new memory. */
    if ((size = (int)block & 7) != 0) {
        block = (BlockHead *)((int)block - size);
        blocks--;
    }
    state->free_blocks[size_class] = block;
    size = 1 << (size_class + SMALLEST_SHIFT);
    while (--blocks > 0) {
        block->next = (BlockHead *)((char *)block + size);
        block = (BlockHead *)((char *)block + size);
    }
    block->next = 0;
}

void *libc_malloc_state(Reent *state, size_t size) {
    BlockHead *block;
    int size_class = 0;
    size_t rest;

    size = (size + sizeof(BlockHead) + 3) & ~3;
    rest = (size - 1) >> 2;
    while ((rest >>= 1) != 0)
        size_class++;
    if (state->free_blocks[size_class] == 0)
        libc_malloc_refill(state, size_class);
    if ((block = state->free_blocks[size_class]) == 0)
        return 0;
    state->free_blocks[size_class] = block->next;
    block->used.mark = BLOCK_IN_USE;
    block->used.size_class = size_class;
    state->blocks_in_use[size_class]++;
    return block + 1;
}

/* Ignores memory without the mark. */
void libc_free_block(Reent *state, void *memory) {
    int size_class;
    BlockHead *block;

    if (memory == 0)
        return;
    block = BLOCK_HEAD(memory);
    if ((char)block->used.mark != (char)BLOCK_IN_USE)
        return;
    size_class = block->used.size_class;
    block->next = state->free_blocks[size_class];
    state->free_blocks[size_class] = block;
    state->blocks_in_use[size_class]--;
}

/* Always moves the block, even if the old one is large enough. */
void *libc_realloc_state(Reent *state, void *memory, size_t size) {
    size_t old_size;
    BlockHead *block;
    char *new_memory;

    if (memory == 0)
        return libc_malloc_state(state, size);
    block = BLOCK_HEAD(memory);
    old_size = (1 << (block->used.size_class + SMALLEST_SHIFT)) - sizeof(BlockHead);
    if ((new_memory = libc_malloc_state(state, size)) == 0)
        return 0;
    CALLED_AS(void *(*)(), memcpy)(new_memory, memory, size < old_size ? size : old_size);
    libc_free_block(state, memory);
    return new_memory;
}

INCLUDE_ASM(main, malloc_statistics_heading);
extern char malloc_statistics_heading[];
extern char malloc_statistics_format[];
extern char malloc_statistics_used_heading[];
extern char malloc_statistics_ending[];

/* Prints the free and the used blocks of each size. The last text has fields for two totals, but no arguments are
   passed for them. Never called. */
void libc_malloc_print_statistics(Reent *state, char *title) {
    int i, free;
    BlockHead *block;

    libc_fprintf(state->err, malloc_statistics_heading, title);
    for (i = 0; i < BLOCK_SIZES; i++) {
        for (free = 0, block = state->free_blocks[i]; block; block = block->next, free++)
            ;
        libc_fprintf(state->err, malloc_statistics_format, free);
    }
    libc_fprintf(state->err, malloc_statistics_used_heading);
    for (i = 0; i < BLOCK_SIZES; i++)
        libc_fprintf(state->err, malloc_statistics_format, state->blocks_in_use[i]);
    libc_fprintf(state->err, malloc_statistics_ending);
}
