#pragma once
#include "../include/ctypes.h"
#include "../include/uapi/errors.h"


/**
 * @brief Embeddable structure of expandable data table, each item arbitrary size
 */
typedef struct dyntable {
    void *slab;
    size_t item_size;
    size_t capacity; // in items
    size_t count;    // in items
} dyntable_t;

typedef bool dyntable_finder_t(void *item, void *find_target);


error_t dyntable_initialize(dyntable_t *dt, size_t item_size);
size_t dyntable_count(dyntable_t *dt);
void *dyntable_item_ptr(dyntable_t *dt, size_t index);
error_t dyntable_append(dyntable_t *dt, const void *item);
error_t dyntable_write(dyntable_t *dt, size_t index, const void *item);
error_t dyntable_read(dyntable_t *dt, size_t index, void *buffer);
error_t dyntable_remove(dyntable_t *dt, size_t index);
void *dyntable_find(dyntable_t *dt, dyntable_finder_t finder, void *find_target);
error_t dyntable_cleanup(dyntable_t *dt);


#define dyntable_foreach(dyntable_ptr, item_type, item_ptr_var) \
    for (item_type *item_ptr_var = (item_type *)dyntable_item_ptr((dyntable_ptr), 0), \
                   *_dt_end = item_ptr_var + dyntable_count(dyntable_ptr); \
         item_ptr_var < _dt_end; \
         item_ptr_var++)

