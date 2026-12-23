#pragma once
#include "base.h"


typedef struct shm_seg_info {
    uint32_t id;
    uint32_t owner_pid;
    uint32_t page_count;
    uint32_t flags;
    uint32_t ref_count;
    bool owner_destroyed;
} shm_seg_info_t;
