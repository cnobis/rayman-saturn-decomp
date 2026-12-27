/* SH-2 cache (4 ways of 64 lines with 16 bytes). DMA writes past the cache, so the target has to be purged after a
   copy. */
#include "common.h"
#include "lib/sega_cache.h"

/* CCR */
#define CACHE_CONTROL (*(u8 *)0xFFFFFE92)
#define CACHE_ON 1
#define CACHE_MODE_BITS 7              /* with the bits that disable replacement for instructions and data */
#define CACHE_TWO_WAYS 8               /* half of the cache is used as RAM */
#define CACHE_SELECT_WAY(N) ((N) << 6) /* selects the way visible at CACHE_ADDRESSES */

#define CACHE_WAYS 4
#define CACHE_LINES 64
#define LINE_BYTES 16
#define LINE_LONGS 4

#define CACHE_ADDRESSES ((s32 *)0x60000000) /* address array, 0 invalidates a line */
#define CACHE_PURGE 0x40000000              /* a write to this area + address purges the line */
#define ADDRESS_BITS 0x1FFFFFF0

/* mode is 0 or CACHE_TWO_WAYS. Never called. */
void cache_init_with_mode(s32 mode) {
    u32 way;
    u32 i;
    s32 *line;

    CACHE_CONTROL &= ~CACHE_ON;
    for (way = 0; way < CACHE_WAYS; way++) {
        CACHE_CONTROL = (CACHE_CONTROL & ~CACHE_SELECT_WAY(3)) | CACHE_SELECT_WAY(way);
        line = CACHE_ADDRESSES;
        for (i = 0; i < CACHE_LINES; i++) {
            *line = 0;
            line += LINE_LONGS;
        }
    }
    CACHE_CONTROL = (CACHE_CONTROL & ~CACHE_TWO_WAYS) | mode;
    CACHE_CONTROL = (CACHE_CONTROL & ~CACHE_MODE_BITS) | CACHE_ON;
}

/* Never called. */
void cache_clear(void) {
    u32 way;
    u32 i;
    s32 *line;

    CACHE_CONTROL &= ~CACHE_ON;
    for (way = 0; way < CACHE_WAYS; way++) {
        CACHE_CONTROL = (CACHE_CONTROL & ~CACHE_SELECT_WAY(3)) | CACHE_SELECT_WAY(way);
        line = CACHE_ADDRESSES;
        for (i = 0; i < CACHE_LINES; i++) {
            *line = 0;
            line += LINE_LONGS;
        }
    }
    CACHE_CONTROL |= CACHE_ON;
}

/* size counts from the start of the first line, not from address. A range that starts in the middle of a line can
   therefore miss its last line. */
void cache_purge_range(u32 address, u32 size) {
    u32 end;

    address = (address & ADDRESS_BITS) | CACHE_PURGE;
    for (end = address + size; address < end; address += LINE_BYTES)
        *(s32 *)address = 0;
}
