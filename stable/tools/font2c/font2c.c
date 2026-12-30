/*
 * font2c.c - Build-time CLI utility to rasterize TTF/OTF into GBitmapFont C tables.
 * Build: cc -O2 -std=c99 -Wall -Wextra font2c.c -o font2c -lm
 * Usage: ./font2c input.ttf SymbolPrefix 9 12 16 > font_out.c
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "functions.h"


void produce_files(Options opts, stbtt_fontinfo *info) {
    FILE *fout = NULL;
    FILE *fhdr = NULL;

    fout = fopen(opts.out, "wb");
    if (!fout) { perror(opts.out); exit(1); }

    fhdr = fopen(opts.header, "wb");
    if (!fhdr) { perror(opts.header); exit(1); }


    // source file

    fprintf(fout, "#include <stdint.h>\n");
    if (opts.include_c)
        fprintf(fout, "#include %s\n", opts.include_c);
    fprintf(fout, "\n");
    fprintf(fout, "/* Generated from %s - verify license in co-located file */\n", opts.font);
    fprintf(fout, "\n");
    for (int i = 0; i < opts.size_count; i++) {
        if (emit_strike_out(info, opts.symbol, opts.sizes[i], 32u, 96u, fout) != 0) {
            fprintf(stderr, "Error writing source data for size %d", opts.sizes[i]);
            exit(1);
        }
        fprintf(fout, "\n");
    }

    // header file
    fprintf(fhdr, "#pragma once\n");
    if (opts.include_h)
        fprintf(fhdr, "#include %s\n", opts.include_h);

    fprintf(fhdr, "\n");
    for (int i = 0; i < opts.size_count; i++) {
        if (emit_strike_header(opts.symbol, opts.sizes[i], fhdr) != 0) {
            fprintf(stderr, "Error writing header data for size %d", opts.sizes[i]);
            exit(1);
        }
    }

    // done
    fclose(fout);
    fclose(fhdr);
}


int main(int argc, char **argv) {
    Options opts;
    if (parse_options(argc, argv, &opts)) {
        fprintf(stderr, "Usage: %s --font <font.ttf|.otf> --symbol <symbol> --sizes <9,10,12> --out <source file> --header <header file>\n", argv[0]);
        return 1;
    }

    size_t ttf_size = 0;
    unsigned char *ttf = read_file(opts.font, &ttf_size);
    if (!ttf) {
        fprintf(stderr, "Failed to read font: %s\n", opts.font);
        return 1;
    }

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        fprintf(stderr, "stbtt_InitFont failed\n");
        return 1;
    }

    produce_files(opts, &info);
    return 0;
}
