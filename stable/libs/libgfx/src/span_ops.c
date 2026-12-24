#include <stdint.h>
#include "../include/color.h"


void span_blend32(void *target, void *source, uint32_t word_count) {
    Color *t = target;
    Color *s = source;
    while (word_count-- > 0) {
        *t = color_blend(*t, *s);
        t++;
        s++;
    }
}
