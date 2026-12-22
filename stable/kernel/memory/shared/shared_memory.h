#pragma once

#include "../physical/page_allocator.h"
#include "../../include/ctypes.h"
#include "../../include/uapi/errors.h"

typedef unsigned long shm_id_t;

typedef struct shm_seg_info {
    shm_id_t id;
    pid_t owner_pid;
    size_t page_count;
    uint32_t flags;
    uint32_t refs;
    bool owner_destroyed;
} shm_seg_info_t;

// this allocator allows for sharing of memory pages
typedef struct shared_memory shared_memory_t;

// this interface to be used by virtual memory manager and the virtual memory areas 
struct shared_memory {

    // creates a new owned segment of shared memory, allocates pages, refs counter becomes 1
    error_t (*create)(shared_memory_t *shm, size_t page_count, uint32_t flags, pid_t owner_pid, shm_id_t *out_id);

    // retrieves info on a segment
    error_t (*get_info)(shared_memory_t *shm, shm_id_t id, shm_seg_info_t *out_info);

    // provides a *borrowed* pointer & size to the array of the physical address of the pages
    error_t (*get_phpages)(shared_memory_t *shm, shm_id_t id, const phys_addr_t **out_addr, size_t *out_count);

    // increments ref counts, for granting to a process
    error_t (*retain)(shared_memory_t *shm, shm_id_t id);

    // decreases refs, frees pages when down to zero
    error_t (*release)(shared_memory_t *shm, shm_id_t id);

    // called by owner, decrease refs, keep seg around if claims exist, don't allow new ones, release when claims become zero
    error_t (*destroy)(shared_memory_t *shm, shm_id_t id, pid_t caller);

    // shmem private data
    void *private_data;
};

shared_memory_t *create_shared_memory(page_allocator_t *allocator);
