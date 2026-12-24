#include "../libc_internal.h"


int shm_create(size_t page_count, uint32_t flags, uint32_t *out_id) {
    return syscall(SYS_SHM_CREATE, page_count, flags, (int)out_id, 0, 0);
}

int shm_destroy(uint32_t id) {
    return syscall(SYS_SHM_DESTROY, id, 0, 0, 0, 0);
}

void *shm_map(uint32_t id, uint32_t flags) {
    uintptr_t vaddr = 0;
    int err = syscall(SYS_SHM_MAP, id, flags, (int)&vaddr, 0, 0);
    if (err) return 0;
    return (void *)vaddr;
}

int shm_unmap(void *addr) {
    return syscall(SYS_SHM_UNMAP, (int)addr, 0, 0, 0, 0);
}

int shm_get_info(uint32_t id, shm_seg_info_t *out_info) {
    return syscall(SYS_SHM_INFO, id, (int)out_info, 0, 0, 0);
}

