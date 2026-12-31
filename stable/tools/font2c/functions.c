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

