#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "prepared_font.h"
#include "functions.h"


typedef struct BdfGlyphTmp {
    int encoding;
    int dwidth_x;
    int bbx_w;
    int bbx_h;
    int bbx_x;
    int bbx_y;
    uint8_t *rows;    // packed 1-bpp rows, row_stride bytes each
    size_t row_stride;
    int has_bitmap;
} BdfGlyphTmp;

typedef struct {
    BdfGlyphTmp *glyphs;
    size_t count;
    size_t cap;
    int in_glyph;
    int in_bitmap;
    size_t bitmap_row;
    int has_ascent;
    int has_descent;
    long ascent;
    long descent;
    int bound_h;
    int bound_y;
    int done;
} BdfParseState;


static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static int clamp_i8(long v) {
    if (v < -128) return -128;
    if (v > 127) return 127;
    return (int)v;
}

static void free_parse_state(BdfParseState *parser) {
    if (!parser->glyphs) return;
    for (size_t i = 0; i < parser->count; i++) {
        free(parser->glyphs[i].rows);
    }
    free(parser->glyphs);
    parser->glyphs = NULL;
    parser->count = 0;
    parser->cap = 0;
}

static int get_line(const unsigned char *file_text, size_t size, size_t *pos, const char **out_line, size_t *out_len) {
    if (*pos >= size) return 0;

    size_t nl = *pos;
    while (nl < size && file_text[nl] != '\n') nl++;

    const char *line = (const char *)(file_text + *pos);
    size_t len = nl - *pos;
    *pos = (nl < size) ? nl + 1 : size;

    while (len > 0 && isspace((unsigned char)*line)) {
        line++;
        len--;
    }
    while (len > 0 && (line[len - 1] == '\r' || isspace((unsigned char)line[len - 1]))) {
        len--;
    }

    *out_line = line;
    *out_len = len;
    return 1;
}

static int match_kw(const char *line, size_t len, const char *kw) {
    size_t klen = strlen(kw);
    if (len < klen || memcmp(line, kw, klen) != 0) return 0;
    return len == klen || isspace((unsigned char)line[klen]);
}

static int parse_hex_row(const char *line, size_t len, uint8_t *dst, size_t dst_bytes) {
    memset(dst, 0, dst_bytes);
    size_t byte_idx = 0;

    for (size_t i = 0; i + 1 < len && byte_idx < dst_bytes; i += 2) {
        int hi = hex_nibble(line[i]);
        int lo = hex_nibble(line[i + 1]);
        if (hi < 0 || lo < 0) return -1;
        dst[byte_idx++] = (uint8_t)((hi << 4) | lo);
    }
    if ((len & 1u) && byte_idx < dst_bytes) {
        int hi = hex_nibble(line[len - 1]);
        if (hi < 0) return -1;
        dst[byte_idx++] = (uint8_t)(hi << 4);
    }
    return 0;
}

static int push_glyph(BdfParseState *st) {
    if (st->count == st->cap) {
        size_t new_cap = st->cap ? st->cap * 2 : 256;
        BdfGlyphTmp *grown = realloc(st->glyphs, new_cap * sizeof(*grown));
        if (!grown) return -1;
        st->glyphs = grown;
        st->cap = new_cap;
    }
    memset(&st->glyphs[st->count], 0, sizeof(st->glyphs[st->count]));
    st->glyphs[st->count].encoding = -1;
    st->count++;
    st->in_glyph = 1;
    st->in_bitmap = 0;
    st->bitmap_row = 0;
    return 0;
}

static int parse_bbx(BdfGlyphTmp *g, const char *args) {
    if (sscanf(args, "%d %d %d %d", &g->bbx_w, &g->bbx_h, &g->bbx_x, &g->bbx_y) != 4) {
        return -1;
    }
    if (g->bbx_w < 0 || g->bbx_w > 255 || g->bbx_h < 0 || g->bbx_h > 255) {
        return -1;
    }
    g->row_stride = (size_t)((g->bbx_w + 7) / 8);
    if (g->bbx_h > 0 && g->row_stride > 0) {
        g->rows = calloc((size_t)g->bbx_h * g->row_stride, 1);
        if (!g->rows) return -1;
    }
    return 0;
}

static int handle_bitmap_line(BdfParseState *st, const char *line, size_t len) {
    if (match_kw(line, len, "ENDCHAR")) {
        st->in_bitmap = 0;
        st->in_glyph = 0;
        return 0;
    }
    BdfGlyphTmp *g = &st->glyphs[st->count - 1];
    if (st->bitmap_row < (size_t)g->bbx_h && g->rows) {
        if (parse_hex_row(line, len, g->rows + st->bitmap_row * g->row_stride,
                          g->row_stride) != 0) {
            return -1;
        }
        st->bitmap_row++;
    }
    return 0;
}

static int handle_line(BdfParseState *st, const char *line, size_t len) {
    if (st->in_bitmap) return handle_bitmap_line(st, line, len);

    char scratch[256];
    size_t copy_len = len < sizeof(scratch) - 1 ? len : sizeof(scratch) - 1;
    memcpy(scratch, line, copy_len);
    scratch[copy_len] = '\0';

    if (match_kw(line, len, "FONTBOUNDINGBOX")) {
        int bw = 0, bx = 0;
        return sscanf(scratch + 15, "%d %d %d %d", &bw, &st->bound_h, &bx, &st->bound_y) == 4
                   ? 0 : -1;
    }
    if (match_kw(line, len, "FONT_ASCENT")) {
        if (sscanf(scratch + 11, "%ld", &st->ascent) == 1) st->has_ascent = 1;
        return 0;
    }
    if (match_kw(line, len, "FONT_DESCENT")) {
        if (sscanf(scratch + 12, "%ld", &st->descent) == 1) st->has_descent = 1;
        return 0;
    }
    if (match_kw(line, len, "STARTCHAR")) return push_glyph(st);

    if (st->in_glyph && st->count > 0) {
        BdfGlyphTmp *g = &st->glyphs[st->count - 1];
        if (match_kw(line, len, "ENCODING")) {
            sscanf(scratch + 8, "%d", &g->encoding);
            return 0;
        }
        if (match_kw(line, len, "DWIDTH")) {
            int dy = 0;
            sscanf(scratch + 6, "%d %d", &g->dwidth_x, &dy);
            return 0;
        }
        if (match_kw(line, len, "BBX")) return parse_bbx(g, scratch + 3);
        if (match_kw(line, len, "BITMAP")) {
            g->has_bitmap = 1;
            st->in_bitmap = 1;
            st->bitmap_row = 0;
            return 0;
        }
    }

    if (match_kw(line, len, "ENDCHAR")) {
        st->in_glyph = 0;
        st->in_bitmap = 0;
    } else if (match_kw(line, len, "ENDFONT")) {
        st->done = 1;
    }
    return 0;
}

static PreparedFont *build_prepared_font(const BdfParseState *st, const char *var_name, uint8_t nominal_px) {
    const uint32_t min_cp = 32;
    const uint32_t glyph_count = 96;
    const uint32_t max_cp = min_cp + glyph_count - 1;

    PreparedFont *pf = create_prepared_font(var_name, nominal_px, 1, min_cp, glyph_count);
    if (!pf) return NULL;

    long ascent = st->has_ascent ? st->ascent : (st->bound_h + st->bound_y);
    long descent = st->has_descent ? st->descent : (-st->bound_y);
    pf->ascent = (int8_t)clamp_i8(ascent);
    pf->descent = (int8_t)clamp_i8(descent);
    pf->line_height = (uint8_t)((pf->ascent > 0 ? pf->ascent : 0) +
                                (pf->descent > 0 ? pf->descent : 0));

    for (size_t i = 0; i < st->count; i++) {
        const BdfGlyphTmp *g = &st->glyphs[i];
        if (g->encoding < (int)min_cp || g->encoding > (int)max_cp) continue;
        if (g->dwidth_x < 0 || g->dwidth_x > 255 || pf->pixels_len > UINT32_MAX) {
            prepared_font_destroy(pf);
            return NULL;
        }

        GBitmapGlyph *out = &pf->glyphs[(uint32_t)g->encoding - min_cp];
        out->offset = (uint32_t)pf->pixels_len;
        out->width = (uint8_t)g->bbx_w;
        out->height = (uint8_t)g->bbx_h;
        out->bearing_x = (int8_t)clamp_i8(g->bbx_x);
        out->bearing_y = (int8_t)clamp_i8((long)g->bbx_y + (long)g->bbx_h);
        out->advance = (uint8_t)g->dwidth_x;

        size_t nbytes = (size_t)g->bbx_h * g->row_stride;
        if (nbytes > 0 && g->rows && prepared_font_append_pixels(pf, g->rows, nbytes) != 0) {
            prepared_font_destroy(pf);
            return NULL;
        }
    }
    return pf;
}

int import_bdf(const char *bdf_file, const char *var_name, uint8_t nominal_px, PreparedFont **pf_ptr) {
    if (!bdf_file || !pf_ptr) return -1;
    *pf_ptr = NULL;

    size_t buf_size = 0;
    unsigned char *file_text = read_file(bdf_file, &buf_size);
    if (!file_text || buf_size == 0) return -1;

    BdfParseState parser = {0};
    size_t pos = 0;
    const char *line = NULL;
    size_t len = 0;
    while (!parser.done && get_line(file_text, buf_size, &pos, &line, &len)) {
        if (handle_line(&parser, line, len) != 0)
            return -1;
    }

    free(file_text);

    *pf_ptr = build_prepared_font(&parser, var_name, nominal_px);
    if (!*pf_ptr) return -1;

    free_parse_state(&parser);
    return 0;
}