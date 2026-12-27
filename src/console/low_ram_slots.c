/* The addresses of ten 512-byte blocks in work RAM low. They are never read, so the purpose of the table is unknown. */
#include "common.h"
#include "loading.h"

#define SLOT(n) LOW_RAM_AT(0x00229000 + (n) * 512)

extern u8 *low_ram_slots[90];

void low_ram_slots_init(void) {
    low_ram_slots[0] = SLOT(0);
    low_ram_slots[1] = SLOT(1);
    low_ram_slots[14] = SLOT(2);
    low_ram_slots[28] = SLOT(3);
    low_ram_slots[84] = SLOT(4);
    low_ram_slots[85] = SLOT(5);
    low_ram_slots[86] = SLOT(6);
    low_ram_slots[87] = SLOT(7);
    low_ram_slots[88] = SLOT(8);
    low_ram_slots[89] = SLOT(9);
}
