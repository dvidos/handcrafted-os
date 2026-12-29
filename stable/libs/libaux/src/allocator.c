#include "../include/allocator.h"
#include <stdlib.h>


static void *default_alloc(AuxAllocator *self, size_t size) {
    (void)self;
    if (size == 0) {
        return NULL;
    }
    return malloc(size);
}

static void *default_realloc(AuxAllocator *self, void *ptr, size_t new_size) {
    (void)self;
    if (new_size == 0) {
        free(ptr);
        return NULL;
    }
    return realloc(ptr, new_size);
}

static void default_free(AuxAllocator *self, void *ptr) {
    (void)self;
    free(ptr);
}

static const AuxAllocatorOps allocator_ops = {
    .alloc = default_alloc,
    .realloc = default_realloc,
    .free = default_free,
};

static AuxAllocator allocator = {
    .vtable = &allocator_ops,
    .ctx = NULL
};

AuxAllocator *create_aux_allocator(void) {
    return &allocator;
}
