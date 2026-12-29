#pragma once
#include "../include/color.h"


typedef void span_copier_func(void *target, void *source, uint32_t word_count);


static inline void span_fill32(void *addr, Color value, uint32_t word_count) {
    Color *p = addr;
    while (word_count-- > 0) *p++ = value;
}

static inline void span_copy32(void *target, void *source, uint32_t word_count) {
    Color *t = target; Color *s = source;
    while (word_count-- > 0) *t++ = *s++;
}

void span_blend32(void *target, void *source, uint32_t word_count);
