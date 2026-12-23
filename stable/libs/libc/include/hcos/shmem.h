#pragma once

#include "../stddef.h"
#include "../inttypes.h"
#include <kernel/shmem.h>

typedef uint32_t shm_id_t;

int   shm_create(size_t page_count, uint32_t flags, shm_id_t *out_id);
int   shm_destroy(shm_id_t id);
void *shm_map(shm_id_t id, uint32_t flags);
int   shm_unmap(void *addr);
int   shm_get_info(shm_id_t id, shm_seg_info_t *out_info);
