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
#include "import_bdf.h"
#include "preview.h"


static PreparedFont *import_font_file(const char *filename, const char *var_name, int nominal_px, int bpp) {
    PreparedFont *pf;
    int err;

    if (strstr(filename, ".ttf") != NULL) {
        err = import_ttf(filename, var_name, nominal_px, bpp, &pf);
    }
    else if (strstr(filename, ".bdf") != NULL) {
        err = import_bdf(filename, var_name, nominal_px, &pf);
    }
    else {
        fprintf(stderr, "Unsupported file type for %s", filename);
        err = -1; // unsupported file
    }

    return err ? NULL: pf;
}


void produce_files(Options opts, PreparedFont *pf) {

    // source file
    FILE *fout = fopen(opts.out, "ab");
    if (!fout) { perror(opts.out); exit(1); }

    // header file
    FILE *fhdr = fopen(opts.header, "ab");
    if (!fhdr) { perror(opts.header); exit(1); }

    prepared_font_export_c_header(pf, fhdr);
    prepared_font_export_c_source(pf, fout);

    fclose(fout);
    fclose(fhdr);
}


int main(int argc, char **argv) {
    int err;
    Options opts;

    // some defaults
    opts.bpp = 8;
    opts.size = 10;

    err = parse_options(argc, argv, &opts);
    if (err) {
        options_help(argv[0]);
        return 1;
    }

    PreparedFont *pf = import_font_file(opts.font_file, opts.symbol, opts.size, opts.bpp);
    if (pf == NULL) { fprintf(stderr, "Error importing file '%s', size %d, bpp %d", opts.font_file, opts.size, opts.bpp); exit(1); }

    if (opts.preview_text != NULL) {
        prepared_font_preview(pf, opts.preview_text, opts.preview_wide);
    } else {
        produce_files(opts, pf);
    }

    prepared_font_destroy(pf);
    return 0;
}

