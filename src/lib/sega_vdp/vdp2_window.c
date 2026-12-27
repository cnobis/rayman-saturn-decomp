/* The two rectangular windows of the VDP2. Every layer has a control byte that selects its windows and the side of
   the edge on which it is visible. */
#include "common.h"
#include "lib/sega_vdp.h"

/* Control byte of a layer */
#define FIRST_WINDOW_AREA 1 /* 1 shows the layer inside, 0 outside */
#define FIRST_WINDOW_ON 2
#define SECOND_WINDOW_AREA 4
#define SECOND_WINDOW_ON 8
#define WINDOW_LOGIC 0x80   /* combines the windows by AND, 0 by OR */

/* window is 0 or 1. It is turned on for the layers in layers and off for all others. Those also in area_layers are
   visible inside the rectangle and the rest outside. logic_layers are the ones that combine both windows by AND.

   The corners are inclusive. Up to a screen width of 352 the registers hold x in half pixels. LAYER_ROTATION_WINDOW
   makes the window choose between the two sets of rotation parameters. */
void vdp2_set_window(u8 window, u32 logic_layers, u32 layers, u32 area_layers, u16 left, u16 top, u16 right,
                     u16 bottom) {
    u16 *first_corner;
    u16 *last_corner;
    u8 *controls;
    u8 on, off, area, no_area;

    switch (window) {
    case 0:
        vdp2_window_registers.line_tables[0] = 0;
        first_corner = &vdp2_window_registers.windows[0].left;
        last_corner = &vdp2_window_registers.windows[0].right;
        on = FIRST_WINDOW_ON;
        off = ~FIRST_WINDOW_ON;
        area = FIRST_WINDOW_AREA;
        no_area = ~FIRST_WINDOW_AREA;
        break;
    case 1:
        vdp2_window_registers.line_tables[1] = 0;
        first_corner = &vdp2_window_registers.windows[1].left;
        last_corner = &vdp2_window_registers.windows[1].right;
        on = SECOND_WINDOW_ON;
        off = ~SECOND_WINDOW_ON;
        area = SECOND_WINDOW_AREA;
        no_area = ~SECOND_WINDOW_AREA;
        break;
    default:
        return;
    }
    controls = (u8 *)vdp2_window_registers.controls;
    if (display_width > 352) {
        first_corner[0] = left;
        last_corner[0] = right;
    } else {
        first_corner[0] = left * 2;
        last_corner[0] = right * 2;
    }
    first_corner[1] = top;
    last_corner[1] = bottom;
    if (logic_layers | layers)
        vdp2_set_window_bits(logic_layers, layers, controls, WINDOW_LOGIC, 0xFF ^ WINDOW_LOGIC);
    if (area_layers | layers)
        vdp2_set_window_bits(area_layers, layers, controls, area, no_area);
    vdp2_set_window_bits(layers, -1, controls, on, off);
    if (layers & LAYER_ROTATION_WINDOW)
        vdp2_rotation_registers.mode = 3;
    else
        vdp2_rotation_registers.mode = rotation_mode_saved;
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}
