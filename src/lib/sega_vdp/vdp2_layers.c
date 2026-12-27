/* Display reset, and the scroll position and zoom of a layer.

   Changes to a layer go between layer_select and layer_finish. In that time the vblank interrupt doesn't send the
   registers. Positions and sizes are 16.16 fixed point. */
#include "common.h"
#include "lib/sega_vdp.h"

/* Zoom of NBG0 and NBG1 (1/4 to 255 times) */
#define PLAIN_SIZE 0x10000
#define SMALLEST_SIZE 0x4000
#define LARGEST_SIZE 0xFF0000

void vdp2_registers_reset(void);

/* Called at startup by both programs, and by the game after every movie. */
void display_init(void) {
    frame_change_init();
    rotation_tilt_angles[0] = 0;
    rotation_tilt_angles[1] = 0;
    rotation_spin_angles[0] = 0;
    rotation_spin_angles[1] = 0;
    rotation_depth_offsets[0] = 0;
    rotation_depth_offsets[1] = 0;
    coefficient_tables_changed[0] = 0;
    coefficient_tables_changed[1] = 0;
    coefficient_tables_by_column[0] = 0;
    coefficient_tables_by_column[1] = 0;
    coefficient_table_addresses[0] = 0;
    coefficient_table_addresses[1] = 0;
    coefficient_table_offsets[0] = 0;
    coefficient_table_offsets[1] = 0;
    UNDECLARED(vdp2_init_layers)();
    vdp2_registers_reset();
}

/* The display is on, no access cycle is assigned, and color RAM is in mode 2. */
void vdp2_registers_reset(void) {
    u16 i;

    vdp2_registers_address = VDP2_REGISTERS;
    vdp2_screen_registers.screen_mode = 0x8000;
    vdp2_screen_registers.outside_signals = 0;
    vdp2_screen_registers.memory_size = 0;
    vdp2_screen_registers.unused = 0;
    vdp2_screen_registers.memory_control = 0x2000;
    for (i = 0; i < 8; i++)
        vdp2_screen_registers.cycle_patterns[i] = 0xFFFF;
    vdp2_screen_registers.layers_on = 0;
    vdp2_screen_registers.mosaic = 0;
    vdp2_screen_registers.special_codes[0] = 0;
    vdp2_screen_registers.special_codes[1] = 0;
    vdp2_layer_registers.formats[0] = 0;
    vdp2_layer_registers.formats[1] = 0;
    vdp2_layer_registers.bitmap_palettes[0] = 0;
    vdp2_layer_registers.bitmap_palettes[1] = 0;
    vdp2_layer_registers.name_controls[0] = 0;
    vdp2_layer_registers.name_controls[1] = 0;
    vdp2_layer_registers.name_controls[2] = 0;
    vdp2_layer_registers.name_controls[3] = 0;
    vdp2_layer_registers.name_controls[4] = 0;
    vdp2_layer_registers.plane_sizes = 0;
    vdp2_layer_registers.map_offsets[0] = 0;
    vdp2_layer_registers.map_offsets[1] = 0;
    for (i = 0; i < 8; i++)
        vdp2_layer_registers.maps[i] = 0;
    for (i = 0; i < 16; i++)
        vdp2_layer_registers.plane_maps[i] = 0;
    vdp2_scroll_registers.scaled[0].x = 0;
    vdp2_scroll_registers.scaled[0].y = 0;
    vdp2_scroll_registers.scaled[0].step_x = PLAIN_SIZE;
    vdp2_scroll_registers.scaled[0].step_y = PLAIN_SIZE;
    vdp2_scroll_registers.scaled[1].x = 0;
    vdp2_scroll_registers.scaled[1].y = 0;
    vdp2_scroll_registers.scaled[1].step_x = PLAIN_SIZE;
    vdp2_scroll_registers.scaled[1].step_y = PLAIN_SIZE;
    vdp2_scroll_registers.plain[0].x = 0;
    vdp2_scroll_registers.plain[0].y = 0;
    vdp2_scroll_registers.plain[1].x = 0;
    vdp2_scroll_registers.plain[1].y = 0;
    vdp2_scroll_registers.shrink_limits = 0;
    vdp2_scroll_registers.line_control = 0;
    vdp2_scroll_registers.column_table = 0;
    vdp2_scroll_registers.line_tables[0] = 0;
    vdp2_scroll_registers.line_tables[1] = 0;
    vdp2_scroll_registers.line_colors = 0;
    vdp2_scroll_registers.back_colors = 0;
    vdp2_rotation_registers.mode = 0;
    vdp2_rotation_registers.reading = 0;
    vdp2_rotation_registers.table_control = 0;
    vdp2_rotation_registers.table_quarters = 0;
    vdp2_rotation_registers.outside_patterns[0] = 0;
    vdp2_rotation_registers.outside_patterns[1] = 0;
    vdp2_rotation_registers.parameters_address = 0;
    vdp2_window_registers.windows[0].left = 0;
    vdp2_window_registers.windows[0].top = 0;
    vdp2_window_registers.windows[0].right = 0;
    vdp2_window_registers.windows[0].bottom = 0;
    vdp2_window_registers.windows[1].left = 0;
    vdp2_window_registers.windows[1].top = 0;
    vdp2_window_registers.windows[1].right = 0;
    vdp2_window_registers.windows[1].bottom = 0;
    vdp2_window_registers.controls[0] = 0;
    vdp2_window_registers.controls[1] = 0;
    vdp2_window_registers.controls[2] = 0;
    vdp2_window_registers.controls[3] = 0;
    vdp2_window_registers.line_tables[0] = 0;
    vdp2_window_registers.line_tables[1] = 0;
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}

/* Registers that wait together with line scroll tables (PENDING_LINES) are not held back. */
void layer_select(s32 layer) {
    if (vdp2_registers_pending == PENDING_REGISTERS)
        vdp2_registers_pending = PENDING_NOTHING;
    display_selected_layer = layer;
}

void layer_finish(void) {
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}

/* NBG2 and NBG3 take whole pixels only. z moves a rotating plane away from the eye. That needs a coefficient table,
   and if the table is at an offset in its bank also a screen angle of 0. Otherwise z is ignored. */
void layer_set_position(s32 x, s32 y, s32 z) {
    switch (display_selected_layer) {
    case LAYER_NBG0:
        vdp2_scroll_registers.scaled[0].x = x;
        vdp2_scroll_registers.scaled[0].y = y;
        break;
    case LAYER_NBG1:
        vdp2_scroll_registers.scaled[1].x = x;
        vdp2_scroll_registers.scaled[1].y = y;
        break;
    case LAYER_NBG2:
        vdp2_scroll_registers.plain[0].x = x >> 16;
        vdp2_scroll_registers.plain[0].y = y >> 16;
        break;
    case LAYER_NBG3:
        vdp2_scroll_registers.plain[1].x = x >> 16;
        vdp2_scroll_registers.plain[1].y = y >> 16;
        break;
    case LAYER_RBG0:
        rotation_parameters[0].x = x;
        rotation_parameters[0].y = y;
        if (coefficient_table_addresses[0] != 0
            && (coefficient_table_offsets[0] == 0 || rotation_screen_angles[0] == 0))
            rotation_depth_offsets[0] = z;
        else
            rotation_depth_offsets[0] = 0;
        if (rotation_depth_offsets[0] != 0)
            rotation_update(0, 0, 0);
        break;
    case LAYER_RBG1:
        rotation_parameters[1].x = x;
        rotation_parameters[1].y = y;
        if (coefficient_table_addresses[1] != 0
            && (coefficient_table_offsets[1] == 0 || rotation_screen_angles[1] == 0))
            rotation_depth_offsets[1] = z;
        else
            rotation_depth_offsets[1] = 0;
        if (rotation_depth_offsets[1] != 0)
            rotation_update(0, 0, 0);
        break;
    }
}

void layer_move(s32 x, s32 y, s32 z) {
    switch (display_selected_layer) {
    case LAYER_NBG0:
        vdp2_scroll_registers.scaled[0].x += x;
        vdp2_scroll_registers.scaled[0].y += y;
        break;
    case LAYER_NBG1:
        vdp2_scroll_registers.scaled[1].x += x;
        vdp2_scroll_registers.scaled[1].y += y;
        break;
    case LAYER_NBG2:
        vdp2_scroll_registers.plain[0].x += x >> 16;
        vdp2_scroll_registers.plain[0].y += y >> 16;
        break;
    case LAYER_NBG3:
        vdp2_scroll_registers.plain[1].x += x >> 16;
        vdp2_scroll_registers.plain[1].y += y >> 16;
        break;
    case LAYER_RBG0:
        rotation_parameters[0].x += x;
        rotation_parameters[0].y += y;
        if (coefficient_table_addresses[0] != 0
            && (coefficient_table_offsets[0] == 0 || rotation_screen_angles[0] == 0))
            rotation_depth_offsets[0] += z;
        else
            rotation_depth_offsets[0] = 0;
        if (rotation_depth_offsets[0] != 0)
            rotation_update(0, 0, 0);
        break;
    case LAYER_RBG1:
        rotation_parameters[1].x += x;
        rotation_parameters[1].y += y;
        if (coefficient_table_addresses[1] != 0
            && (coefficient_table_offsets[1] == 0 || rotation_screen_angles[1] == 0))
            rotation_depth_offsets[1] += z;
        else
            rotation_depth_offsets[1] = 0;
        if (rotation_depth_offsets[1] != 0)
            rotation_update(0, 0, 0);
        break;
    }
}

/* Takes the magnification. The registers hold the inverse, the step through the layer per screen pixel. NBG2 and NBG3
   can't zoom. */
void layer_set_size(s32 width, s32 height) {
    switch (display_selected_layer) {
    case LAYER_NBG0:
    case LAYER_NBG1:
        /* 0 is already below SMALLEST_SIZE, so the tests for it are never true. */
        if (width > LARGEST_SIZE)
            width = LARGEST_SIZE;
        else if (width < SMALLEST_SIZE)
            width = SMALLEST_SIZE;
        else if (width == 0)
            width = PLAIN_SIZE;
        if (height > LARGEST_SIZE)
            height = LARGEST_SIZE;
        else if (height < SMALLEST_SIZE)
            height = SMALLEST_SIZE;
        else if (height == 0)
            height = PLAIN_SIZE;
        /* falls through */
    case LAYER_RBG0:
    case LAYER_RBG1:
        width = fixed_divide(PLAIN_SIZE, width);
        height = fixed_divide(PLAIN_SIZE, height);
        break;
    }
    switch (display_selected_layer) {
    case LAYER_NBG0:
        vdp2_scroll_registers.scaled[0].step_x = width;
        vdp2_scroll_registers.scaled[0].step_y = height;
        break;
    case LAYER_NBG1:
        vdp2_scroll_registers.scaled[1].step_x = width;
        vdp2_scroll_registers.scaled[1].step_y = height;
        break;
    case LAYER_RBG0:
        rotation_parameters[0].step_x = width;
        rotation_parameters[0].step_y = height;
        if ((vdp2_rotation_registers.table_control & 0xFF) != 0)
            rotation_update(0, 0, 0);
        break;
    case LAYER_RBG1:
        rotation_parameters[1].step_x = width;
        rotation_parameters[1].step_y = height;
        if ((vdp2_rotation_registers.table_control & 0xFF00) != 0)
            rotation_update(0, 0, 0);
        break;
    }
}
