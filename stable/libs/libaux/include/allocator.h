#include <stddef.h>


typedef struct AuxAllocator AuxAllocator;

typedef struct AuxAllocatorOps {
    void *(*alloc)(AuxAllocator *self, size_t size);
    void *(*realloc)(AuxAllocator *self, void *ptr, size_t new_size);
    void (*free)(AuxAllocator *self, void *ptr);
} AuxAllocatorOps;

struct AuxAllocator {
    const AuxAllocatorOps *vtable;
    void *ctx;
};

AuxAllocator *create_aux_allocator(void);
