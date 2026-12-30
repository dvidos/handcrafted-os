/*
 * font2c.c - Build-time CLI utility to rasterize TTF/OTF into GBitmapFont C tables.
 * Build: cc -O2 -std=c99 -Wall -Wextra font2c.c -o font2c -lm
 * Usage: ./font2c input.ttf SymbolPrefix 9 12 16 > font_out.c
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../libs/libgfx/include/bitmap_font.h" // GBitmapGlyph, GBitmapFont

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

typedef struct {
    uint32_t offset;
    uint8_t  width;
    uint8_t  height;
    int8_t   bearing_x;
    int8_t   bearing_y;
    uint8_t  advance;
} GD_Glyph;

typedef struct {
    uint8_t         nominal_px;
    uint8_t         bpp;
    int8_t          ascent;
    int8_t          descent;
    uint8_t         line_height;
    uint32_t        first_cp;
    uint32_t        glyph_count;
    const GD_Glyph *glyphs;
    const uint8_t  *pixels;
} GD_BitmapFont;

static unsigned char *read_file(const char *path, size_t *out_size) {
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

static uint8_t clamp_u8_from_int(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

static int8_t clamp_i8_from_int(int v) {
    if (v < -128) return -128;
    if (v > 127) return 127;
    return (int8_t)v;
}

static uint8_t clamp_u8_from_u32(uint32_t v) {
    return (v > 255u) ? 255u : (uint8_t)v;
}

static int emit_strike(const stbtt_fontinfo *info, const char *prefix, int px,
                       uint32_t first_cp, uint32_t glyph_count) {
    float scale = stbtt_ScaleForPixelHeight(info, (float)px);

    int ascent_i = 0, descent_i = 0, line_gap_i = 0;
    stbtt_GetFontVMetrics(info, &ascent_i, &descent_i, &line_gap_i);
    int ascent  = (int)(ascent_i * scale + 0.5f);
    int descent = (int)(descent_i * scale - 0.5f);
    int line_h  = (int)((ascent_i - descent_i + line_gap_i) * scale + 0.5f);
    if (line_h < px) line_h = px;

    uint8_t bpp = (px <= 9) ? 1u : 8u;

    GD_Glyph *glyphs = calloc(glyph_count, sizeof(GD_Glyph));
    size_t pixel_cap = 4096, pixel_len = 0;
    uint8_t *pixels = malloc(pixel_cap);
    if (!glyphs || !pixels) {
        free(glyphs);
        free(pixels);
        return -1;
    }

    for (uint32_t i = 0; i < glyph_count; i++) {
        uint32_t cp = first_cp + i;
        int adv_i = 0, lsb_i = 0;
        stbtt_GetCodepointHMetrics(info, (int)cp, &adv_i, &lsb_i);

        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetCodepointBitmapBox(info, (int)cp, scale, scale, &x0, &y0, &x1, &y1);

        int w = x1 - x0;
        int h = y1 - y0;
        if (w < 0) w = 0;
        if (h < 0) h = 0;

        uint8_t *bmp = NULL;
        if (w > 0 && h > 0) {
            bmp = stbtt_GetCodepointBitmap(info, 0, scale, (int)cp, &w, &h, 0, 0);
        }

        size_t packed_bytes = 0;
        if (bpp == 1u) {
            size_t row_bytes = ((size_t)w + 7u) / 8u;
            packed_bytes = row_bytes * (size_t)h;
        } else {
            packed_bytes = (size_t)w * (size_t)h;
        }

        if (pixel_len + packed_bytes > pixel_cap) {
            while (pixel_len + packed_bytes > pixel_cap) pixel_cap *= 2u;
            uint8_t *grown = realloc(pixels, pixel_cap);
            if (!grown) {
                stbtt_FreeBitmap(bmp, NULL);
                free(glyphs);
                free(pixels);
                return -1;
            }
            pixels = grown;
        }

        glyphs[i].offset    = (uint32_t)pixel_len;
        glyphs[i].width     = clamp_u8_from_u32((uint32_t)w);
        glyphs[i].height    = clamp_u8_from_u32((uint32_t)h);
        glyphs[i].bearing_x = clamp_i8_from_int(x0);
        glyphs[i].bearing_y = clamp_i8_from_int(-y0);
        glyphs[i].advance   = clamp_u8_from_int((int)(adv_i * scale + 0.5f));

        if (bmp && packed_bytes > 0) {
            if (bpp == 8u) {
                memcpy(pixels + pixel_len, bmp, packed_bytes);
            } else {
                size_t row_bytes = ((size_t)w + 7u) / 8u;
                memset(pixels + pixel_len, 0, packed_bytes);
                for (int y = 0; y < h; y++) {
                    for (int x = 0; x < w; x++) {
                        if (bmp[(size_t)y * (size_t)w + (size_t)x] >= 128u) {
                            size_t idx = pixel_len + (size_t)y * row_bytes + ((size_t)x / 8u);
                            pixels[idx] |= (uint8_t)(0x80u >> ((unsigned)x & 7u));
                        }
                    }
                }
            }
            pixel_len += packed_bytes;
        }

        stbtt_FreeBitmap(bmp, NULL);
    }

    printf("static const uint8_t %s_%d_pixels[] = {\n", prefix, px);
    for (size_t i = 0; i < pixel_len; i++) {
        if (i % 12u == 0u) printf("    ");
        printf("0x%02XU%s", pixels[i], (i + 1u < pixel_len) ? ", " : "");
        if ((i + 1u) % 12u == 0u || i + 1u == pixel_len) printf("\n");
    }
    if (pixel_len == 0) printf("    0x00U\n");
    printf("};\n\n");

    printf("static const GBitmapGlyph %s_%d_glyphs[%u] = {\n", prefix, px, glyph_count);
    for (uint32_t i = 0; i < glyph_count; i++) {
        GD_Glyph g = glyphs[i];
        printf("    { %uU, %uU, %uU, %d, %d, %uU }%s /* U+%04X */\n",
               g.offset, g.width, g.height, g.bearing_x, g.bearing_y, g.advance,
               (i + 1u < glyph_count) ? "," : "", first_cp + i);
    }
    printf("};\n\n");

    printf("const GBitmapFont %s_%d = {\n", prefix, px);
    printf("    .nominal_px  = %dU,\n", px);
    printf("    .bpp         = %uU,\n", bpp);
    printf("    .ascent      = %d,\n", ascent);
    printf("    .descent     = %d,\n", descent);
    printf("    .line_height = %dU,\n", line_h);
    printf("    .first_cp    = %uU,\n", first_cp);
    printf("    .glyph_count = %uU,\n", glyph_count);
    printf("    .glyphs      = %s_%d_glyphs,\n", prefix, px);
    printf("    .pixels      = %s_%d_pixels\n", prefix, px);
    printf("};\n\n");

    free(glyphs);
    free(pixels);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <font.ttf|.otf> <Prefix> <px...>\n", argv[0]);
        return 1;
    }

    size_t ttf_size = 0;
    unsigned char *ttf = read_file(argv[1], &ttf_size);
    if (!ttf) {
        fprintf(stderr, "Failed to read font: %s\n", argv[1]);
        return 1;
    }

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        fprintf(stderr, "stbtt_InitFont failed\n");
        free(ttf);
        return 1;
    }

    const char *prefix = argv[2];
    printf("#include <stdint.h>\n\n");
    printf("/* Generated from %s - verify license notice in adjacent file */\n\n", argv[1]);

    for (int i = 3; i < argc; i++) {
        int px = atoi(argv[i]);
        if (px <= 0 || px > 128) {
            fprintf(stderr, "Invalid pixel height: %s\n", argv[i]);
            free(ttf);
            return 1;
        }
        if (emit_strike(&info, prefix, px, 32u, 96u) != 0) {
            fprintf(stderr, "Emit failed for %d px\n", px);
            free(ttf);
            return 1;
        }
    }

    free(ttf);
    return 0;
}
