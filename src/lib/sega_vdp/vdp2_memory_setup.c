/* VDP2 memory has four banks, A0, A1, B0 and B1. With a rotating layer on the screen the chip can read each bank for
   one purpose only, which is set here along with the cycle patterns. */
#include "common.h"
#include "lib/sega_vdp.h"

#define BANK_BYTES 0x20000
#define BANK(n) (VDP2_MEMORY + (n) * BANK_BYTES)

/* What a bank holds for rotation. The values up to 3 are the chip's own. */
enum {
    BANK_OTHER = 0,
    BANK_TABLE = 1,       /* coefficient table of set A, or of set B if A already has one */
    BANK_MAPS = 2,
    BANK_TILES = 3,
    BANK_SECOND_TABLE = 4 /* coefficient table of set B */
};

/* With an offset of 0 a coefficient table gets the bank to itself. */
typedef struct {
    s32 first_table_offset;   /* of the coefficient tables in their banks */
    s32 second_table_offset;
    u8 split_bank_a;          /* 1 to let the chip read A0 and A1 at the same time */
    u8 split_bank_b;
    u8 bank_a0_use;
    u8 bank_a1_use;
    u8 bank_b0_use;
    u8 bank_b1_use;
    u8 table_in_color_memory; /* 1 for color RAM if no bank holds a table */
} Vdp2MemorySetup;

void vdp2_memory_setup_clear(Vdp2MemorySetup *setup) {
    setup->first_table_offset = 0;
    setup->second_table_offset = 0;
    setup->split_bank_a = 0;
    setup->split_bank_b = 0;
    setup->bank_a0_use = 0;
    setup->bank_a1_use = 0;
    setup->bank_b0_use = 0;
    setup->bank_b1_use = 0;
    setup->table_in_color_memory = 0;
}

/* RAMCTL, and KTAOF with the bank of each coefficient table, set A in the low byte */
#define CONTROL vdp2_screen_registers.memory_control
#define TABLE_BANKS vdp2_rotation_registers.table_quarters
#define SPLIT_BANK_A 0x100
#define SPLIT_BANK_B 0x200
#define TABLE_IN_COLOR_MEMORY 0x8000

/* Also finds the addresses of the coefficient tables. A bank that holds a table at an offset is shared with other data,
   so its use is set to 0 for the chip. BANK_SECOND_TABLE has no effect in B0 and B1 without an offset, but it does in
   A0 and A1.

   If no bank was given to set B, there are three fallbacks. Set A can use color RAM if it has no table either. If set A
   has one, the table of set B goes behind it. Otherwise the offsets are taken from the start of VDP2 memory.

   The game calls this with everything 0 at startup and after each movie. */
void vdp2_memory_setup_apply(Vdp2MemorySetup *setup) {
    u8 whole_bank; /* bank that table A has for itself, counted from 1, or 0 */
    u8 used;       /* tables placed by BANK_TABLE */

    coefficient_table_addresses[0] = 0;
    coefficient_table_addresses[1] = 0;
    coefficient_table_offsets[0] = setup->first_table_offset;
    coefficient_table_offsets[1] = setup->second_table_offset;
    CONTROL &= 0xFFFF ^ TABLE_IN_COLOR_MEMORY;
    if (setup->split_bank_a == 1)
        CONTROL |= SPLIT_BANK_A;
    else
        CONTROL &= 0xFFFF ^ SPLIT_BANK_A;
    if (setup->split_bank_b == 1)
        CONTROL |= SPLIT_BANK_B;
    else
        CONTROL &= 0xFFFF ^ SPLIT_BANK_B;
    used = 0;
    whole_bank = 0;
    if (setup->bank_a0_use <= BANK_TILES) {
        CONTROL = (CONTROL & 0xFFFC) | setup->bank_a0_use;
        if (setup->bank_a0_use == BANK_TABLE) {
            if (coefficient_table_offsets[0] != 0)
                CONTROL &= 0xFFFC;
            else
                whole_bank = 1;
            used = 1;
            TABLE_BANKS = TABLE_BANKS & 0xFF00;
            coefficient_table_addresses[0] = coefficient_table_offsets[0] + BANK(0);
        }
    } else if (setup->bank_a0_use == BANK_SECOND_TABLE) {
        TABLE_BANKS = TABLE_BANKS & 0xFF;
        coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(0);
    }
    if (setup->bank_a1_use <= BANK_TILES) {
        CONTROL = (CONTROL & 0xFFF3) | (setup->bank_a1_use << 2);
        if (setup->bank_a1_use == BANK_TABLE) {
            if (used == 0) {
                if (coefficient_table_offsets[0] != 0)
                    CONTROL &= 0xFFF3;
                else
                    whole_bank = 2;
                TABLE_BANKS = (TABLE_BANKS & 0xFF00) | 1;
                coefficient_table_addresses[0] = coefficient_table_offsets[0] + BANK(1);
                used = 1;
            } else {
                if (coefficient_table_offsets[1] != 0)
                    CONTROL &= 0xFFF3;
                TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x100;
                coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(1);
                used++;
            }
        }
    } else if (setup->bank_a1_use == BANK_SECOND_TABLE) {
        TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x100;
        coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(1);
    }
    if (setup->bank_b0_use <= BANK_TILES) {
        CONTROL = (CONTROL & 0xFFCF) | (setup->bank_b0_use << 4);
        if (setup->bank_b0_use == BANK_TABLE) {
            if (used == 0) {
                if (coefficient_table_offsets[0] != 0)
                    CONTROL &= 0xFFCF;
                else
                    whole_bank = 3;
                TABLE_BANKS = (TABLE_BANKS & 0xFF00) | 2;
                used = 1;
                coefficient_table_addresses[0] = coefficient_table_offsets[0] + BANK(2);
            } else {
                if (coefficient_table_offsets[1] != 0)
                    CONTROL &= 0xFFCF;
                TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x200;
                coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(2);
                used++;
            }
        }
    } else if (setup->bank_b0_use == BANK_SECOND_TABLE) {
        if (coefficient_table_offsets[1] != 0) {
            TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x200;
            coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(2);
        }
    }
    if (setup->bank_b1_use <= BANK_TILES) {
        CONTROL = (CONTROL & 0xFF3F) | (setup->bank_b1_use << 6);
        if (setup->bank_b1_use == BANK_TABLE) {
            if (used == 0) {
                if (coefficient_table_offsets[0] != 0)
                    CONTROL &= 0xFF3F;
                else
                    whole_bank = 4;
                TABLE_BANKS = (TABLE_BANKS & 0xFF00) | 3;
                coefficient_table_addresses[0] = coefficient_table_offsets[0] + BANK(3);
            } else {
                if (coefficient_table_offsets[1] != 0)
                    CONTROL &= 0xFF3F;
                TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x300;
                coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(3);
            }
        }
    } else if (setup->bank_b1_use == BANK_SECOND_TABLE) {
        if (coefficient_table_offsets[1] != 0) {
            TABLE_BANKS = (TABLE_BANKS & 0xFF) | 0x300;
            coefficient_table_addresses[1] = coefficient_table_offsets[1] + BANK(3);
        }
    }
    if (coefficient_table_addresses[1] == 0) {
        if (setup->table_in_color_memory == 1 && coefficient_table_addresses[0] == 0 && vdp2_color_memory_mode() == 1) {
            CONTROL |= TABLE_IN_COLOR_MEMORY;
            coefficient_table_addresses[0] = COLOR_MEMORY + 0x800;
        } else if (coefficient_table_addresses[0] != 0 && second_rotation_on != 0) {
            if (coefficient_table_offsets[1] == 0)
                coefficient_table_offsets[1] = coefficient_table_offsets[0] + 0x400;
            if (coefficient_table_offsets[0] == 0)
                coefficient_table_offsets[0] = -1; /* offset 0, but in use */
            coefficient_table_addresses[1] = coefficient_table_addresses[0] + coefficient_table_offsets[1];
            TABLE_BANKS = (TABLE_BANKS & 0xFF) | (TABLE_BANKS << 8);
            switch (whole_bank) {
            case 1:
                CONTROL &= 0xFFFC;
                break;
            case 2:
                CONTROL &= 0xFFF3;
                break;
            case 3:
                CONTROL &= 0xFFCF;
                break;
            case 4:
                CONTROL &= 0xFF3F;
                break;
            }
        } else if (coefficient_table_addresses[0] == 0) {
            if (coefficient_table_offsets[0] != 0 && first_rotation_on != 0) {
                TABLE_BANKS &= 0xFF00;
                TABLE_BANKS |= coefficient_table_offsets[0] / BANK_BYTES;
                coefficient_table_addresses[0] = coefficient_table_offsets[0] + VDP2_MEMORY;
            }
            if (coefficient_table_offsets[1] != 0 && second_rotation_on != 0) {
                TABLE_BANKS &= 0xFF;
                TABLE_BANKS |= (coefficient_table_offsets[1] / BANK_BYTES) << 8;
                coefficient_table_addresses[1] = coefficient_table_offsets[1] + VDP2_MEMORY;
            }
        }
    }
}

/* Two halfwords per bank with 4 bits for each of the eight access cycles. */
void vdp2_set_cycle_patterns(s16 *patterns) {
    u16 i;

    for (i = 0; i < 8; i++)
        vdp2_screen_registers.cycle_patterns[i] = patterns[i];
}
