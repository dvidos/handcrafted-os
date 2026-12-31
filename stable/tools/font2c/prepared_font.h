#pragma once
#include <stdio.h>
#include "../../libs/libgfx/include/bitmap_font.h"


// a font that we have imported somehow (manual, bitmap, OTF, TTF, etc) and we can export
typedef struct PreparedFont {
    const char *var_name;
    uint8_t nominal_px;

    uint32_t first_cp;
    uint32_t glyph_count;
    int8_t ascent;
    int8_t descent;

    uint8_t bpp;
    uint8_t line_height;

    GBitmapGlyph *glyphs;
    uint8_t *pixels;
    size_t pixels_len;
    size_t pixels_capacity;

} PreparedFont;


PreparedFont *create_prepared_font(const char *name, uint8_t nominal_px, uint8_t bpp, uint32_t first_char, uint32_t num_glyphs);
int prepared_font_destroy(PreparedFont *pf);
int prepared_font_append_pixels(PreparedFont *pf, uint8_t *bytes, size_t num_bytes);

// could also export to proprietary .font files, for loading
int prepared_font_export_c_header(PreparedFont *pf, FILE *f);
int prepared_font_export_c_source(PreparedFont *pf, FILE *f);

