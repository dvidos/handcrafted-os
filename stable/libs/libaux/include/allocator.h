#include <stddef.h>


typedef struct AuxAllocator AuxAllocator;
typedef struct AuxAllocatorOps AuxAllocatorOps;

struct AuxAllocator {
    const AuxAllocatorOps *ops;
    void *ctx;
};

struct AuxAllocatorOps {
    void *(*alloc)(AuxAllocator *self, size_t size);
    void *(*realloc)(AuxAllocator *self, void *ptr, size_t new_size);
    void (*free)(AuxAllocator *self, void *ptr);
};

AuxAllocator *aux_default_allocator(void);
