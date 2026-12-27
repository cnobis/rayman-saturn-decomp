/* Line and column scroll of NBG0 and NBG1. One table in VDP2 memory holds the scroll position and horizontal zoom of
   each screen line, another a vertical offset for each column of 8 pixels. The level backgrounds move in bands and
   columns this way. */
#include "common.h"
#include "lib/sega_vdp.h"

/* Packed tables (copied to VDP2 memory at vblank) */
extern s32 line_list_values[1536];
extern s32 cell_list_values[64];

/* A line's y is absolute, so line i of an unscrolled layer is at i. */
void layer_lines_clear(LineTable *table) {
    u16 i;

    table->use_x = 0;
    table->use_y = 0;
    table->use_step = 0;
    table->use_columns = 0;
    table->line_address = 0;
    table->column_address = 0;
    table->interval = 0;
    for (i = 0; i < 512; i++) {
        if (i < 64)
            table->columns[i] = 0;
        table->lines[i].x = 0;
        table->lines[i].y = i * 65536.0;
        table->lines[i].step = 0x10000;
    }
}

/* Works on the selected one of NBG0 and NBG1. The control register is overwritten as a whole, which turns off line
   scroll for the other one. */
void layer_lines_apply(LineTable *table) {
    u16 i;
    u16 step;
    u16 n;
    u16 control;
    u32 *line_table;
    u32 *column_table;

    step = 0;
    /* The single & is in the original. */
    if ((display_selected_layer != LAYER_NBG0) & (display_selected_layer != LAYER_NBG1))
        return;
    control = (table->use_columns & 1) | ((table->use_x << 1) & 2) | ((table->use_y << 2) & 4)
              | ((table->use_step << 3) & 8) | ((table->interval << 4) & 0x30);
    line_table = &vdp2_scroll_registers.line_tables[0];
    column_table = &vdp2_scroll_registers.column_table;
    if (display_selected_layer == LAYER_NBG1) {
        control <<= 8;
        line_table++;
    }
    vdp2_scroll_registers.line_control = control;
    line_list_copy[0] = table->line_address;
    line_list_copy[1] = (s32)line_list_values;
    cell_list_copy[0] = table->column_address;
    cell_list_copy[1] = (s32)cell_list_values;
    *line_table = ((u32)table->line_address >> 1) & 0x7FFFF;
    *column_table = ((u32)table->column_address >> 1) & 0x7FFFF;
    if (table->interval == 0)
        step = 1;
    if (table->interval == 1)
        step = 2;
    if (table->interval == 2)
        step = 4;
    if (table->interval == 3)
        step = 8;
    n = 0;
    for (i = 0; i < 512; i += step) {
        if (table->use_x)
            line_list_values[n++] = table->lines[i].x;
        if (table->use_y)
            line_list_values[n++] = table->lines[i].y;
        if (table->use_step)
            line_list_values[n++] = table->lines[i].step;
    }
    line_list_length = n;
    n = 0;
    for (i = 0; i < 64; i++) {
        if (table->use_columns)
            cell_list_values[n++] = table->columns[i];
    }
    cell_list_length = n;
    vdp2_registers_pending = PENDING_LINES;
}
