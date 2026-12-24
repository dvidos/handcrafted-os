#pragma once

#include "geometry.h"
#include "color.h"

/**
 * @brief GBuffer is a group of operations on a memory area. 
 * 
 * Format is 4bpp, ARGB.
 * Stride is fixed to width * 4
 * Respects alpha channel (can blend things)
 * 
 * Backing buffer lifecycle is not tracked. Could be:
 * - allocated from heap
 * - created and mapped in shared memory
 * - mapped from shared memory segment id
 * - created by totally untracked backing bytes
 *
 */
typedef struct GBuffer    GBuffer;
typedef struct GBufferOps GBufferOps;

GBuffer *create_gbuffer(int width, int height, void *buffer, size_t buffer_size);
static inline size_t gbuffer_bytes_needed(int width, int height) { return width * height * 4; }

struct GBufferOps {
    int (*fill)(GBuffer *gb, Color color);
    int (*rect)(GBuffer *gb, Rect rect, Color color);
    int (*border)(GBuffer *gb, Rect rect, int thickness, Color color);

    // add operations here: draw_text, draw_icon, blur, copy_opaque, copy_blending, copy_scaled, shadow, etc.

    void *(*get_backing_buffer)(GBuffer *gb);
    Area (*get_area)(GBuffer *gb);
    Color (*get_pixel)(GBuffer *gb, Point pt);
    void (*set_pixel)(GBuffer *gb, Point pt, Color color);
    void (*destroy)(GBuffer *gb);
};

struct GBuffer {
    GBufferOps *ops;
};


