#pragma once
#include "allocator.h"
#include "status.h"

typedef struct AuxArrayList AuxArrayList;
typedef struct AuxArrayListOps AuxArrayListOps;

struct AuxArrayList {
    const AuxArrayListOps *ops;
    void *ctx;
};

struct AuxArrayListOps {
    size_t    (*count)(AuxArrayList *list);
    AuxStatus (*clear)(AuxArrayList *list);
    void *    (*get_ptr)(AuxArrayList *list, size_t index);
    void *    (*end_ptr)(AuxArrayList *list);
    AuxStatus (*get)(AuxArrayList *list, size_t index, void *out_item);
    AuxStatus (*set)(AuxArrayList *list, size_t index, const void *item);
    AuxStatus (*add)(AuxArrayList *list, const void *item);
    AuxStatus (*insert)(AuxArrayList *list, size_t index, const void *item);
    AuxStatus (*remove)(AuxArrayList *list, size_t index);
    AuxStatus (*destroy)(AuxArrayList *list);
};

AuxArrayList *aux_create_arraylist(AuxAllocator *allocator, size_t item_size);

#define aux_arraylist_foreach(list_var, item_type, item_var)                           \
    for (item_type *item_var = (item_type *)(list_var)->ops->get_ptr((list_var), 0),   \
                   *_aux_end = (item_type *)(list_var)->ops->end_ptr((list_var));      \
         (uintptr_t)(item_var) < (uintptr_t)(_aux_end);                                \
         ++(item_var))
