#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "prepared_font.h"


typedef struct {
    int rows;
    int cols;
    int baseline_y;
    int line_height;
    int cell_w;
    char *cells;
    char *guides;
} PreviewCanvas;


static const GBitmapGlyph *preview_find_glyph(const PreparedFont *pf, uint32_t cp) {
    int slot = (int)cp - (int)pf->first_cp;
    if (slot < 0 || (size_t)slot >= pf->glyph_count)
        return NULL;

    return &pf->glyphs[slot];
}

static char preview_shade_1bpp(const PreparedFont *pf, const GBitmapGlyph *g, int x, int y) {
    size_t stride = (size_t)((g->width + 7) / 8);
    uint8_t byte = pf->pixels[g->offset + (size_t)y * stride + (size_t)(x >> 3)];
    return ((byte >> (7 - (x & 7))) & 1) ? '#' : ' ';
}

static char preview_shade_8bpp(const PreparedFont *pf, const GBitmapGlyph *g, int x, int y) {
    uint8_t v = pf->pixels[g->offset + (size_t)y * (size_t)g->width + (size_t)x];
    if (v >= 192) return '#';
    if (v >= 96)  return '+';
    if (v >= 32)  return '.';
    return ' ';
}

static char preview_sample_cell(const PreparedFont *pf, const GBitmapGlyph *g, int x, int y) {
    if (pf->bpp == 1) return preview_shade_1bpp(pf, g, x, y);
    return preview_shade_8bpp(pf, g, x, y);
}

static int preview_count_rows(const char *text) {
    int rows = 1;
    for (const char *p = text; *p; p++) {
        if (*p == '\n' || (p[0] == '\\' && p[1] == 'n')) {
            rows++;
            if (p[0] == '\\') p++;
        }
    }
    return rows;
}

static int preview_measure_width(const PreparedFont *pf, const char *text, int fallback_adv) {
    int pen_x = 0;
    int max_x = 1;

    for (const char *p = text; *p; p++) {
        if (*p == '\n' || (p[0] == '\\' && p[1] == 'n')) {
            pen_x = 0;
            if (p[0] == '\\') p++;
            continue;
        }
        const GBitmapGlyph *g = preview_find_glyph(pf, (uint32_t)(unsigned char)*p);
        int adv = g ? g->advance : fallback_adv;
        if (pen_x + adv > max_x) max_x = pen_x + adv;
        pen_x += adv;
    }
    return max_x;
}

static PreviewCanvas preview_canvas_create(const PreparedFont *pf, const char *text, bool wide) {
    int ascent = pf->ascent > 0 ? pf->ascent : 12;
    int descent = pf->descent > 0 ? pf->descent : 4;
    int line_h = pf->line_height > 0 ? pf->line_height : (ascent + descent);
    int rows = preview_count_rows(text);
    int cols = preview_measure_width(pf, text, ascent / 2);

    size_t total = (size_t)rows * (size_t)line_h * (size_t)cols;
    char *cells = malloc(total);
    char *guides = malloc((size_t)rows * (size_t)cols);
    memset(cells, ' ', total);
    memset(guides, ' ', (size_t)rows * (size_t)cols);

    return (PreviewCanvas){
        .rows = rows,
        .cols = cols,
        .baseline_y = ascent,
        .line_height = line_h,
        .cell_w = wide ? 2 : 1,
        .cells = cells,
        .guides = guides,
    };
}

static void preview_blit_glyph(
    const PreparedFont *pf,
    const GBitmapGlyph *g,
    PreviewCanvas *c,
    int row,
    int pen_x
) {
    int base_y = row * c->line_height + c->baseline_y;
    int gx = pen_x + g->bearing_x;
    int gy = base_y - g->bearing_y;
    int total_h = c->rows * c->line_height;

    if (pen_x >= 0 && pen_x < c->cols) {
        c->guides[(size_t)row * (size_t)c->cols + (size_t)pen_x] = '|';
    }

    for (int y = 0; y < g->height; y++) {
        int dy = gy + y;
        if (dy < 0 || dy >= total_h) continue;
        for (int x = 0; x < g->width; x++) {
            int dx = gx + x;
            if (dx < 0 || dx >= c->cols) continue;
            char ch = preview_sample_cell(pf, g, x, y);
            if (ch != ' ') {
                c->cells[(size_t)dy * (size_t)c->cols + (size_t)dx] = ch;
            }
        }
    }
}

static void preview_print_repeated(char ch, int count) {
    for (int i = 0; i < count; i++) putchar(ch);
}

static void preview_print_row(const PreviewCanvas *c, int row) {
    for (int y = 0; y < c->line_height; y++) {
        int dy = row * c->line_height + y;
        putchar(y == c->baseline_y ? '-' : ' ');
        putchar(' ');
        const char *line = &c->cells[(size_t)dy * (size_t)c->cols];
        for (int x = 0; x < c->cols; x++) {
            preview_print_repeated(line[x], c->cell_w);
        }
        putchar('\n');
    }

    putchar(' ');
    putchar(' ');
    const char *guide = &c->guides[(size_t)row * (size_t)c->cols];
    for (int x = 0; x < c->cols; x++) {
        preview_print_repeated(guide[x], c->cell_w);
    }
    putchar('\n');
}

void prepared_font_preview(const PreparedFont *pf, const char *text, bool wide) {
    if (!pf || !text) return;

    PreviewCanvas c = preview_canvas_create(pf, text, wide);
    int fallback_adv = c.baseline_y / 2;
    int row = 0;
    int pen_x = 0;

    for (const char *p = text; *p; p++) {
        if (*p == '\n' || (p[0] == '\\' && p[1] == 'n')) {
            row++;
            pen_x = 0;
            if (*p == '\\') p++;
            continue;
        }
        const GBitmapGlyph *g = preview_find_glyph(pf, (uint32_t)(unsigned char)*p);
        if (!g) {
            pen_x += fallback_adv;
            continue;
        }
        preview_blit_glyph(pf, g, &c, row, pen_x);
        pen_x += g->advance;
    }

    for (int r = 0; r < c.rows; r++) {
        preview_print_row(&c, r);
    }
}