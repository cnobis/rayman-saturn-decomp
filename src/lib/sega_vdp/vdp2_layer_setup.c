/* Packs LayerSettings into the VDP2 registers. */
#include "common.h"
#include "lib/sega_vdp.h"

#define PUT(REGISTER, MASK, SHIFT, SETTING) \
    bits = SETTING;                         \
    bits = bits << SHIFT & MASK;            \
    REGISTER = REGISTER & (0xFFFF ^ MASK) | bits

#define PUT_NAME_CONTROL(REGISTER)                                            \
    REGISTER = settings->name_control;                                        \
    REGISTER = (settings->one_word_names << 15 & 0x8000) | REGISTER & 0x7FFF; \
    REGISTER = REGISTER & 0xBFFF | character_only

#define LAYERS_ON vdp2_screen_registers.layers_on
#define FORMAT vdp2_layer_registers.formats
#define NAME_CONTROL vdp2_layer_registers.name_controls
#define PLANE_SIZES vdp2_layer_registers.plane_sizes
#define MAP_OFFSETS vdp2_layer_registers.map_offsets

/* Map addresses are counted in units of one map. The map registers take the low six bits, map_offsets the upper
   three. */
#define MAP_NUMBER(i) ((settings->maps[i] - VDP2_MEMORY) / map_bytes)

void layer_setup_clear(LayerSettings *settings) {
    u8 i;

    settings->shown = 0;
    settings->big_tiles = 0;
    settings->one_word_names = 0;
    settings->plane_size = 0;
    settings->bitmap_size = 0;
    settings->color_mode = 0;
    settings->bitmap = 0;
    settings->character_only = 0;
    settings->over_mode = 0;
    settings->name_control = 0;
    for (i = 0; i < 16; i++)
        settings->maps[i] = 0;
}

/* RBG0 shows rotation parameter set A, B or both, depending on first_rotation_on and second_rotation_on. With both on
   they share the maps. RBG1 needs first_rotation_on at 1 and second_rotation_on at 2 and uses the registers of NBG0.
   Otherwise its maps are written through uninitialized pointers.

   map_bytes is not set for a bitmap, and the low bits of the map numbers are garbage. That does no harm, since the
   address of a bitmap is in map_offsets alone. */
void layer_setup_apply(u16 which, LayerSettings *settings) {
    u16 map_bytes;
    u16 *second_map; /* copy of the maps for rotation parameter set B */
    u16 map_count;   /* in registers (two maps each) */
    u16 bits;
    u16 value;
    u16 *map;
    u16 *map_offset;
    u16 offset_shift;
    u16 character_only;
    u16 i;

    second_map = 0;
    character_only = settings->character_only << 14 & 0x4000;
    switch (which) {
    case LAYER_NBG0:
        PUT(LAYERS_ON, 1, 0, settings->shown);
        PUT(FORMAT[0], 1, 0, settings->big_tiles);
        PUT_NAME_CONTROL(NAME_CONTROL[0]);
        PUT(PLANE_SIZES, 3, 0, settings->plane_size);
        PUT(FORMAT[0], 0xC, 2, settings->bitmap_size);
        PUT(FORMAT[0], 0x70, 4, settings->color_mode);
        PUT(FORMAT[0], 2, 1, settings->bitmap);
        MAP_OFFSETS[0] &= 0xFFF0;
        map_offset = &MAP_OFFSETS[0];
        offset_shift = 0;
        map = &vdp2_layer_registers.maps[0];
        map_count = 2;
        break;
    case LAYER_NBG1:
        PUT(LAYERS_ON, 2, 1, settings->shown);
        PUT(FORMAT[0], 0x100, 8, settings->big_tiles);
        PUT_NAME_CONTROL(NAME_CONTROL[1]);
        PUT(PLANE_SIZES, 0xC, 2, settings->plane_size);
        PUT(FORMAT[0], 0xC00, 10, settings->bitmap_size);
        PUT(FORMAT[0], 0x3000, 12, settings->color_mode);
        PUT(FORMAT[0], 0x200, 9, settings->bitmap);
        MAP_OFFSETS[0] &= 0xFF0F;
        map_offset = &MAP_OFFSETS[0];
        offset_shift = 4;
        map = &vdp2_layer_registers.maps[2];
        map_count = 2;
        break;
    case LAYER_NBG2:
        PUT(LAYERS_ON, 4, 2, settings->shown);
        PUT(FORMAT[1], 1, 0, settings->big_tiles);
        PUT_NAME_CONTROL(NAME_CONTROL[2]);
        PUT(PLANE_SIZES, 0x30, 4, settings->plane_size);
        PUT(FORMAT[1], 2, 1, settings->color_mode);
        MAP_OFFSETS[0] &= 0xF0FF;
        map_offset = &MAP_OFFSETS[0];
        offset_shift = 8;
        map = &vdp2_layer_registers.maps[4];
        map_count = 2;
        break;
    case LAYER_NBG3:
        PUT(LAYERS_ON, 8, 3, settings->shown);
        PUT(FORMAT[1], 0x10, 4, settings->big_tiles);
        PUT_NAME_CONTROL(NAME_CONTROL[3]);
        PUT(PLANE_SIZES, 0xC0, 6, settings->plane_size);
        PUT(FORMAT[1], 0x20, 5, settings->color_mode);
        MAP_OFFSETS[0] &= 0xFFF;
        map_offset = &MAP_OFFSETS[0];
        offset_shift = 12;
        map = &vdp2_layer_registers.maps[6];
        map_count = 2;
        break;
    case LAYER_RBG0:
        PUT(LAYERS_ON, 0x10, 4, settings->shown);
        PUT(FORMAT[1], 0x100, 8, settings->big_tiles);
        PUT_NAME_CONTROL(NAME_CONTROL[4]);
        PUT(FORMAT[1], 0x400, 10, settings->bitmap_size);
        PUT(FORMAT[1], 0x7000, 12, settings->color_mode);
        PUT(FORMAT[1], 0x200, 9, settings->bitmap);
        map_count = 8;
        if (first_rotation_on == 1 && second_rotation_on == 1) {
            MAP_OFFSETS[1] &= 0xFFF0;
            map_offset = &MAP_OFFSETS[1];
            offset_shift = 0;
            map = &vdp2_layer_registers.plane_maps[0];
            second_map = &vdp2_layer_registers.plane_maps[8];
            value = settings->plane_size;
            bits = (value << 8 & 0x300) | (value << 12 & 0x3000);
            PLANE_SIZES = PLANE_SIZES & 0xFCFF | bits;
            value = settings->over_mode;
            bits = (value << 10 & 0xC00) | value << 14;
            PLANE_SIZES = PLANE_SIZES & 0x33FF | bits;
        } else if (first_rotation_on == 1) {
            MAP_OFFSETS[1] &= 0xFFF0;
            map_offset = &MAP_OFFSETS[1];
            offset_shift = 0;
            map = &vdp2_layer_registers.plane_maps[0];
            PUT(PLANE_SIZES, 0x300, 8, settings->plane_size);
            PUT(PLANE_SIZES, 0xC00, 10, settings->over_mode);
        } else if (second_rotation_on == 1) {
            MAP_OFFSETS[1] &= 0xFF0F;
            map_offset = &MAP_OFFSETS[1];
            offset_shift = 4;
            map = &vdp2_layer_registers.plane_maps[8];
            PUT(PLANE_SIZES, 0x3000, 12, settings->plane_size);
            PLANE_SIZES = settings->over_mode << 14 | PLANE_SIZES & 0x3FFF;
        } else
            return;
        break;
    case LAYER_RBG1:
        if (first_rotation_on == 1 && second_rotation_on == 2) {
            LAYERS_ON &= 0xFFDF;
            if (settings->shown != 0)
                LAYERS_ON |= 0x20;
            PUT(FORMAT[0], 1, 0, settings->big_tiles);
            PUT_NAME_CONTROL(NAME_CONTROL[0]);
            PUT(PLANE_SIZES, 0x3000, 12, settings->plane_size);
            PLANE_SIZES = settings->over_mode << 14 | PLANE_SIZES & 0x3FFF;
            PUT(FORMAT[0], 0x70, 4, settings->color_mode);
            FORMAT[0] &= 0xFFFD;
            FORMAT[0] |= 0; /* no effect, but in the original */
            map_count = 8;
            MAP_OFFSETS[1] &= 0xFF0F;
            map_offset = &MAP_OFFSETS[1];
            offset_shift = 4;
            map = &vdp2_layer_registers.plane_maps[8];
        }
        break;
    }
    if (settings->bitmap == 1)
        /* Bitmaps are aligned to 128 KB. */
        *map_offset |= (settings->maps[0] - VDP2_MEMORY >> 17 & 7) << offset_shift;
    else {
        if (settings->one_word_names == 1) {
            if (settings->big_tiles == 0)
                map_bytes = 64 * 64 * 2;
            else
                map_bytes = 32 * 32 * 2;
        } else {
            if (settings->big_tiles == 0)
                map_bytes = 64 * 64 * 4;
            else
                map_bytes = 32 * 32 * 4;
        }
        bits = (MAP_NUMBER(0) & 0x1C0) >> 6;
        *map_offset |= bits << offset_shift;
    }
    for (i = 0; i < map_count; i++) {
        map[i] = MAP_NUMBER(i * 2) & 0x3F;
        map[i] = map[i] | ((MAP_NUMBER(i * 2 + 1) & 0x3F) << 8 & 0x3F00);
    }
    if (second_map != 0) {
        offset_shift = 4;
        *map_offset &= 0xF;
        *map_offset |= *map_offset << offset_shift;
        for (i = 0; i < map_count; i++) {
            second_map[i] = MAP_NUMBER(i * 2) & 0x3F;
            second_map[i] = second_map[i] | ((MAP_NUMBER(i * 2 + 1) & 0x3F) << 8 & 0x3F00);
        }
    }
    if (vdp2_registers_pending == PENDING_NOTHING)
        vdp2_registers_pending = PENDING_REGISTERS;
}
