#pragma once
#include <stdio.h>
#include "stb_truetype.h"
#include "../../libs/libgfx/include/bitmap_font.h"

#define MAX_SIZES 16

typedef struct {
    const char *font_file;  // font file to use
    const char *symbol;     // symbol name (the final C variable name)
    const char *out;        // file name for the produced C file
    const char *header;     // file name for the produced H file
    const char *include_c;  // extra include to use in the C file
    const char *include_h;  // extra include to use in the H file
    int         bpp;        // 1 or 8, if 1 make bitmap while importing
    int         sizes[MAX_SIZES];
    int         size_count;
} Options;

int parse_options(int argc, char **argv, Options *opts);
void options_help(const char *argv0);

// --------------------------------------------------------------

unsigned char *read_file(const char *path, size_t *out_size);

// --------------------------------------------------------------

int emit_strike_out(const stbtt_fontinfo *info, const char *prefix, int px, uint32_t first_cp, uint32_t glyph_count, FILE *stream);
int emit_strike_header(const char *prefix, int px, FILE *stream);


