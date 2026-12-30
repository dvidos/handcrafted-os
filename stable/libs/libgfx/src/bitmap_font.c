#include "../include/bitmap_font.h"

void gfx_bitmap_font_measure_string(const GBitmapFont *font, const char *text, Size *out_size) {
    if (font == NULL || text == NULL || out_size == NULL)
        return;
    *out_size = size_zero();

    int x = 0;
    int max_width = 0;
    int lines = 1;

    const unsigned char *p;
    for (p = (const unsigned char *)text; *p; p++) {
        uint8_t c = *p;
        if (c == '\n') {
            if (x > max_width)
                max_width = x;
            x = 0;
            lines++;
            continue;
        }
        if (c == '\r') {
            continue;
        }

        const GBitmapGlyph *g = gfx_bitmap_font_find_glyph(font, c);
        if (g) 
            x += (int)g->advance;
    }
    if (x > max_width)
        max_width = x;

    *out_size = size_of(max_width, lines * (int)font->line_height);
}

const GBitmapGlyph *gfx_bitmap_font_find_glyph(const GBitmapFont *font, char c) {
    if (!font || font->glyph_count == 0)
        return NULL;
    
    if ((unsigned char)c < font->first_cp)
        return NULL;
    
    uint32_t idx = (unsigned char)c - font->first_cp;
    if (idx >= font->glyph_count)
        return NULL;
    
    return &font->glyphs[idx];
}

