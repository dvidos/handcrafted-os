#pragma once
#include <stdio.h>
#include "stb_truetype.h"
#include "../../libs/libgfx/include/bitmap_font.h"

#define MAX_SIZES 16

typedef struct {
    const char *font;
    const char *symbol;
    const char *out;
    const char *header;
    const char *include;
    int         sizes[MAX_SIZES];
    int         size_count;
} Options;

int parse_options(int argc, char **argv, Options *opts);

// --------------------------------------------------------------

unsigned char *read_file(const char *path, size_t *out_size);

// --------------------------------------------------------------

int emit_strike_out(const stbtt_fontinfo *info, const char *prefix, int px, uint32_t first_cp, uint32_t glyph_count, FILE *stream);
int emit_strike_header(const char *prefix, int px, FILE *stream);


