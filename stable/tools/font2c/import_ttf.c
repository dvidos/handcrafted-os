#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "stb_truetype.h"
#include "prepared_font.h"
#include "functions.h"


static inline size_t div8_round_up(size_t bits) { return (bits + 7) / 8; }
static uint8_t clamp_u8_from_int(int v)      { if (v <    0) return    0; if (v > 255) return 255; return (uint8_t)v; }
static int8_t  clamp_i8_from_int(int v)      { if (v < -128) return -128; if (v > 127) return 127; return (int8_t)v; }
static uint8_t clamp_u8_from_u32(uint32_t v) { return (v > 255u) ? 255u : (uint8_t)v; }



static int import_glyph(const stbtt_fontinfo *info, float scale, int slot_no, PreparedFont *pf) {

    uint32_t cp = pf->first_cp + slot_no;
    int adv_i = 0, lsb_i = 0;
    stbtt_GetCodepointHMetrics(info, (int)cp, &adv_i, &lsb_i);

    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetCodepointBitmapBox(info, (int)cp, scale, scale, &x0, &y0, &x1, &y1);

    int w = x1 - x0;
    int h = y1 - y0;
    if (w < 0) w = 0;
    if (h < 0) h = 0;

    pf->glyphs[slot_no].offset    = (uint32_t)pf->pixels_len;
    pf->glyphs[slot_no].width     = clamp_u8_from_u32((uint32_t)w);
    pf->glyphs[slot_no].height    = clamp_u8_from_u32((uint32_t)h);
    pf->glyphs[slot_no].bearing_x = clamp_i8_from_int(x0);
    pf->glyphs[slot_no].bearing_y = clamp_i8_from_int(-y0);
    pf->glyphs[slot_no].advance   = clamp_u8_from_int((int)(adv_i * scale + 0.5f));

    if (w == 0 || h == 0)
        return 0; // no need to append any pixels
    
    uint8_t *ttf_bitmap = stbtt_GetCodepointBitmap(info, 0, scale, (int)cp, &w, &h, 0, 0);

    if (pf->bpp == 8) {
        // no packing needed
        size_t bitmap_size = (size_t)w * (size_t)h;
        prepared_font_append_pixels(pf, ttf_bitmap, bitmap_size);

    } else if (pf->bpp == 1) {
        // we'll pack bits into bytes
        uint8_t alpha_threshold = 96u; // could be 64, 128, etc.

        size_t w_in_bytes = div8_round_up(w);
        size_t packed_size = w_in_bytes * (size_t)h;
        
        uint8_t *packed_bitmap = malloc(packed_size);
        if (packed_bitmap == NULL) return -1;
        memset(packed_bitmap, 0, packed_size);

        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                uint8_t ttf_pixel = ttf_bitmap[(size_t)y * (size_t)w + (size_t)x];
                if (ttf_pixel < alpha_threshold)
                    continue;
                
                size_t packed_idx = (size_t)y * w_in_bytes + ((size_t)x / 8u);
                uint8_t bit_no = (unsigned)x % 8;  // alternatively "x & 7"
                uint8_t mask = (0x80u >> bit_no);
                packed_bitmap[packed_idx] |= mask;
            }
        }

        prepared_font_append_pixels(pf, packed_bitmap, packed_size);
        free(packed_bitmap);
    }
    
    stbtt_FreeBitmap(ttf_bitmap, NULL);

    return 0;
}

int import_ttf(const char *ttf_file, const char *var_name, uint8_t nominal_px, uint8_t bpp, PreparedFont **pf_ptr) {

    size_t ttf_size = 0;
    unsigned char *ttf = read_file(ttf_file, &ttf_size);
    if (!ttf) {
        fprintf(stderr, "Failed to read file: %s\n", ttf_file);
        return 1;
    }

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        fprintf(stderr, "stbtt_InitFont failed\n");
        return 1;
    }

    // we'll do from 32 (space), for 96 glyphs (e.g. the main ascii table)
    PreparedFont *pf = create_prepared_font(var_name, nominal_px, bpp, 32, 96);
    *pf_ptr = pf;

    float scale = stbtt_ScaleForPixelHeight(&info, (float)nominal_px);
    int ascent_i = 0, descent_i = 0, line_gap_i = 0;
    stbtt_GetFontVMetrics(&info, &ascent_i, &descent_i, &line_gap_i);
    pf->ascent  = (int)(ascent_i * scale + 0.5f);
    pf->descent = (int)(descent_i * scale - 0.5f);
    pf->line_height  = (int)((ascent_i - descent_i + line_gap_i) * scale + 0.5f);
    if (pf->line_height < nominal_px)
        pf->line_height = nominal_px;

    for (uint32_t i = 0; i < pf->glyph_count; i++) {
        int err = import_glyph(&info, scale, i, pf);
        if (err) return -1;
    }

    return 0;
}
