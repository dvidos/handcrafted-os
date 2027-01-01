#pragma once
#include "../include/ctypes.h"

typedef struct bitmap     bitmap_t;
typedef struct bitmap_ops bitmap_ops;

struct bitmap {
    u64 *words;       // the actual bit storage
    u32 bits;         // total number of bits
    size_t   words_count;
    size_t   bytes_count;  // allocating more space simplifying load/save operations
    u32 bit_hint;     // next place to start searching

    bitmap_ops *ops;
};

struct bitmap_ops {
    bool (*is_used)(bitmap_t *bm, u32 bit);
    bool (*is_free)(bitmap_t *bm, u32 bit);
    void (*mark_used)(bitmap_t *bm, u32 bit);
    void (*mark_free)(bitmap_t *bm, u32 bit);
    void (*mark_all_used)(bitmap_t *bm);
    void (*mark_all_free)(bitmap_t *bm);
    bool (*find_next_free)(bitmap_t *bm, u32 *bit);
    void (*destroy)(bitmap_t *bm);
};

bitmap_t *create_bitmap(u32 bits, size_t bytes_count);

