#include "prepared_font.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>



PreparedFont *create_prepared_font(const char *name, uint8_t nominal_px, uint8_t bpp, uint32_t first_char, uint32_t num_glyphs) {

    PreparedFont *pf = malloc(sizeof(PreparedFont));
    if (pf == NULL) return NULL;
    memset(pf, 0, sizeof(PreparedFont));

    pf->var_name = name;
    pf->nominal_px = nominal_px;
    pf->bpp = bpp;

    pf->pixels_capacity = 1024;
    pf->pixels_len = 0;
    pf->pixels = malloc(pf->pixels_capacity);
    if (pf->pixels == NULL)
        return NULL;
    
    pf->first_cp = first_char;
    pf->glyph_count = num_glyphs;
    pf->glyphs = malloc(pf->glyph_count * sizeof(GBitmapGlyph));
    if (pf->glyphs == NULL)
        return NULL;
    
    return pf;
}

int prepared_font_destroy(PreparedFont *pf) {
    if (pf == NULL) return 0;
    if (pf->pixels) free(pf->pixels);
    if (pf->glyphs) free(pf->glyphs);
    free(pf);
    return 0;
}

int prepared_font_append_pixels(PreparedFont *pf, uint8_t *bytes, size_t num_bytes) {

    if (pf->pixels_len + num_bytes > pf->pixels_capacity) {
        while (pf->pixels_len + num_bytes > pf->pixels_capacity)
            pf->pixels_capacity *= 2;
        
        uint8_t *grown = realloc(pf->pixels, pf->pixels_capacity);
        if (!grown) return -1;
        pf->pixels = grown;
    }

    memcpy(pf->pixels + pf->pixels_len, bytes, num_bytes);
    pf->pixels_len += num_bytes;

    return 0;
}


int prepared_font_export_c_header(PreparedFont *pf, FILE *f) {
    fprintf(f, "extern const GBitmapFont %s_%d;\n", pf->var_name, pf->nominal_px);
    return 0;
}

int prepared_font_export_c_source(PreparedFont *pf, FILE *f) {

    fprintf(f, "static const uint8_t %s_%d_pixels[] = {\n", pf->var_name, pf->nominal_px);
    for (size_t i = 0; i < pf->pixels_len; i++) {
        if (i % 12u == 0u) fprintf(f, "    ");
        fprintf(f, "0x%02XU%s", pf->pixels[i], (i + 1u < pf->pixels_len) ? ", " : "");
        if ((i + 1u) % 12u == 0u || i + 1u == pf->pixels_len) fprintf(f, "\n");
    }
    if (pf->pixels_len == 0) fprintf(f, "    0x00U\n");
    fprintf(f, "};\n");
    fprintf(f, "\n");

    fprintf(f, "static const GBitmapGlyph %s_%d_glyphs[%u] = {\n", pf->var_name, pf->nominal_px, pf->glyph_count);
    for (uint32_t i = 0; i < pf->glyph_count; i++) {
        GBitmapGlyph g = pf->glyphs[i];
        fprintf(f, "    { %uU, %uU, %uU, %d, %d, %uU }%s /* U+%04X */\n",
               g.offset, g.width, g.height, g.bearing_x, g.bearing_y, g.advance,
               (i + 1u < pf->glyph_count) ? "," : "", pf->first_cp + i);
    }
    fprintf(f, "};\n");
    fprintf(f, "\n");

    fprintf(f, "const GBitmapFont %s_%d = {\n", pf->var_name, pf->nominal_px);
    fprintf(f, "    .nominal_px  = %dU,\n", pf->nominal_px);
    fprintf(f, "    .bpp         = %uU,\n", pf->bpp);
    fprintf(f, "    .ascent      = %d,\n", pf->ascent);
    fprintf(f, "    .descent     = %d,\n", pf->descent);
    fprintf(f, "    .line_height = %dU,\n", pf->line_height);
    fprintf(f, "    .first_cp    = %uU,\n", pf->first_cp);
    fprintf(f, "    .glyph_count = %uU,\n", pf->glyph_count);
    fprintf(f, "    .glyphs      = %s_%d_glyphs,\n", pf->var_name, pf->nominal_px);
    fprintf(f, "    .pixels      = %s_%d_pixels\n", pf->var_name, pf->nominal_px);
    fprintf(f, "};\n");
    fprintf(f, "\n");

    return 0;
}

// ---------------------------------------------------------------------------------

