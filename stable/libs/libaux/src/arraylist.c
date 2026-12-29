#include "../include/arraylist.h"
#include <string.h>

typedef struct AuxArrayListCtx AuxArrayListCtx;

struct AuxArrayListCtx {
    AuxAllocator *allocator;
    size_t item_size;
    size_t capacity;
    size_t count;
    unsigned char *items;
};

// ---------------------------------------

static size_t aux_arraylist_count_impl(AuxArrayList *list) {
    if (list == NULL || list->ctx == NULL) return 0;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    return ctx->count;
}

static AuxStatus aux_arraylist_clear_impl(AuxArrayList *list) {
    if (list == NULL || list->ctx == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    ctx->count = 0;
    return AUX_OK;
}

static void *aux_arraylist_get_ptr_impl(AuxArrayList *list, size_t index) {
    if (list == NULL || list->ctx == NULL) return NULL;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (index >= ctx->count)
        return NULL;
    
    return ctx->items + (ctx->item_size * index);
}

static void *aux_arraylist_end_ptr_impl(AuxArrayList *list) {
    if (list == NULL || list->ctx == NULL) return NULL;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    // invariant: always returns valid pointer, even with zero items
    return ctx->items + (ctx->item_size * ctx->count);
}

static AuxStatus aux_arraylist_get_impl(AuxArrayList *list, size_t index, void *out_item) {
    if (list == NULL || list->ctx == NULL || out_item == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (index >= ctx->count) return AUX_ERR_OUT_OF_BOUNDS;

    memcpy(out_item, ctx->items + (index * ctx->item_size), ctx->item_size);
    return AUX_OK;
}

static AuxStatus _ensure_capacity(AuxArrayListCtx *ctx) {
    if (ctx->count < ctx->capacity)
        return AUX_OK;
    
    size_t new_cap = ctx->capacity * 2;
    if (new_cap < ctx->capacity)
        return AUX_ERR_OUT_OF_BOUNDS; // wrapped around
    
    unsigned char *new_items = ctx->allocator->ops->realloc(ctx->allocator, ctx->items, new_cap * ctx->item_size);
    if (new_items == NULL)
        return AUX_ERR_NO_MEMORY;
        
    ctx->items = new_items;
    ctx->capacity = new_cap;
    return AUX_OK;
}

static AuxStatus aux_arraylist_add_impl(AuxArrayList *list, const void *item) {
    if (list == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (ctx == NULL) return AUX_ERR_INVALID_ARGS;
    
    AuxStatus err = _ensure_capacity(ctx);
    if (err) return err;

    void *target = ctx->items + (ctx->item_size * ctx->count);
    memcpy(target, item, ctx->item_size);
    ctx->count++;

    return AUX_OK;
}

static AuxStatus aux_arraylist_set_impl(AuxArrayList *list, size_t index, const void *item) {
    if (list == NULL || list->ctx == NULL || item == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (index >= ctx->count) return AUX_ERR_OUT_OF_BOUNDS;

    memcpy(ctx->items + (index * ctx->item_size), item, ctx->item_size);
    return AUX_OK;
}

static AuxStatus aux_arraylist_insert_impl(AuxArrayList *list, size_t index, const void *item) {
    if (list == NULL || list->ctx == NULL || item == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (index > ctx->count) return AUX_ERR_OUT_OF_BOUNDS;

    AuxStatus err = _ensure_capacity(ctx);
    if (err) return err;
        
    if (index < ctx->count) {
        memmove(ctx->items + ((index + 1) * ctx->item_size),
                ctx->items + (index * ctx->item_size),
                (ctx->count - index) * ctx->item_size);
    }
    memcpy(ctx->items + (index * ctx->item_size), item, ctx->item_size);
    ctx->count++;
    return AUX_OK;
}

static AuxStatus aux_arraylist_remove_impl(AuxArrayList *list, size_t index) {
    if (list == NULL || list->ctx == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;
    if (index >= ctx->count) return AUX_ERR_OUT_OF_BOUNDS;

    size_t tail = ctx->count - index - 1;
    if (tail > 0) {
        memmove(ctx->items + (index * ctx->item_size),
                ctx->items + ((index + 1) * ctx->item_size),
                tail * ctx->item_size);
    }
    ctx->count--;
    return AUX_OK;
}

static AuxStatus aux_arraylist_destroy_impl(AuxArrayList *list) {
    if (list == NULL || list->ctx == NULL) return AUX_ERR_INVALID_ARGS;
    AuxArrayListCtx *ctx = (AuxArrayListCtx *)list->ctx;

    AuxAllocator *alloc = ctx->allocator;
    if (alloc == NULL || alloc->ops == NULL || alloc->ops->free == NULL)
        return AUX_ERR_INVALID_ARGS;

    alloc->ops->free(alloc, ctx->items);
    alloc->ops->free(alloc, ctx);
    alloc->ops->free(alloc, list);

    return AUX_OK;
}

// --------------------------------------

static AuxArrayListOps ops = {
    .count   = aux_arraylist_count_impl,
    .clear   = aux_arraylist_clear_impl,
    .get_ptr = aux_arraylist_get_ptr_impl,
    .end_ptr = aux_arraylist_end_ptr_impl,
    .get     = aux_arraylist_get_impl,
    .set     = aux_arraylist_set_impl,
    .add     = aux_arraylist_add_impl,
    .insert  = aux_arraylist_insert_impl,
    .remove  = aux_arraylist_remove_impl,
    .destroy = aux_arraylist_destroy_impl,
};

AuxArrayList *aux_create_arraylist(AuxAllocator *allocator, size_t item_size) {
    AuxArrayListCtx *ctx = allocator->ops->alloc(allocator, sizeof(AuxArrayListCtx));
    if (ctx == NULL) return NULL;
    memset(ctx, 0, sizeof(AuxArrayListCtx));
    
    ctx->allocator = allocator;
    ctx->item_size = item_size;
    ctx->capacity = 8; // initial capacity
    ctx->items = allocator->ops->alloc(allocator, ctx->item_size * ctx->capacity);
    if (ctx->items == NULL) {
        allocator->ops->free(allocator, ctx);
        return NULL;
    }

    AuxArrayList *list = allocator->ops->alloc(allocator, sizeof(AuxArrayList));
    if (list == NULL) {
        allocator->ops->free(allocator, ctx->items);
        allocator->ops->free(allocator, ctx);
        return NULL;
    }

    list->ops = &ops;
    list->ctx = ctx;
    return list;
}
