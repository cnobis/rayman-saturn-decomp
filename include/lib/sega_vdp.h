/* Sega's display library for the VDP1 and VDP2.

   Changes to the VDP2 registers go to copies in work RAM. display_vblank_start sends the copies to the chip. */
#ifndef LIB_SEGA_VDP_H
#define LIB_SEGA_VDP_H

#include "types.h"

/* Register names are those of the VDP1 and VDP2 manuals. */
#define VDP1_MEMORY 0x25C00000
#define VDP2_MEMORY 0x25E00000
#define COLOR_MEMORY 0x25F00000
#define VDP2_REGISTERS 0x25F80000
#define VDP1_TVMR (*(u16 *)0x25D00000)
#define VDP1_FBCR (*(u16 *)0x25D00002)
#define VDP1_EWDR (*(u16 *)0x25D00006) /* erase color, upper left corner, lower right corner */
#define VDP1_EWLR (*(u16 *)0x25D00008)
#define VDP1_EWRR (*(u16 *)0x25D0000A)
#define VDP1_EDSR (*(volatile u16 *)0x25D00010)
#define EDSR_DRAWING_ENDED 2
#define VDP2_TVSTAT (*(volatile u16 *)0x25F80004)

/* Layer masks. RBG1 replaces NBG0, and EXBG, the external video input, replaces NBG1. */
#define LAYER_RBG0 1
#define LAYER_RBG1 2
#define LAYER_NBG0 4
#define LAYER_NBG1 8
#define LAYER_NBG2 16
#define LAYER_NBG3 32
#define LAYER_EXBG 128
/* A sprite pixel selects one of eight priorities and one of eight color calculation ratios. The first mask also
   stands for all sprites where they share a setting. */
#define LAYER_SPRITES 256
#define LAYER_SPRITES_SECOND 512
#define LAYER_SPRITES_THIRD 1024
#define LAYER_SPRITES_FOURTH 2048
#define LAYER_SPRITES_FIFTH 4096
#define LAYER_SPRITES_SIXTH 8192
#define LAYER_SPRITES_SEVENTH 16384
#define LAYER_SPRITES_EIGHTH 32768
/* Only for vdp2_set_window: the choice between the rotation parameter sets, and color calculation */
#define LAYER_ROTATION_WINDOW 0x10000
#define LAYER_COLOR_CALC 0x20000
#define LAYER_UNKNOWN 0x40000 /* has a color bank, but no register */
#define LAYER_BACK 0x80000

/* Ratio that turns color calculation off. With a ratio from 0 to 31 a layer keeps (31 - ratio) / 32 of its color, and
   the rest comes from what is behind it. */
#define UNMIXED 32

/* Fill in after layer_setup_clear and pass to layer_setup_apply. */
typedef struct {
    u8 shown;
    u8 big_tiles;      /* 16x16 pixels */
    u8 one_word_names; /* map entries of one halfword, else two */
    u8 plane_size;
    u8 bitmap_size;
    u8 color_mode;
    u8 bitmap;
    u8 over_mode;      /* what a rotating layer shows outside its map */
    u8 character_only; /* one-halfword entries have a longer tile number and no flip bits */
    u16 name_control;  /* the tile bits that a one-halfword entry has no room for */
    u32 maps[16];      /* addresses. NBG0 to NBG3 only use the first four */
} LayerSettings;

/* 16.16 fixed point */
typedef struct {
    s32 x;
    s32 y;
    s32 step; /* per screen pixel */
} Line;

/* Line and column scroll of NBG0 or NBG1 */
typedef struct {
    u8 use_step;
    u8 use_y;
    u8 use_x;
    u8 use_columns;
    u8 interval;      /* 0 to 3: an entry for every 1, 2, 4 or 8 lines */
    s32 line_address; /* in VDP2 memory */
    s32 column_address;
    Line lines[512];
    s32 columns[64];
} LineTable;

/* Rotation parameters as the VDP2 reads them from its memory. The manual calls the fields Xst, Yst, Zst, dXst, dYst,
   dX, dY, A to F, Px, Py, Pz, Cx, Cy, Cz, Mx, My, kx, ky, KAst, dKAst and dKAx. The eye and the center are whole
   pixels, the rest is 16.16 fixed point. */
typedef struct {
    s32 start_x;     /* first pixel of the screen, then the steps per line and per pixel */
    s32 start_y;
    s32 start_z;
    s32 line_step_x;
    s32 line_step_y;
    s32 pixel_step_x;
    s32 pixel_step_y;
    s32 matrix[6];   /* upper two rows */
    s16 eye_x;
    s16 eye_y;
    s16 eye_z;
    s16 unused_1;
    s16 center_x;
    s16 center_y;
    s16 center_z;
    s16 unused_2;
    s32 x;           /* scroll position */
    s32 y;
    s32 step_x;      /* replaced by the coefficients while a table is on */
    s32 step_y;
    s32 table_start; /* first coefficient, and the steps per line and per pixel */
    s32 table_line_step;
    s32 coefficient_pixel_step;
    s32 unused_3[8]; /* set B starts 128 bytes after set A */
} RotationParameters;

/* Copies of the VDP2 registers. Each struct covers a contiguous range on the chip in the same order. */
typedef struct { /* from 0x00 */
    u16 screen_mode;       /* TVMD */
    u16 outside_signals;   /* EXTEN */
    u16 status;            /* TVSTAT */
    u16 memory_size;       /* VRSIZE */
    u16 counters[2];       /* HCNT, VCNT */
    u16 unused;
    u16 memory_control;    /* RAMCTL */
    u16 cycle_patterns[8]; /* CYCA0 to CYCB1 */
    u16 layers_on;         /* BGON, from bit 8 on set for each layer whose color 0 is opaque */
    u16 mosaic;            /* MZCTL */
    u16 special_codes[2];  /* SFSEL, SFCODE */
} ScreenRegisters;

typedef struct {            /* from 0x28 */
    u16 formats[2];         /* CHCTLA for NBG0 and NBG1, CHCTLB for the others */
    u16 bitmap_palettes[2]; /* BMPNA, BMPNB */
    u16 name_controls[5];   /* PNCN0 to PNCN3, PNCR */
    u16 plane_sizes;        /* PLSZ */
    u16 map_offsets[2];     /* MPOFN, MPOFR */
    u16 maps[8];            /* MPABN0 to MPCDN3 (two maps per halfword) */
    u16 plane_maps[16];     /* MPABRA to MPOPRB */
} LayerRegisters;

typedef struct {
    s32 x;
    s32 y;
    s32 step_x; /* 0x10000 is 1:1, larger values shrink the layer */
    s32 step_y;
} ScaledScroll;

typedef struct {
    s16 x;
    s16 y;
} PlainScroll;

typedef struct {            /* from 0x70 */
    ScaledScroll scaled[2]; /* SCXIN0 to ZMYDN1: NBG0 and NBG1 */
    PlainScroll plain[2];   /* SCXN2 to SCYN3: NBG2 and NBG3 */
    s16 shrink_limits;      /* ZMCTL */
    u16 line_control;       /* SCRCTL */
    u32 column_table;       /* VCSTA (in halfwords like all addresses here) */
    u32 line_tables[2];     /* LSTA0, LSTA1 */
    u32 line_colors;        /* LCTA */
    u32 back_colors;        /* BKTA */
} ScrollRegisters;

typedef struct {             /* from 0xB0 */
    u16 mode;                /* RPMD */
    u16 reading;             /* RPRCTL */
    u16 table_control;       /* KTCTL (set A in the low byte) */
    u16 table_quarters;      /* KTAOF (set A in the low byte) */
    u16 outside_patterns[2]; /* OVPNRA, OVPNRB */
    s32 parameters_address;  /* RPTA */
} RotationRegisters;

typedef struct {
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;
} WindowCorners;

typedef struct {              /* from 0xC0 */
    WindowCorners windows[2]; /* WPSX0 to WPEY1 */
    u16 controls[4];          /* WCTLA to WCTLD (a byte per layer) */
    u32 line_tables[2];       /* LWTA0, LWTA1 */
} WindowRegisters;

typedef struct {            /* from 0xE0 */
    u16 sprite_control;     /* SPCTL */
    u16 shadow;             /* SDCTL */
    u16 color_banks[2];     /* CRAOFA, CRAOFB */
    u16 line_color_layers;  /* LNCLEN */
    u16 special_priorities; /* SFPRMD */
    u16 color_calc;         /* CCCTL */
    u16 special_color_calc; /* SFCCMD */
} ColorRegisters;

/* Indexes of vdp2_color_offset_registers, which start at 0x110 */
enum {
    OFFSET_LAYERS = 0, /* CLOFEN (the layers that have an offset) */
    OFFSET_CHOICE = 1, /* CLOFSL (1 for the layers that use set B) */
    OFFSET_RED_A = 2,  /* COAR to COBB */
    OFFSET_GREEN_A = 3,
    OFFSET_BLUE_A = 4,
    OFFSET_RED_B = 5,
    OFFSET_GREEN_B = 6,
    OFFSET_BLUE_B = 7
};

/* Bits of vdp2_registers_changed */
enum {
    CHANGED_COLOR_OFFSETS = 4,
    CHANGED_LAYER_RATIOS = 8,
    CHANGED_SPRITE_RATIOS = 16,
    CHANGED_LAYER_PRIORITIES = 32,
    CHANGED_SPRITE_PRIORITIES = 64,
    CHANGED_COLOR_CONTROL = 128
};

/* vdp2_registers_pending */
enum {
    PENDING_NOTHING = 0,   /* also while layer_select holds the registers back */
    PENDING_REGISTERS = 1, /* registers up to 0xDF, rotation parameters and coefficient tables */
    PENDING_LINES = 2      /* line and column scroll tables as well */
};

/* Two statements, so an if around it needs braces */
#define VDP2_SET_BITS(CHANGED, COPY, MASK, BITS) \
    vdp2_registers_changed |= CHANGED;           \
    COPY = (COPY & (0xFFFF ^ (MASK))) | (BITS)

extern u16 display_width;
extern u16 display_height;
extern s32 display_selected_layer; /* LAYER_ bit that the layer_ functions work on */

extern u16 frame_change_mode;
extern s32 frame_change_interval;          /* in vblanks */
extern s32 frame_change_early_write;       /* 1 to erase the frame from one vblank before the swap */
extern s32 frame_change_waits_for_drawing; /* 1 to delay a swap until the VDP1 has finished drawing */
extern u16 vdp1_mode_value;                /* TVMR and FBCR */
extern u16 vdp1_frame_change_value;
extern u16 vdp1_interlace_bits;            /* not 0 if a frame has only every other line */

/* Registers up to 0xDF (sent together) */
extern s32 vdp2_registers_address;
extern u16 vdp2_registers_pending;
extern ScreenRegisters vdp2_screen_registers;
extern LayerRegisters vdp2_layer_registers;
extern ScrollRegisters vdp2_scroll_registers;
extern RotationRegisters vdp2_rotation_registers;
extern WindowRegisters vdp2_window_registers;

/* Registers from 0xE0 on. They are sent by group as marked in vdp2_registers_changed. They are volatile because a fade
   changes them in the vblank interrupt. */
extern volatile u8 vdp2_registers_changed;
extern volatile ColorRegisters vdp2_color_control_copy;
extern volatile u16 vdp2_sprite_priority_copy[4];   /* PRISA to PRISD */
extern volatile u16 vdp2_layer_priority_copy[3];    /* PRINA, PRINB, PRIR */
extern volatile u16 vdp2_sprite_ratio_copy[4];      /* CCRSA to CCRSD */
extern volatile u16 vdp2_layer_ratio_copy[4];       /* CCRNA, CCRNB, CCRR, CCRLB */
extern volatile u16 vdp2_color_offset_registers[8]; /* see OFFSET_LAYERS */

extern LayerSettings vdp2_layer_settings;
extern u8 layer_picture_number; /* picture of the ending that ending_picture_lay_out shows */

/* Line and column scroll tables for the next vblank: target, source, and length in longwords */
extern s32 line_list_copy[2];
extern u16 line_list_length;
extern s32 cell_list_copy[2];
extern u16 cell_list_length;

/* Layer masks of the users of color RAM */
extern u32 color_bank_users[8];     /* per bank of 256 colors */
extern u32 color_memory_whole_user; /* layer that has all banks */

/* Rotation parameter sets A and B */
extern u8 first_rotation_on;
extern u8 second_rotation_on;
extern RotationParameters rotation_parameters[2];
extern s32 rotation_parameters_target;      /* in VDP2 memory */
extern u16 rotation_copied_count;           /* sets to copy */
extern u16 rotation_mode_saved;             /* RPMD while no window selects the set */
extern s32 rotation_tilt_angles[2];         /* degrees in 16.16 fixed point */
extern s32 rotation_spin_angles[2];
extern s32 rotation_screen_angles[2];
extern s32 rotation_depth_offsets[2];
extern s16 rotation_coefficients[2][820];   /* per line or column */
extern s32 coefficient_table_offsets[2];    /* in VDP2 memory */
extern s32 coefficient_table_addresses[2];
extern u32 coefficient_table_sizes[2];      /* in entries */
extern s16 coefficient_tables_changed[2];
extern s16 coefficient_tables_by_column[2]; /* never set */

/* lib/sega_vdp/frame_change.c */
void frame_change_set_interval(u16 interval);
void frame_change_wait(void);
void frame_change_init(void);
void display_vblank_start(void);
void display_vblank_end(void);

/* lib/sega_vdp/vdp2_layers.c */
void display_init(void);
void layer_select(s32 layer);
void layer_finish(void);
void layer_set_position(s32 x, s32 y, s32 z);
void layer_move(s32 x, s32 y, s32 z);
void layer_set_size(s32 width, s32 height);

/* lib/sega_vdp/vdp2_transfer.c */
void vdp2_write_pending(void);
void copy_halfwords(s32 destination, s32 source, s32 count);
void vdp2_set_color_memory_mode(u32 mode);

/* lib/sega_vdp/vdp2_screen.c */
void vdp2_set_back_colors(u32 at, u16 lines, s32 colors);
void vdp2_set_screen_mode(u8 interlace, u8 height, u8 width);

/* lib/sega_vdp/vdp2_priorities.c */
void vdp2_set_priority(u32 mask, u8 priority);
void vdp2_set_sprite_color_calc(u32 priority, u8 condition);
void vdp2_set_sprite_type(u8 type, u8 mixed, u8 window);

/* lib/sega_vdp/vdp2_color_banks.c */
u32 color_bank_allocate(u32 layer, u32 colors, u8 solid);
void color_bank_write(u32 layer, u32 first, u32 n, void *colors);

/* lib/sega_vdp/vdp2_memory_setup.c */
void vdp2_set_cycle_patterns(s16 *patterns);

/* lib/sega_vdp/vdp2_layer_setup.c */
void layer_setup_clear(LayerSettings *settings);
void layer_setup_apply(u16 which, LayerSettings *settings);

/* lib/sega_vdp/vdp2_color_calculation.c */
void vdp2_init_layers(void);
s32 vdp2_color_memory_mode(void);
void vdp2_fade_stop(void);
void vdp2_set_color_calc_ratio(u32 mask, u8 ratio);
void vdp2_fade_step(void);
void vdp2_add_color_offset(s32 bank, s16 red, s16 green, s16 blue);
void vdp2_set_shadow_layers(u32 mask);

/* lib/sega_vdp/vdp2_color_offset.c */
void vdp2_set_color_offset(u32 bank, u32 mask, s16 red, s16 green, s16 blue);

/* lib/sega_vdp/vdp2_window.c */
void vdp2_set_window(u8 window, u32 logic_layers, u32 layers, u32 area_layers, u16 left, u16 top, u16 right,
                     u16 bottom);

/* lib/sega_vdp/vdp2_line_scroll.c */
void layer_lines_clear(LineTable *table);
void layer_lines_apply(LineTable *table);

/* lib/sega_vdp/vdp2_rotation.c */
s32 rotation_init(u32 table, u16 planes, s32 first_on, s32 second_on);
void rotation_update(s32 tilt, s32 spin, s32 turn);

/* lib/sega_vdp/vdp2_layer_color_bank.c */
void layer_set_color_bank(s32 mask, s32 bank, u8 solid);
s32 layer_color_bank(u32 layer);

/* lib/sega_vdp/vdp2_window_bits.c */
void vdp2_set_window_bits(s32 chosen, s32 layers, u8 *controls, u8 set, u8 clear);

/* lib/sega_vdp/vdp1_mode.c */
s32 vdp1_init_drawing(s32 *command_base);
void vdp1_set_mode(u16 mode, u16 size, u16 interlace);
void vdp1_set_clear(u16 color, u16 left, u16 top, u16 right, u16 bottom);
void vdp1_wait_for_end(void);
void vdp1_set_shrink_pixels(s32 on);

/* 16.16 fixed point (in assembly) */
s32 fixed_multiply(s32 a, s32 b);
s32 fixed_divide(s32 a, s32 b);

#endif
