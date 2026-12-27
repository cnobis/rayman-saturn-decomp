/* Sends the register copies and the tables to the VDP2 at vblank. Registers up to 0xDF go all at once when
   vdp2_registers_pending is set. The others are in six groups that are sent only if they have changed. */
#include "common.h"
#include "lib/sega_vdp.h"

/* Addresses of the six groups on the chip */
extern s32 vdp2_color_control_target;
extern s32 vdp2_sprite_priority_target;
extern s32 vdp2_layer_priority_target;
extern s32 vdp2_sprite_ratio_target;
extern s32 vdp2_layer_ratio_target;
extern s32 vdp2_color_offset_target;

void vdp2_write_marked_blocks(void);

void vdp2_write_registers(void) {
    s32 at;

    if (coefficient_tables_changed[0] != 0 && coefficient_table_addresses[0] != 0) {
        copy_halfwords(coefficient_table_addresses[0], (s32)rotation_coefficients[0], coefficient_table_sizes[0] * 2);
        coefficient_tables_changed[0] = 0;
    }
    if (coefficient_tables_changed[1] != 0 && coefficient_table_addresses[1] != 0) {
        copy_halfwords(coefficient_table_addresses[1], (s32)rotation_coefficients[1], coefficient_table_sizes[1] * 2);
        coefficient_tables_changed[1] = 0;
    }
    switch (rotation_copied_count) {
    case 2:
        copy_halfwords(rotation_parameters_target, (s32)rotation_parameters, 2 * sizeof(RotationParameters));
        break;
    case 1:
        copy_halfwords(rotation_parameters_target, (s32)rotation_parameters, sizeof(RotationParameters));
        break;
    }
    copy_halfwords(vdp2_registers_address, (s32)&vdp2_screen_registers, sizeof(ScreenRegisters));
    copy_halfwords(vdp2_registers_address + 0x28, (s32)&vdp2_layer_registers, sizeof(LayerRegisters));
    copy_halfwords(vdp2_registers_address + 0x70, (s32)&vdp2_scroll_registers, sizeof(ScrollRegisters));
    /* at is never read. The assignments are in the original. */
    copy_halfwords((at = 0xB0) + vdp2_registers_address, (s32)&vdp2_rotation_registers, sizeof(RotationRegisters));
    copy_halfwords((at = 0xC0) + vdp2_registers_address, (s32)&vdp2_window_registers, sizeof(WindowRegisters));
}

void vdp2_write_pending(void) {
    switch (vdp2_registers_pending) {
    case PENDING_LINES:
        copy_halfwords(line_list_copy[0], line_list_copy[1], line_list_length * 4);
        copy_halfwords(cell_list_copy[0], cell_list_copy[1], cell_list_length * 4);
        /* falls through */
    case PENDING_REGISTERS:
        vdp2_write_registers();
        vdp2_registers_pending = PENDING_NOTHING;
        break;
    case 3: /* 3 to 7 are never set */
    case 4:
    case 5:
    case 6:
    case 7:
        break;
    }
    vdp2_write_marked_blocks();
}

/* The VDP2 registers and color RAM don't take byte writes. An odd last byte is dropped. */
void copy_halfwords(s32 destination, s32 source, s32 count) {
    u16 *output = (u16 *)destination;
    const u16 *input = (const u16 *)source;
    u32 words = (u32)count >> 1;
    u32 index;

    for (index = 0; index < words; index++)
        *output++ = *input++;
}

/* Mode 0 has 1024 colors of 16 bits in two identical halves, mode 1 has 2048 of them, mode 2 has 1024 colors of 32
   bits. */
void vdp2_set_color_memory_mode(u32 mode) {
    switch (mode) {
    case 0:
        vdp2_screen_registers.memory_control &= 0xFFF;
        break;
    case 1:
        vdp2_screen_registers.memory_control = (vdp2_screen_registers.memory_control & 0xFFF) | 0x1000;
        break;
    case 2:
        vdp2_screen_registers.memory_control = (vdp2_screen_registers.memory_control & 0xFFF) | 0x2000;
        break;
    }
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}

void vdp2_write_marked_blocks(void) {
    vdp2_fade_step();
    if (vdp2_registers_changed & CHANGED_COLOR_CONTROL) {
        copy_halfwords(vdp2_color_control_target, (s32)&vdp2_color_control_copy, sizeof(ColorRegisters));
        vdp2_registers_changed &= 0xFF ^ CHANGED_COLOR_CONTROL;
    }
    if (vdp2_registers_changed & CHANGED_SPRITE_PRIORITIES) {
        copy_halfwords(vdp2_sprite_priority_target, (s32)vdp2_sprite_priority_copy, sizeof(vdp2_sprite_priority_copy));
        vdp2_registers_changed &= 0xFF ^ CHANGED_SPRITE_PRIORITIES;
    }
    if (vdp2_registers_changed & CHANGED_LAYER_PRIORITIES) {
        copy_halfwords(vdp2_layer_priority_target, (s32)vdp2_layer_priority_copy, sizeof(vdp2_layer_priority_copy));
        vdp2_registers_changed &= 0xFF ^ CHANGED_LAYER_PRIORITIES;
    }
    if (vdp2_registers_changed & CHANGED_SPRITE_RATIOS) {
        copy_halfwords(vdp2_sprite_ratio_target, (s32)vdp2_sprite_ratio_copy, sizeof(vdp2_sprite_ratio_copy));
        vdp2_registers_changed &= 0xFF ^ CHANGED_SPRITE_RATIOS;
    }
    if (vdp2_registers_changed & CHANGED_LAYER_RATIOS) {
        copy_halfwords(vdp2_layer_ratio_target, (s32)vdp2_layer_ratio_copy, sizeof(vdp2_layer_ratio_copy));
        vdp2_registers_changed &= 0xFF ^ CHANGED_LAYER_RATIOS;
    }
    if (vdp2_registers_changed & CHANGED_COLOR_OFFSETS) {
        copy_halfwords(vdp2_color_offset_target, (s32)vdp2_color_offset_registers, sizeof(vdp2_color_offset_registers));
        vdp2_registers_changed &= 0xFF ^ CHANGED_COLOR_OFFSETS;
    }
}
