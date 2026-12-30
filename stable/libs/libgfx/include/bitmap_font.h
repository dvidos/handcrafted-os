#pragma once
#include <stdint.h>
#include <stddef.h>
#include "size.h"


typedef struct {
    uint32_t offset;    // Byte offset into font->pixels
    uint8_t  width;     // Bitmap width in pixels
    uint8_t  height;    // Bitmap height in pixels
    int8_t   bearing_x; // Horizontal offset from pen X to left edge
    int8_t   bearing_y; // Vertical offset from baseline to top edge
    uint8_t  advance;   // Horizontal pen increment to next glyph
} GBitmapGlyph;

typedef struct {
    uint8_t             nominal_px;  // e.g. 9, 12, 16
    uint8_t             bpp;         // 1 for packed 1-bit, 8 for 8-bit alpha
    int8_t              ascent;
    int8_t              descent;
    uint8_t             line_height;
    uint32_t            first_cp;    // e.g. 32 (' ')
    uint32_t            glyph_count; // e.g. 96
    const GBitmapGlyph *glyphs;
    const uint8_t      *pixels;
} GBitmapFont;


void gfx_bitmap_font_measure_string(const GBitmapFont *font, const char *text, Size *out_size);
const GBitmapGlyph *gfx_bitmap_font_find_glyph(const GBitmapFont *font, char c);
