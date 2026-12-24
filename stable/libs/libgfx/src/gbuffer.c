#include "../include/gbuffer.h"
#include <stdlib.h>
#include <string.h>
#include <hcos/shmem.h>



GBuffer * create_gbuffer_in_heap(int width, int height) {
    if (width <= 0 || height <= 0)
        return NULL;
    
    GBuffer *b = malloc(sizeof(GBuffer));
    if (b == NULL) return NULL;
    
    memset(b, 0, sizeof(GBuffer));
    b->type = GBT_HEAP;
    b->width = width;
    b->height = height;
    b->stride = width * BYTES_PER_PIXEL;
    b->size_bytes = width * height * BYTES_PER_PIXEL;

    b->pixels = malloc(b->size_bytes);
    if (b->pixels == NULL) goto failed;
    
    return b;
failed:
    if (b) free(b);
    return NULL;
}

GBuffer *create_gbuffer_for_sharing(int width, int height) {
    if (width <= 0 || height <= 0)
        return NULL;
    
    GBuffer *b = malloc(sizeof(GBuffer));
    if (b == NULL) return NULL;

    memset(b, 0, sizeof(GBuffer));
    b->type = GBT_SHM_OWNED;
    b->width = width;
    b->height = height;
    b->stride = width * BYTES_PER_PIXEL;
    b->size_bytes = width * height * BYTES_PER_PIXEL;

    uint32_t shmid = 0;
    int err = shm_create(b->size_bytes, SHM_FLAGS_WRITABLE, &shmid);
    if (err) goto failed;
    b->shm_id = shmid;

    b->pixels = shm_map(b->shm_id, SHM_FLAGS_WRITABLE);
    if (b->pixels == NULL) goto failed;

    return b;
failed:
    if (b->pixels) shm_unmap(b->pixels);
    if (b->shm_id) shm_destroy(b->shm_id);
    if (b) free(b);
    return NULL;
}

GBuffer *create_gbuffer_from_shmem(uint32_t shm_id, int width, int height, int stride) {
    if (shm_id == 0 || width <= 0 || height <= 0 || stride == 0)
        return NULL;
    
    GBuffer *b = malloc(sizeof(GBuffer));
    if (b == NULL) return NULL;

    memset(b, 0, sizeof(GBuffer));
    b->type = GBT_SHM_BORROWED;
    b->width = width;
    b->height = height;
    b->stride = stride;
    b->size_bytes = width * height * BYTES_PER_PIXEL;
    b->shm_id = shm_id;

    b->pixels = shm_map(b->shm_id, SHM_FLAGS_WRITABLE);
    if (b->pixels == NULL) goto failed;

    return b;
failed:
    if (b->pixels) shm_unmap(b->pixels);
    if (b) free(b);
    return NULL;
}

GBuffer *create_gbuffer_subview(GBuffer *parent, int x, int y, int width, int height) {
    if (parent == NULL)
        return NULL;
    if (x < 0 || y < 0 || width <= 0 || height <= 0)
        return NULL;
    if ((unsigned)(x + width) > parent->width || (unsigned)(y + height) > parent->height)
        return NULL;
    
    GBuffer *b = malloc(sizeof(GBuffer));
    if (b == NULL) return NULL;

    memset(b, 0, sizeof(GBuffer));
    b->type = GBT_SUBVIEW;
    b->width = width;
    b->height = height;
    b->parent = parent;
    b->pixels = (uint8_t *)gbuffer_pixel_at(parent, x, y);
    b->stride = parent->stride;

    return b;
}

GBuffer *create_gbuffer_using_external_mem(int width, int height, void *buffer, size_t buffer_size) {
    if (width <= 0 || height <= 0)
        return NULL;
    size_t bytes_needed = width * height * BYTES_PER_PIXEL;
    if (buffer_size < bytes_needed)
        return NULL;

    GBuffer *b = malloc(sizeof(GBuffer));
    if (b == NULL) return NULL;

    memset(b, 0, sizeof(GBuffer));
    b->type = GBT_SUBVIEW;
    b->width = width;
    b->height = height;
    b->pixels = (uint8_t *)buffer;
    b->size_bytes = bytes_needed;
    b->stride = width * BYTES_PER_PIXEL;

    return b;
}

// for simplicity and speed, we don't export a vtable, but functions
void gbuffer_destroy(GBuffer *gb) {
    if (gb == NULL)
        return;

    if (gb->type == GBT_HEAP) {
        if (gb->pixels) {
            free(gb->pixels);
            gb->pixels = NULL;
        }

    } else if (gb->type == GBT_SHM_OWNED) {
        if (gb->pixels) {
            shm_unmap(gb->pixels);
            gb->pixels = NULL;
        }
        if (gb->shm_id) {
            shm_destroy(gb->shm_id);
            gb->shm_id = 0;
        } 

    } else if (gb->type == GBT_SHM_BORROWED) {
        if (gb->pixels) {
            shm_unmap(gb->pixels);
            gb->pixels = NULL;
        }

    } else if (gb->type == GBT_SUBVIEW) {
        // nothing on the buffer, actually
    } else if (gb->type == GBT_EXTERNAL) {
        // nothing either
    }

    free(gb);
}


