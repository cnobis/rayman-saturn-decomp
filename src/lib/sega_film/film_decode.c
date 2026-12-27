/* A Cinepak frame consists of strips, and a strip of 4x4 blocks. Each strip has two codebooks of up to 256 codes, and a
   code is 2x2 pixels. A fine block (V4 in most descriptions of the format) takes four codes of the first codebook. A
   coarse block (V1) takes one code of the second and doubles its pixels.

   Delta frames only draw the blocks that changed and can also replace single codes. Which blocks and codes, and whether
   a block is fine or coarse, is given by 32-bit masks interleaved with the data.

   Pixels are 32-bit xBGR or 16-bit xBBBBBGGGGGRRRRR (top bit set means opaque). The game only uses 16 bits. The
   codebook and strip functions for that depth are in assembly (behind film_sound.c). */
#include "common.h"
#include "lib/libc.h"
#include "lib/sega_film.h"

/* Chunk type in the first byte, size in the next three */
enum {
    CHUNK_KEY_STRIP = 0x10,
    CHUNK_CHANGE_STRIP = 0x11,
    CHUNK_FINE_CODEBOOK = 0x20,
    CHUNK_FINE_CODEBOOK_CHANGES = 0x21, /* codes selected by masks */
    CHUNK_COARSE_CODEBOOK = 0x22,
    CHUNK_COARSE_CODEBOOK_CHANGES = 0x23,
    CHUNK_KEY_BLOCKS = 0x30,     /* every block (fine or coarse by mask) */
    CHUNK_CHANGED_BLOCKS = 0x31, /* blocks selected by masks */
    CHUNK_COARSE_BLOCKS = 0x32   /* every block (all coarse) */
};

/* The two forms give the same value but compile differently, so each has to stay where it is. */
#define CHUNK_SIZE(chunk) (((*(s16 *)(chunk) << 16) | *(u16 *)((chunk) + 2)) & 0xFFFFFF)
#define CHUNK_SIZE_SPLIT(chunk) \
    (((*(s16 *)(chunk) << 16 & 0xFFFF0000) | (*(s16 *)((chunk) + 2) & 0xFFFF)) & 0xFFFFFF)

/* Clamping by lookup. The three tables of a depth are adjacent in memory. Code indexes the middle one with values out
   of range on purpose and lands in a neighbor. */
extern s32 clamp_below_15[];
extern s32 clamp_within_15[];
extern s32 clamp_above_15[];
extern s32 clamp_below_24[];
extern s32 clamp_within_24[];
extern s32 clamp_above_24[];

void film_read_codebook_15();
void film_draw_key_strip_15();
void film_draw_change_strip_15();

void film_build_clamp_tables(void) {
    u32 i;

    for (i = 0; i < 32; i++) {
        clamp_below_15[i] = 0;
        clamp_within_15[i] = i;
        clamp_above_15[i] = 31;
    }
    for (i = 0; i < 256; i++) {
        clamp_below_24[i] = 0;
        clamp_within_24[i] = i;
        clamp_above_24[i] = 255;
    }
}

/* The masks are not aligned, so they are read by bytes. */
#define READ_MASK() \
    mask = (u8)*data++; \
    mask = mask << 8 | (u8)*data++; \
    mask = mask << 8 | (u8)*data++; \
    mask = mask << 8 | (u8)*data++; \
    mask_bits = 32

#define READ_PIXEL_24() \
    brightness = *data++; \
    *out++ = 0x80000000 | (clamp[brightness + blue] << 16) | (clamp[brightness - green] << 8) | clamp[brightness + red]

/* Four luma bytes, then U and V as signed bytes. Red is Y + 2V, green is Y - U/2 - V and blue is Y + 2U. */
#define READ_CODE_24() \
    red = (s8)data[5]; \
    red += red; \
    green = (s8)data[4]; \
    blue = green + green; \
    green = (green + red) >> 1; \
    READ_PIXEL_24(); \
    READ_PIXEL_24(); \
    READ_PIXEL_24(); \
    READ_PIXEL_24(); \
    data += 2

void film_read_codebook_24(u8 *data, s32 *out, s32 **next) {
    s32 *clamp = clamp_within_24;
    s32 mask;
    s32 mask_bits;
    s32 blue;
    s32 green;
    s32 red;
    s32 brightness;
    u8 *end;
    s32 size;

    size = CHUNK_SIZE(data);
    end = data + size - 6;
    if (*data == CHUNK_FINE_CODEBOOK || *data == CHUNK_COARSE_CODEBOOK) {
        data += 4;
        while (data <= end) {
            READ_CODE_24();
        }
    } else {
        end = data + size;
        data += 4;
        mask_bits = 0;
        while (data <= end) {
            if (mask_bits == 0) {
                READ_MASK();
            }
            if (mask < 0) {
                READ_CODE_24();
            } else
                out += 4;
            mask <<= 1;
            mask_bits--;
        }
    }
    *next = out;
}

/* Clears the opaque bit of every color whose summed distance to the transparent color is within the limit. */
void film_mask_colors_24(u32 transparent_color, u32 limit, void *start, void *end) {
    s32 blue = (transparent_color >> 16) & 0xFF;
    s32 green = (transparent_color >> 8) & 0xFF;
    s32 red = transparent_color & 0xFF;
    s32 *p = start;
    s32 *last = end;

    while (p < last) {
        s32 color = *p;

        if (ABS(blue - ((color >> 16) & 0xFF)) + ABS(green - ((color >> 8) & 0xFF)) + ABS(red - (color & 0xFF))
            <= (s32)limit)
            *p = color & 0x7FFFFFFF;
        p++;
    }
}

/* Here a transparent color becomes 0. transparent_color has 8 bits per component at either depth. */
void film_mask_colors_15(u32 transparent_color, u32 limit, void *start, void *end) {
    s32 blue = (transparent_color >> 19) & 0x1F;
    s32 green = (transparent_color >> 11) & 0x1F;
    s32 red = (transparent_color >> 3) & 0x1F;
    s16 *p = start;
    s16 *last = end;

    while (p < last) {
        s32 color = *p;

        if (ABS(blue - ((color >> 10) & 0x1F)) + ABS(green - ((color >> 5) & 0x1F)) + ABS(red - (color & 0x1F))
            <= (s32)limit)
            *p = 0;
        p++;
    }
}

#define DRAW_FINE_CODE(UPPER, LOWER) \
    pixels = fine_codes[*data++]; \
    *UPPER++ = *pixels++; \
    *UPPER++ = *pixels++; \
    *LOWER++ = *pixels++; \
    *LOWER++ = *pixels

#define DRAW_FINE_BLOCK() \
    DRAW_FINE_CODE(line1, line2); \
    DRAW_FINE_CODE(line1, line2); \
    DRAW_FINE_CODE(line3, line4); \
    DRAW_FINE_CODE(line3, line4)

/* The original relies on undefined behavior. GCC 2.6.3 increments the pointers after all four stores, so the left pixel
   of each pair is written twice and the right one not at all. */
#define DRAW_LARGE_PIXEL(UPPER, LOWER, PIXEL) *LOWER++ = *LOWER++ = *UPPER++ = *UPPER++ = PIXEL

#define DRAW_COARSE_BLOCK() \
    pixels = coarse_codes[*data++]; \
    DRAW_LARGE_PIXEL(line1, line2, *pixels++); \
    DRAW_LARGE_PIXEL(line1, line2, *pixels++); \
    DRAW_LARGE_PIXEL(line3, line4, *pixels++); \
    DRAW_LARGE_PIXEL(line3, line4, *pixels)

/* Without masks every block is coarse. */
void film_draw_key_strip_24(s32 *to, s32 pitch, u32 width, u32 height, s8 *data, s32 **fine_codes, s32 **coarse_codes,
                            s32 has_masks) {
    s32 *pixels;
    s32 *line1;
    s32 *line2;
    s32 *line3;
    s32 *line4;
    s32 skip;
    s32 mask;
    s32 mask_bits;
    u32 x;

    line1 = to;
    line2 = (s32 *)((u8 *)line1 + pitch);
    line3 = (s32 *)((u8 *)line2 + pitch);
    line4 = (s32 *)((u8 *)line3 + pitch);
    skip = pitch - width; /* in longs, so this is four lines minus the width */
    height >>= 2;
    width >>= 2;
    if (has_masks)
        mask_bits = 0;
    else {
        mask_bits = 0x7FFFFFFF;
        mask = 0;
    }
    for (; height; height--) {
        for (x = width; x; x--) {
            if (mask_bits == 0) {
                READ_MASK();
            }
            if (mask < 0) {
                DRAW_FINE_BLOCK();
            } else {
                DRAW_COARSE_BLOCK();
            }
            mask <<= 1;
            mask_bits--;
        }
        line1 += skip;
        line2 += skip;
        line3 += skip;
        line4 += skip;
    }
}

/* One mask bit says whether the block changes. If it does, the next bit selects fine or coarse. */
void film_draw_change_strip_24(s32 *to, s32 pitch, u32 width, u32 height, s8 *data, s32 **fine_codes,
                               s32 **coarse_codes) {
    s32 *pixels;
    s32 *line1;
    s32 *line2;
    s32 *line3;
    s32 *line4;
    s32 skip;
    s32 mask;
    s32 mask_bits;
    u32 x;

    line1 = to;
    line2 = (s32 *)((u8 *)line1 + pitch);
    line3 = (s32 *)((u8 *)line2 + pitch);
    line4 = (s32 *)((u8 *)line3 + pitch);
    skip = pitch - width; /* in longs, so this is four lines minus the width */
    height >>= 2;
    width >>= 2;
    mask_bits = 0;
    for (; height; height--) {
        for (x = width; x; x--) {
            if (mask_bits == 0) {
                READ_MASK();
            }
            if (mask < 0) {
                mask_bits--;
                mask <<= 1;
                if (mask_bits == 0) {
                    READ_MASK();
                }
                if (mask < 0) {
                    DRAW_FINE_BLOCK();
                } else {
                    DRAW_COARSE_BLOCK();
                }
            } else {
                line1 += 4;
                line2 += 4;
                line3 += 4;
                line4 += 4;
            }
            mask <<= 1;
            mask_bits--;
        }
        line1 += skip;
        line2 += skip;
        line3 += skip;
        line4 += skip;
    }
}

/* The first strip has codebooks of its own, and all later strips share a second pair. tables has the lookup tables for
   these four, fine before coarse. x * 2 is only right for 16-bit pixels. */
s32 film_decode_cinepak(u8 *data, s32 target, s32 pitch, u8 *colors, s32 unused, s32 depth, s32 ***tables,
                        u32 transparent_color, s32 transparency_limit) {
    s32 *next;
    s32 ***code_tables = tables; /* the three copies affect code generation */
    u32 mask_color = transparent_color;
    s32 mask_limit = transparency_limit;
    u8 *end;
    u8 *strip_end;
    u8 *coarse_codebook;
    u32 codebook_bytes;
    u32 strip_bytes;
    u16 strips;
    u16 i;
    u8 flags;
    void (*read_codebook)();
    void (*draw_key_strip)();
    void (*draw_change_strip)();
    void (*mask_colors)();
    s32 **coarse_codes;
    s32 **fine_codes;
    u8 *fine_codebook;
    s32 to = 0;
    s32 x;
    s32 y;
    s32 width;
    s32 height;

    if (target == 0)
        return 0;
    flags = *data;
    if (flags > 1)
        return FILM_ERROR_BAD_FRAME;
    if (depth == 24) {
        codebook_bytes = 256 * 4 * sizeof(s32);
        strip_bytes = 2 * 256 * 4 * sizeof(s32);
        read_codebook = film_read_codebook_24;
        mask_colors = film_mask_colors_24;
        draw_key_strip = film_draw_key_strip_24;
        draw_change_strip = film_draw_change_strip_24;
    } else {
        codebook_bytes = 256 * 4 * sizeof(s16);
        strip_bytes = 2 * 256 * 4 * sizeof(s16);
        read_codebook = film_read_codebook_15;
        mask_colors = film_mask_colors_15;
        draw_key_strip = film_draw_key_strip_15;
        draw_change_strip = film_draw_change_strip_15;
    }
    end = data + CHUNK_SIZE(data);
    strips = *(s16 *)(data + 8);
    data += 12;
    for (i = 0; i < strips; i++) {
        while (*data < CHUNK_KEY_STRIP || *data > CHUNK_CHANGE_STRIP) {
            data += CHUNK_SIZE_SPLIT(data);
            if (data >= end)
                return FILM_ERROR_BAD_STRIP;
        }
        x = *(s16 *)(data + 6);
        y = *(s16 *)(data + 4);
        width = *(s16 *)(data + 10) - x;
        height = *(s16 *)(data + 8) - y;
        if (to == 0) {
            to = target + y * pitch + x * 2;
            fine_codebook = colors;
            fine_codes = code_tables[0];
            coarse_codes = code_tables[1];
        } else {
            /* Assumes that the strip above has the same height. */
            to += height * pitch;
            /* With bit 0 of the flags clear the strip starts from the codebooks of the first strip, otherwise from what
               the previous strip left. */
            if (flags == 0)
                memcpy(colors + strip_bytes, colors, strip_bytes);
            fine_codebook = colors + strip_bytes;
            fine_codes = code_tables[2];
            coarse_codes = code_tables[3];
        }
        coarse_codebook = fine_codebook + codebook_bytes;
        strip_end = data + CHUNK_SIZE(data);
        data += 12;
        while (data < strip_end) {
            switch (*data) {
            case CHUNK_FINE_CODEBOOK:
            case CHUNK_FINE_CODEBOOK_CHANGES:
                read_codebook(data, fine_codebook, &next);
                if (mask_color & 0x80000000)
                    mask_colors(mask_color, mask_limit, fine_codebook, next);
                break;
            case CHUNK_COARSE_CODEBOOK:
            case CHUNK_COARSE_CODEBOOK_CHANGES:
                read_codebook(data, coarse_codebook, &next);
                if (mask_color & 0x80000000)
                    mask_colors(mask_color, mask_limit, coarse_codebook, next);
                break;
            case CHUNK_KEY_BLOCKS:
                draw_key_strip(to, pitch, width, height, data + 4, fine_codes, coarse_codes, 1);
                break;
            case CHUNK_COARSE_BLOCKS:
                draw_key_strip(to, pitch, width, height, data + 4, fine_codes, coarse_codes, 0);
                break;
            case CHUNK_CHANGED_BLOCKS:
                draw_change_strip(to, pitch, width, height, data + 4, fine_codes, coarse_codes);
                break;
            }
            data += CHUNK_SIZE(data);
        }
    }
    return 0;
}
