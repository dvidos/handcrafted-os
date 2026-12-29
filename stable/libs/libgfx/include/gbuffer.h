#pragma once
#include <stdint.h>

#define BYTES_PER_PIXEL  4  // format will always be ARGB.


typedef struct GBuffer GBuffer;
typedef enum GBufferType GBufferType;

enum GBufferType {
    GBT_HEAP,
    GBT_SHM_OWNED,
    GBT_SHM_BORROWED,
    GBT_SUBVIEW,
    GBT_EXTERNAL

};

struct GBuffer {
    uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    
    GBufferType type;
    uint32_t size_bytes;
    uint32_t shm_id;
    GBuffer *parent;
};

GBuffer *create_gbuffer_in_heap(int width, int height);
GBuffer *create_gbuffer_for_sharing(int width, int height);
GBuffer *create_gbuffer_from_shmem(uint32_t shm_id, int width, int height, int stride);
GBuffer *create_gbuffer_subview(GBuffer *parent, int x, int y, int width, int height);
GBuffer *create_gbuffer_using_external_mem(int width, int height, void *buffer, size_t buffer_size);

// for simplicity and speed, we don't export a vtable, but functions
void gbuffer_destroy(GBuffer *gb);
static inline uint32_t *gbuffer_pixel_at(const GBuffer *gb, int x, int y) { return (uint32_t *)(gb->pixels + ((uint32_t)y * gb->stride) + ((uint32_t)x << 2)); }

