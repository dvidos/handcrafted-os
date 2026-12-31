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
#include "prepared_font.h"
#include "import_ttf.h"


void produce_files(Options opts) {

    // source file
    FILE *fout = fopen(opts.out, "ab");
    if (!fout) { perror(opts.out); exit(1); }

    // header file
    FILE *fhdr = fopen(opts.header, "ab");
    if (!fhdr) { perror(opts.header); exit(1); }

    for (int i = 0; i < opts.size_count; i++) {

        int px = opts.sizes[i];
        PreparedFont *pf = NULL;
        int err = import_ttf(opts.font_file, opts.symbol, px, opts.bpp, &pf);
        if (err) { fprintf(stderr, "Error importing file '%s', size %d", opts.font_file, px); exit(1); }

        prepared_font_export_c_header(pf, fhdr);
        prepared_font_export_c_source(pf, fout);
    }

    fclose(fout);
    fclose(fhdr);
}


int main(int argc, char **argv) {
    int err;
    Options opts;

    // some defaults
    opts.bpp = 8;
    opts.sizes[0] = 10;
    opts.size_count = 1;

    err = parse_options(argc, argv, &opts);
    if (err) {
        options_help(argv[0]);
        return 1;
    }

    produce_files(opts);
    return 0;
}

