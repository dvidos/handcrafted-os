#pragma once
#include "base.h"

enum shm_flags {
    SHM_FLAGS_READ     = 0,
    SHM_FLAGS_WRITABLE = 1,
};

typedef struct shm_seg_info {
    u32 id;
    u32 owner_pid;
    u32 page_count;
    u32 flags;
    u32 ref_count;
    int owner_destroyed;
} shm_seg_info_t;
