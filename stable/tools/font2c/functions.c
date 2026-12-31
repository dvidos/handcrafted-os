#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "functions.h"
#include "stb_truetype.h"

// ---------------------------------------------------------------------------------------

static int parse_sizes(const char *s, Options *opts) {
    char buf[256];
    if (strlen(s) >= sizeof(buf)) return -1;
    strcpy(buf, s);

    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        if (opts->size_count >= MAX_SIZES) return -1;
        int px = atoi(tok);
        if (px <= 0) return -1;
        opts->sizes[opts->size_count++] = px;
    }
    return opts->size_count > 0 ? 0 : -1;
}

static const char *str_argument(int argc, char **argv, int *i) {
    if (*i + 1 >= argc) return NULL;
    return argv[++(*i)];
}

static int int_argument(int argc, char **argv, int *i) {
    if (*i + 1 >= argc) return 0;
    return atoi(argv[++(*i)]);
}

int parse_options(int argc, char **argv, Options *opts) {
    memset(opts, 0, sizeof(*opts));

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if      (strcmp(a, "--font")      == 0) opts->font_file = str_argument(argc, argv, &i);
        else if (strcmp(a, "--sizes")     == 0) {
            const char *v = str_argument(argc, argv, &i);
            if (!v || parse_sizes(v, opts) != 0) return -1;
        }
        else if (strcmp(a, "--bpp")       == 0) opts->bpp = int_argument(argc, argv, &i);
        else if (strcmp(a, "--symbol")    == 0) opts->symbol = str_argument(argc, argv, &i);
        else if (strcmp(a, "--out")       == 0) opts->out = str_argument(argc, argv, &i);
        else if (strcmp(a, "--header")    == 0) opts->header = str_argument(argc, argv, &i);
        else if (strcmp(a, "--include-c") == 0) opts->include_c = str_argument(argc, argv, &i);
        else if (strcmp(a, "--include-h") == 0) opts->include_h = str_argument(argc, argv, &i);
        else
            return -1;
    }

    return (opts->font_file && opts->symbol && opts->size_count > 0 && opts->out && opts->header) ? 0 : -1;
}

void options_help(const char *argv0) {
    fprintf(stderr, "Usage: %s [options]\n", argv0);
    fprintf(stderr, "    --font <font.ttf|.otf>     file to import fonts from\n");
    fprintf(stderr, "    --symbol <symbol>          variable name in generated code\n");
    fprintf(stderr, "    --sizes <9,10,12>          nominal sizes to import and generate for\n");
    fprintf(stderr, "    --bpp <1 or 8>             set exported bitmap depth\n");
    fprintf(stderr, "    --out <source file>        C file to create\n");
    fprintf(stderr, "    --header <header file>     H file to create\n");
    fprintf(stderr, "\n");
}

// ---------------------------------------------------------------------------------------

unsigned char *read_file(const char *path, size_t *out_size) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long len = ftell(fp);
    if (len <= 0) { fclose(fp); return NULL; }
    rewind(fp);

    unsigned char *buf = malloc((size_t)len);
    if (!buf) { fclose(fp); return NULL; }
    size_t n = fread(buf, 1, (size_t)len, fp);
    fclose(fp);
    if (n != (size_t)len) { free(buf); return NULL; }
    *out_size = (size_t)len;
    return buf;
}

// ------------------------------------------------------------------------------------

static uint8_t clamp_u8_from_int(int v)      { if (v <    0) return    0; if (v > 255) return 255; return (uint8_t)v; }
static int8_t  clamp_i8_from_int(int v)      { if (v < -128) return -128; if (v > 127) return 127; return (int8_t)v; }
static uint8_t clamp_u8_from_u32(uint32_t v) { return (v > 255u) ? 255u : (uint8_t)v; }

struct font_work_data {
    const stbtt_fontinfo *info;
    float scale;
    uint8_t bpp;
    uint32_t first_cp;
    size_t pixels_len;
    size_t pixels_capacity;
    uint8_t *pixels;
    GBitmapGlyph *glyphs;
    uint32_t glyph_count;
    int ascent;
    int descent;
    int line_height;
};

static void emit_font_code(FILE *stream, const char *prefix, int px, struct font_work_data *d) {

    fprintf(stream, "static const uint8_t %s_%d_pixels[] = {\n", prefix, px);
    for (size_t i = 0; i < d->pixels_len; i++) {
        if (i % 12u == 0u) fprintf(stream, "    ");
        fprintf(stream, "0x%02XU%s", d->pixels[i], (i + 1u < d->pixels_len) ? ", " : "");
        if ((i + 1u) % 12u == 0u || i + 1u == d->pixels_len) fprintf(stream, "\n");
    }
    if (d->pixels_len == 0) fprintf(stream, "    0x00U\n");
    fprintf(stream, "};\n\n");

    fprintf(stream, "static const GBitmapGlyph %s_%d_glyphs[%u] = {\n", prefix, px, d->glyph_count);
    for (uint32_t i = 0; i < d->glyph_count; i++) {
        GBitmapGlyph g = d->glyphs[i];
        fprintf(stream, "    { %uU, %uU, %uU, %d, %d, %uU }%s /* U+%04X */\n",
               g.offset, g.width, g.height, g.bearing_x, g.bearing_y, g.advance,
               (i + 1u < d->glyph_count) ? "," : "", d->first_cp + i);
    }
    fprintf(stream, "};\n\n");

    fprintf(stream, "const GBitmapFont %s_%d = {\n", prefix, px);
    fprintf(stream, "    .nominal_px  = %dU,\n", px);
    fprintf(stream, "    .bpp         = %uU,\n", d->bpp);
    fprintf(stream, "    .ascent      = %d,\n", d->ascent);
    fprintf(stream, "    .descent     = %d,\n", d->descent);
    fprintf(stream, "    .line_height = %dU,\n", d->line_height);
    fprintf(stream, "    .first_cp    = %uU,\n", d->first_cp);
    fprintf(stream, "    .glyph_count = %uU,\n", d->glyph_count);
    fprintf(stream, "    .glyphs      = %s_%d_glyphs,\n", prefix, px);
    fprintf(stream, "    .pixels      = %s_%d_pixels\n", prefix, px);
    fprintf(stream, "};\n\n");
}

static int ensure_capacity_for(size_t glyph_pixels_len, struct font_work_data *d) {
    if (d->pixels_len + glyph_pixels_len > d->pixels_capacity) {
        while (d->pixels_len + glyph_pixels_len > d->pixels_capacity)
            d->pixels_capacity *= 2u;
        
        uint8_t *grown = realloc(d->pixels, d->pixels_capacity);
        if (!grown) return -1; // we don't care to free(), we'll exit(1) soon
        d->pixels = grown;
    }
    return 0;
}

static int calculate_glyph_info(int i, struct font_work_data *d) {

    uint32_t cp = d->first_cp + i;
    int adv_i = 0, lsb_i = 0;
    stbtt_GetCodepointHMetrics(d->info, (int)cp, &adv_i, &lsb_i);

    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetCodepointBitmapBox(d->info, (int)cp, d->scale, d->scale, &x0, &y0, &x1, &y1);

    int w = x1 - x0;
    int h = y1 - y0;
    if (w < 0) w = 0;
    if (h < 0) h = 0;

    uint8_t *bmp = NULL;
    if (w > 0 && h > 0)
        bmp = stbtt_GetCodepointBitmap(d->info, 0, d->scale, (int)cp, &w, &h, 0, 0);

    size_t glyph_pixels_len = 0;
    if (d->bpp == 1u) {
        size_t row_bytes = ((size_t)w + 7u) / 8u;
        glyph_pixels_len = row_bytes * (size_t)h;
    } else {
        glyph_pixels_len = (size_t)w * (size_t)h;
    }
    ensure_capacity_for(glyph_pixels_len, d);

    d->glyphs[i].offset    = (uint32_t)d->pixels_len;
    d->glyphs[i].width     = clamp_u8_from_u32((uint32_t)w);
    d->glyphs[i].height    = clamp_u8_from_u32((uint32_t)h);
    d->glyphs[i].bearing_x = clamp_i8_from_int(x0);
    d->glyphs[i].bearing_y = clamp_i8_from_int(-y0);
    d->glyphs[i].advance   = clamp_u8_from_int((int)(adv_i * d->scale + 0.5f));

    if (bmp && glyph_pixels_len > 0) {
        if (d->bpp == 1u) {

            size_t row_bytes = ((size_t)w + 7u) / 8u;
            memset(d->pixels + d->pixels_len, 0, glyph_pixels_len);
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    // if (bmp[(size_t)y * (size_t)w + (size_t)x] >= 128u) {
                    if (bmp[(size_t)y * (size_t)w + (size_t)x] >= 64u) { // <------------------------------------------
                        size_t idx = d->pixels_len + (size_t)y * row_bytes + ((size_t)x / 8u);
                        d->pixels[idx] |= (uint8_t)(0x80u >> ((unsigned)x & 7u));
                    }
                }
            }
        } else {
            memcpy(d->pixels + d->pixels_len, bmp, glyph_pixels_len);
        }
        d->pixels_len += glyph_pixels_len;
    }

    stbtt_FreeBitmap(bmp, NULL);
    return 0;
}

int emit_strike_out(const stbtt_fontinfo *info, const char *prefix, int px, uint32_t first_cp, uint32_t glyph_count, FILE *stream) {

    struct font_work_data wd;

    wd.info = info;
    wd.scale = stbtt_ScaleForPixelHeight(info, (float)px);

    int ascent_i = 0, descent_i = 0, line_gap_i = 0;
    stbtt_GetFontVMetrics(info, &ascent_i, &descent_i, &line_gap_i);
    wd.ascent  = (int)(ascent_i * wd.scale + 0.5f);
    wd.descent = (int)(descent_i * wd.scale - 0.5f);
    wd.line_height  = (int)((ascent_i - descent_i + line_gap_i) * wd.scale + 0.5f);
    if (wd.line_height < px) wd.line_height = px;
    wd.bpp = (px <= 9) ? 1u : 8u;
    wd.first_cp = first_cp;
    wd.glyph_count = glyph_count;

    wd.glyphs = calloc(wd.glyph_count, sizeof(GBitmapGlyph));
    wd.pixels_capacity = 4096;
    wd.pixels_len = 0;
    wd.pixels = malloc(wd.pixels_capacity);
    if (!wd.glyphs || !wd.pixels) return -1;


    for (uint32_t i = 0; i < glyph_count; i++) {
        int err = calculate_glyph_info(i, &wd);
        if (err != 0) return -1;
    }

    emit_font_code(stream, prefix, px, &wd);

    return 0;
}

int emit_strike_header(const char *prefix, int px, FILE *stream){
    fprintf(stream, "extern const GBitmapFont %s_%d;\n", prefix, px);
    return 0;
}
