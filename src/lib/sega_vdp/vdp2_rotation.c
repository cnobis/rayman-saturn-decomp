/* Rotation of RBG0 and RBG1. Nothing calls rotation_init, so neither the game nor the movie player ever shows a
   rotating layer.

   There are three angles, in degrees as 16.16 fixed point: the tilt out of the screen, the spin within the plane, and
   the rotation of the result on the screen. A tilted plane is drawn in perspective. The VDP2 can't compute that
   itself and reads a coefficient table with the distance of the plane at each screen line or column. */
#include "common.h"
#include "lib/sega_vdp.h"

#define DEGREES(n) ((n) << 16)
#define ONE 0x10000

/* KTCTL: table on, coefficients of one word */
#define TABLE_ON 3

/* Coefficients have 10 fraction bits. The top bit marks a line without the plane. */
#define NOT_SEEN 0x8000
#define FARTHEST (4 * ONE)

/* With a rotation on the screen the chip also looks up lines outside of it, 300 of them before the first. */
#define ENTRIES_BEFORE 300
#define ENTRIES_WHEN_ROTATED 819

extern s32 rotation_matrices[2][9]; /* 3x3 by rows (includes the zoom) */
extern s32 rotation_center_x[2];    /* on the screen */
extern s32 rotation_center_y[2];

/* 0 to 90 degrees only. Assembly */
s32 sine_first_quarter(s32 a);
s32 cosine_first_quarter(s32 a);

void rotation_tilt_lines(s32 angle);
void rotation_tilt_columns(s32 angle);
void rotation_turn_matrix(s32 angle);
void rotation_turn(s32 angle);

/* 16.16. The table ends at 0xFFFF, which is rounded up to 1.0. */
s32 sine_degrees(s32 angle) {
    s32 negative;
    s32 value;

    negative = 0;
    if (angle & 0x80000000) {
        negative = 1;
        angle = -angle;
    }
    angle %= DEGREES(360);
    if (angle >= DEGREES(270))
        value = -sine_first_quarter(DEGREES(360) - angle);
    else if (angle >= DEGREES(180))
        value = -sine_first_quarter(angle - DEGREES(180));
    else if (angle >= DEGREES(90))
        value = sine_first_quarter(DEGREES(180) - angle);
    else
        value = sine_first_quarter(angle);
    if (value == 0xFFFF)
        value = ONE;
    if (negative)
        value = -value;
    return value;
}

s32 cosine_degrees(s32 angle) {
    s32 value;

    if (angle & 0x80000000)
        angle = -angle;
    angle %= DEGREES(360);
    if (angle == 0)
        value = ONE;
    else if (angle >= DEGREES(270))
        value = cosine_first_quarter(DEGREES(360) - angle);
    else if (angle > DEGREES(180))
        value = -cosine_first_quarter(angle - DEGREES(180));
    else if (angle == DEGREES(180))
        value = -ONE;
    else if (angle >= DEGREES(90))
        value = -cosine_first_quarter(DEGREES(180) - angle);
    else
        value = cosine_first_quarter(angle);
    return value;
}

/* table is the address in VDP2 memory for the rotation parameters, and planes the number of sets to keep there.
   first_on shows set A on RBG0. second_on is 1 to show set B on RBG0, where the coefficients hide set A if both are
   on, and 2 to show it on RBG1. Returns 2 if the combination is not valid.

   first_on may be 0x100 if second_on is 1. That leaves 0 in first_rotation_on, a byte, but mode 0 still selects set
   A. Never called. */
s32 rotation_init(u32 table, u16 planes, s32 first_on, s32 second_on) {
    u32 table_address;

    if ((first_on != 0 && first_on != 1 && !(first_on == 0x100 && second_on == 1))
        || (second_on != 1 && second_on != 2 && second_on != 0))
        return 2;
    first_rotation_on = first_on;
    second_rotation_on = second_on;
    if (first_on == 1 && second_on == 1)
        rotation_mode_saved = 2;
    else if (first_on == 0 && second_on == 1)
        rotation_mode_saved = 1;
    else
        rotation_mode_saved = 0;
    vdp2_rotation_registers.mode = rotation_mode_saved;
    rotation_screen_angles[0] = 0;
    rotation_screen_angles[1] = 0;
    rotation_tilt_angles[0] = 0;
    rotation_spin_angles[0] = 0;
    rotation_tilt_angles[1] = 0;
    rotation_spin_angles[1] = 0;
    rotation_center_x[0] = (display_width >> 1) * 65536.0;
    rotation_center_y[0] = (display_height >> 1) * 65536.0;
    rotation_center_x[1] = rotation_center_x[0];
    rotation_center_y[1] = rotation_center_y[0];
    rotation_parameters_target = table;
    rotation_copied_count = planes;
    rotation_parameters[0].start_x = rotation_center_x[0] - fixed_multiply(cosine_degrees(0), rotation_center_x[0])
                                  - fixed_multiply(-sine_degrees(0), rotation_center_y[0]);
    rotation_parameters[0].start_y = rotation_center_y[0] - fixed_multiply(sine_degrees(0), rotation_center_x[0])
                                  - fixed_multiply(cosine_degrees(0), rotation_center_y[0]);
    rotation_parameters[0].start_z = 0;
    rotation_parameters[0].line_step_x = -sine_degrees(0);
    rotation_parameters[0].line_step_y = cosine_degrees(0);
    rotation_parameters[0].pixel_step_x = cosine_degrees(0);
    rotation_parameters[0].pixel_step_y = sine_degrees(0);
    rotation_parameters[0].matrix[0] = ONE;
    rotation_parameters[0].matrix[1] = 0;
    rotation_parameters[0].matrix[2] = 0;
    rotation_parameters[0].matrix[3] = 0;
    rotation_parameters[0].matrix[4] = ONE;
    rotation_parameters[0].matrix[5] = 0;
    rotation_parameters[0].eye_x = display_width >> 1;
    rotation_parameters[0].eye_y = display_height >> 1;
    rotation_parameters[0].eye_z = 400;
    rotation_parameters[0].center_x = display_width >> 1;
    rotation_parameters[0].center_y = display_height >> 1;
    rotation_parameters[0].center_z = 0;
    rotation_parameters[0].x = 0;
    rotation_parameters[0].y = 0;
    rotation_parameters[0].step_x = ONE;
    rotation_parameters[0].step_y = ONE;
    if (planes == 2) {
        rotation_parameters[1].start_x = rotation_parameters[0].start_x;
        rotation_parameters[1].start_y = rotation_parameters[0].start_y;
        rotation_parameters[1].start_z = rotation_parameters[0].start_z;
        rotation_parameters[1].line_step_x = rotation_parameters[0].line_step_x;
        rotation_parameters[1].line_step_y = rotation_parameters[0].line_step_y;
        rotation_parameters[1].pixel_step_x = rotation_parameters[0].pixel_step_x;
        rotation_parameters[1].pixel_step_y = rotation_parameters[0].pixel_step_y;
        rotation_parameters[1].matrix[0] = rotation_parameters[0].matrix[0];
        rotation_parameters[1].matrix[1] = rotation_parameters[0].matrix[1];
        rotation_parameters[1].matrix[2] = rotation_parameters[0].matrix[2];
        rotation_parameters[1].matrix[3] = rotation_parameters[0].matrix[3];
        rotation_parameters[1].matrix[4] = rotation_parameters[0].matrix[4];
        rotation_parameters[1].matrix[5] = rotation_parameters[0].matrix[5];
        rotation_parameters[1].eye_x = rotation_parameters[0].eye_x;
        rotation_parameters[1].eye_y = rotation_parameters[0].eye_y;
        rotation_parameters[1].eye_z = rotation_parameters[0].eye_z;
        rotation_parameters[1].center_x = rotation_parameters[0].center_x;
        rotation_parameters[1].center_y = rotation_parameters[0].center_y;
        rotation_parameters[1].center_z = rotation_parameters[0].center_z;
        rotation_parameters[1].x = rotation_parameters[0].x;
        rotation_parameters[1].y = rotation_parameters[0].y;
        rotation_parameters[1].step_x = rotation_parameters[0].step_x;
        rotation_parameters[1].step_y = rotation_parameters[0].step_y;
    }
    table_address = ((table & 0x7FF80) >> 1) + ((table & 0x3E) >> 2);
    vdp2_rotation_registers.parameters_address = table_address;
    return 0;
}

/* Adds to the angles of the selected layer and rebuilds its matrix from zoom, spin and tilt in this order. Call it with
   zeros after a change of the zoom or the distance. The zoom is only in the matrix while a coefficient table is on,
   because the coefficients replace step_x and step_y.

   Without a coefficient table there is no tilt. With a table at an offset in its bank, tilt and rotation on the screen
   exclude each other: a tilted plane has its screen angle reset, a rotated one its tilt. */
void rotation_update(s32 tilt, s32 spin, s32 turn) {
    u16 i;

    switch (display_selected_layer) {
    case LAYER_RBG0:
        i = 0;
        break;
    case LAYER_RBG1:
        i = 1;
        break;
    default:
        return;
    }
    rotation_matrices[i][0] = ONE;
    rotation_matrices[i][1] = 0;
    rotation_matrices[i][2] = 0;
    rotation_matrices[i][3] = 0;
    rotation_matrices[i][4] = ONE;
    rotation_matrices[i][5] = 0;
    rotation_matrices[i][6] = 0;
    rotation_matrices[i][7] = 0;
    rotation_matrices[i][8] = ONE;
    if (coefficient_table_addresses[i] != 0)
        rotation_tilt_angles[i] += tilt;
    else
        rotation_tilt_angles[i] = 0;
    rotation_spin_angles[i] += spin;
    if (rotation_tilt_angles[i] == 0 && tilt != 0) {
        /* back to flat, the table is not needed */
        switch (display_selected_layer) {
        case LAYER_RBG0:
            vdp2_rotation_registers.table_control &= 0xFF00;
            break;
        case LAYER_RBG1:
            vdp2_rotation_registers.table_control &= 0xFF;
            break;
        }
    }
    if (turn != 0)
        rotation_turn(turn);
    if (coefficient_table_offsets[i] != 0 && rotation_screen_angles[i] != 0)
        rotation_tilt_angles[i] = 0;
    if (rotation_tilt_angles[i] != 0 || rotation_depth_offsets[i] != 0) {
        rotation_matrices[i][0] = rotation_parameters[i].step_x;
        rotation_matrices[i][4] = rotation_parameters[i].step_y;
    } else if ((i == 0 && (vdp2_rotation_registers.table_control & 0xFF) != 0)
               || (i != 0 && (vdp2_rotation_registers.table_control & 0xFF00) != 0)) {
        rotation_matrices[i][0] = rotation_parameters[i].step_x;
        rotation_matrices[i][4] = rotation_parameters[i].step_y;
        rotation_parameters[i].matrix[0] = rotation_parameters[i].step_x;
        rotation_parameters[i].matrix[4] = rotation_parameters[i].step_y;
    }
    if (rotation_spin_angles[i] != 0)
        rotation_turn_matrix(rotation_spin_angles[i]);
    if (rotation_tilt_angles[i] != 0 || rotation_depth_offsets[i] != 0) {
        if (coefficient_tables_by_column[i] == 0 || coefficient_table_offsets[i] != 0)
            rotation_tilt_lines(rotation_tilt_angles[i]);
        else
            rotation_tilt_columns(rotation_tilt_angles[i]);
    }
}

/* Distance of the plane at one line or column */
#define DISTANCE (-fixed_divide(total, depth))

/* Tilts like a floor (about the horizontal axis). Each line has its own coefficient. Lines that show nothing get
   NOT_SEEN: the plane is behind the eye there, or so far away that it would shrink to less than a quarter. */
void rotation_tilt_lines(s32 angle) {
    s32 sine, cosine;
    s32 a, b, c, d, e, f;
    s32 total, start, depth;
    u32 j;
    u16 i;

    switch (display_selected_layer) {
    case LAYER_RBG0:
        i = 0;
        vdp2_rotation_registers.table_control = (vdp2_rotation_registers.table_control & 0xFF00) | TABLE_ON;
        break;
    case LAYER_RBG1:
        i = 1;
        vdp2_rotation_registers.table_control = (vdp2_rotation_registers.table_control & 0xFF) | TABLE_ON << 8;
        break;
    default:
        return;
    }
    sine = sine_degrees(angle);
    cosine = cosine_degrees(angle);
    a = rotation_matrices[i][1];
    b = rotation_matrices[i][2];
    c = rotation_matrices[i][4];
    d = rotation_matrices[i][5];
    e = rotation_matrices[i][7];
    f = rotation_matrices[i][8];
    rotation_matrices[i][1] = fixed_multiply(a, cosine) + fixed_multiply(b, sine);
    rotation_matrices[i][2] = -fixed_multiply(a, sine) + fixed_multiply(b, cosine);
    rotation_matrices[i][4] = fixed_multiply(c, cosine) + fixed_multiply(d, sine);
    rotation_matrices[i][5] = -fixed_multiply(c, sine) + fixed_multiply(d, cosine);
    rotation_matrices[i][7] = fixed_multiply(e, cosine) + fixed_multiply(f, sine);
    rotation_matrices[i][8] = -fixed_multiply(e, sine) + fixed_multiply(f, cosine);
    rotation_parameters[i].matrix[0] = rotation_matrices[i][0];
    rotation_parameters[i].matrix[1] = rotation_matrices[i][1];
    rotation_parameters[i].matrix[2] = rotation_matrices[i][2];
    rotation_parameters[i].matrix[4] = rotation_matrices[i][4];
    rotation_parameters[i].matrix[5] = rotation_matrices[i][5];
    total = rotation_matrices[i][6] * (rotation_parameters[i].eye_x - rotation_parameters[i].center_x)
            + rotation_matrices[i][7] * (rotation_parameters[i].eye_y - rotation_parameters[i].center_y)
            + rotation_matrices[i][8] * (rotation_parameters[i].eye_z - rotation_parameters[i].center_z)
            + (s32)(rotation_parameters[i].center_z * 65536.0) + rotation_depth_offsets[i];
    start = rotation_matrices[i][6] * -rotation_parameters[i].eye_x
        + rotation_matrices[i][8] * -rotation_parameters[i].eye_z;
    if (rotation_screen_angles[i] != 0) {
        rotation_parameters[i].table_start = rotation_parameters[i].start_y + ENTRIES_BEFORE * ONE;
        rotation_parameters[i].table_line_step = cosine_degrees(rotation_screen_angles[i]);
        rotation_parameters[i].coefficient_pixel_step = sine_degrees(rotation_screen_angles[i]);
        coefficient_table_sizes[i] = ENTRIES_WHEN_ROTATED;
        for (j = 0; j < coefficient_table_sizes[i]; j++) {
            depth = rotation_matrices[i][7] * (j - ENTRIES_BEFORE - rotation_parameters[i].eye_y) + start;
            if (depth / 256 != 0 && DISTANCE <= FARTHEST && DISTANCE >= 0)
                rotation_coefficients[i][j] = (DISTANCE >> 6) & 0x7FFF;
            else
                rotation_coefficients[i][j] = NOT_SEEN;
        }
    } else {
        /* -1 is offset 0 (see vdp2_memory_setup_apply) */
        if (coefficient_table_offsets[i] != 0 && coefficient_table_offsets[i] != -1)
            rotation_parameters[i].table_start =
                rotation_parameters[i].start_y + (s32)(coefficient_table_offsets[i] / 2 * 65536.0);
        else
            rotation_parameters[i].table_start = rotation_parameters[i].start_y;
        rotation_parameters[i].table_line_step = cosine_degrees(0);
        rotation_parameters[i].coefficient_pixel_step = sine_degrees(0);
        coefficient_table_sizes[i] = display_height;
        for (j = 0; j < coefficient_table_sizes[i]; j++) {
            depth = rotation_matrices[i][7] * (j - rotation_parameters[i].eye_y) + start;
            if (depth / 256 != 0 && DISTANCE <= FARTHEST && DISTANCE >= 0)
                rotation_coefficients[i][j] = (DISTANCE >> 6) & 0x7FFF;
            else
                rotation_coefficients[i][j] = NOT_SEEN;
        }
    }
    coefficient_tables_changed[i] = 1;
}

/* Tilts like a wall, about the vertical axis, with a coefficient for each column. coefficient_tables_by_column
   selects this, and nothing sets it. The distance test differs from the one in rotation_tilt_lines in the original
   too. */
void rotation_tilt_columns(s32 angle) {
    s32 sine, cosine;
    s32 a, b, c, d, e, f;
    s32 total, start, depth;
    u32 j;
    u16 i;

    switch (display_selected_layer) {
    case LAYER_RBG0:
        i = 0;
        vdp2_rotation_registers.table_control = (vdp2_rotation_registers.table_control & 0xFF00) | TABLE_ON;
        break;
    case LAYER_RBG1:
        i = 1;
        vdp2_rotation_registers.table_control = (vdp2_rotation_registers.table_control & 0xFF) | TABLE_ON << 8;
        break;
    default:
        return;
    }
    sine = sine_degrees(angle);
    cosine = cosine_degrees(angle);
    a = rotation_matrices[i][0];
    b = rotation_matrices[i][2];
    c = rotation_matrices[i][3];
    d = rotation_matrices[i][5];
    e = rotation_matrices[i][6];
    f = rotation_matrices[i][8];
    rotation_matrices[i][0] = fixed_multiply(a, cosine) - fixed_multiply(b, sine);
    rotation_matrices[i][2] = fixed_multiply(a, sine) + fixed_multiply(b, cosine);
    rotation_matrices[i][3] = fixed_multiply(c, cosine) - fixed_multiply(d, sine);
    rotation_matrices[i][5] = fixed_multiply(c, sine) + fixed_multiply(d, cosine);
    rotation_matrices[i][6] = fixed_multiply(e, cosine) - fixed_multiply(f, sine);
    rotation_matrices[i][8] = fixed_multiply(e, sine) + fixed_multiply(f, cosine);
    rotation_parameters[i].matrix[0] = rotation_matrices[i][0];
    rotation_parameters[i].matrix[2] = rotation_matrices[i][2];
    rotation_parameters[i].matrix[3] = rotation_matrices[i][3];
    rotation_parameters[i].matrix[4] = rotation_matrices[i][4];
    rotation_parameters[i].matrix[5] = rotation_matrices[i][5];
    total = rotation_matrices[i][6] * (rotation_parameters[i].eye_x - rotation_parameters[i].center_x)
            + rotation_matrices[i][7] * (rotation_parameters[i].eye_y - rotation_parameters[i].center_y)
            + rotation_matrices[i][8] * (rotation_parameters[i].eye_z - rotation_parameters[i].center_z)
            + (s32)(rotation_parameters[i].center_z * 65536.0) + rotation_depth_offsets[i];
    start = rotation_matrices[i][7] * -rotation_parameters[i].eye_y
        + rotation_matrices[i][8] * -rotation_parameters[i].eye_z;
    if (rotation_screen_angles[i] != 0) {
        rotation_parameters[i].table_start = rotation_parameters[i].start_x + ENTRIES_BEFORE * ONE;
        rotation_parameters[i].table_line_step = cosine_degrees(rotation_screen_angles[i] + DEGREES(90));
        rotation_parameters[i].coefficient_pixel_step = sine_degrees(rotation_screen_angles[i] + DEGREES(90));
        coefficient_table_sizes[i] = ENTRIES_WHEN_ROTATED;
        for (j = 0; j < coefficient_table_sizes[i]; j++) {
            depth = rotation_matrices[i][6] * (j - ENTRIES_BEFORE - rotation_parameters[i].eye_x) + start;
            if (depth / 256 != 0 && ((DISTANCE > FARTHEST) | (DISTANCE < 0)) == 0)
                rotation_coefficients[i][j] = (DISTANCE >> 6) & 0x7FFF;
            else
                rotation_coefficients[i][j] = NOT_SEEN;
        }
    } else {
        rotation_parameters[i].table_start = rotation_parameters[i].start_x;
        rotation_parameters[i].table_line_step = cosine_degrees(DEGREES(90));
        rotation_parameters[i].coefficient_pixel_step = sine_degrees(DEGREES(90));
        coefficient_table_sizes[i] = display_width;
        for (j = 0; j < coefficient_table_sizes[i]; j++) {
            depth = rotation_matrices[i][6] * (j - rotation_parameters[i].eye_x) + start;
            if (depth / 256 != 0 && ((DISTANCE > FARTHEST) | (DISTANCE < 0)) == 0)
                rotation_coefficients[i][j] = (DISTANCE >> 6) & 0x7FFF;
            else
                rotation_coefficients[i][j] = NOT_SEEN;
        }
    }
    coefficient_tables_changed[i] = 1;
}

/* Spin about the axis that is perpendicular to the plane */
void rotation_turn_matrix(s32 angle) {
    s32 sine, cosine;
    s32 a, b, c, d, e, f;
    u16 i;

    switch (display_selected_layer) {
    case LAYER_RBG0:
        i = 0;
        break;
    case LAYER_RBG1:
        i = 1;
        break;
    default:
        return;
    }
    sine = sine_degrees(angle);
    cosine = cosine_degrees(angle);
    a = rotation_matrices[i][0];
    b = rotation_matrices[i][1];
    c = rotation_matrices[i][3];
    d = rotation_matrices[i][4];
    e = rotation_matrices[i][6];
    f = rotation_matrices[i][7];
    rotation_matrices[i][0] = fixed_multiply(a, cosine) + fixed_multiply(b, sine);
    rotation_matrices[i][1] = -fixed_multiply(a, sine) + fixed_multiply(b, cosine);
    rotation_matrices[i][3] = fixed_multiply(c, cosine) + fixed_multiply(d, sine);
    rotation_matrices[i][4] = -fixed_multiply(c, sine) + fixed_multiply(d, cosine);
    rotation_matrices[i][6] = fixed_multiply(e, cosine) + fixed_multiply(f, sine);
    rotation_matrices[i][7] = -fixed_multiply(e, sine) + fixed_multiply(f, cosine);
    rotation_parameters[i].matrix[0] = rotation_matrices[i][0];
    rotation_parameters[i].matrix[1] = rotation_matrices[i][1];
    rotation_parameters[i].matrix[3] = rotation_matrices[i][3];
    rotation_parameters[i].matrix[4] = rotation_matrices[i][4];
}

/* Rotates about the middle of the screen. This changes the start point and the steps of the screen scan and leaves
   the matrix alone. */
void rotation_turn(s32 angle) {
    u16 i;
    s32 x, y;

    switch (display_selected_layer) {
    case LAYER_RBG0:
        i = 0;
        break;
    case LAYER_RBG1:
        i = 1;
        break;
    default:
        return;
    }
    if (coefficient_table_offsets[i] != 0 && (rotation_tilt_angles[i] != 0 || rotation_depth_offsets[i] != 0)) {
        rotation_screen_angles[i] = 0;
        return;
    }
    rotation_screen_angles[i] += angle;
    if (rotation_screen_angles[i] >= DEGREES(360))
        rotation_screen_angles[i] -= DEGREES(360);
    if (rotation_screen_angles[i] < 0)
        rotation_screen_angles[i] += DEGREES(360);
    x = fixed_multiply(cosine_degrees(rotation_screen_angles[i]), rotation_center_x[i]);
    y = fixed_multiply(-sine_degrees(rotation_screen_angles[i]), rotation_center_y[i]);
    rotation_parameters[i].start_x = rotation_center_x[i] - x - y;
    rotation_parameters[i].start_y = rotation_center_y[i]
                                  - fixed_multiply(sine_degrees(rotation_screen_angles[i]), rotation_center_x[i])
                                  - fixed_multiply(cosine_degrees(rotation_screen_angles[i]), rotation_center_y[i]);
    rotation_parameters[i].start_z = 0;
    rotation_parameters[i].line_step_x = -sine_degrees(rotation_screen_angles[i]);
    rotation_parameters[i].line_step_y = cosine_degrees(rotation_screen_angles[i]);
    rotation_parameters[i].pixel_step_x = cosine_degrees(rotation_screen_angles[i]);
    rotation_parameters[i].pixel_step_y = sine_degrees(rotation_screen_angles[i]);
}
