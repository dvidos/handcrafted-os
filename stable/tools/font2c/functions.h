#pragma once
#include <stdio.h>
#include "stb_truetype.h"
#include "../../libs/libgfx/include/bitmap_font.h"

#define MAX_SIZES 16

typedef struct {
    const char  *font_file;     // font file to use
    const char  *symbol;        // symbol name
    int          bpp;           // bit depth for produced bitmap (8 means grayscale alpha)
    int          size;          // nominal size
    const char  *out;           // file name for the produced C file
    const char  *header;        // file name for the produced H file
    const char  *preview_text;  // text to preview the bitmap for
    bool         preview_wide;  // output two chars per pixel
} Options;

int parse_options(int argc, char **argv, Options *opts);
void options_help(const char *argv0);

// --------------------------------------------------------------

unsigned char *read_file(const char *path, size_t *out_size);


