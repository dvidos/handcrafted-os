#include "process.h"
#include "proc_internal.h"
#include "../../utils/assert.h"
#include "../../include/macros.h"
#include "../../memory/shared/shared_memory.h"


MODULE("PROC_MMAP", LOG_LEVEL_WARN);




// -----------------------------------------------------------------------

static error_t find_virtual_address_for_mapping(process_t *proc, size_t page_count, virt_addr_t *out_vaddr) {
    ASSERT(proc != NULL);

    if (page_count == 0 || out_vaddr == NULL)
        return ERR_INVALID_ARG;
    
    int num_regions = dyntable_count(&proc->memory.mmap_infos);
    virt_addr_t mmap_area_end = VIRT_ADDR_SPACE_MEMMAP_BASE + VIRT_ADDR_SPACE_MEMMAP_SIZE;
    virt_addr_t candidate_start = VIRT_ADDR_SPACE_MEMMAP_BASE;
    size_t candidate_bytes = page_count * PAGE_SIZE;

    while (candidate_start + candidate_bytes <= mmap_area_end) {
        virt_addr_t candidate_end = candidate_start + candidate_bytes;
        bool occupied = false;

        for (int i = 0; i < num_regions; i++) {
            mem_region_t *reg = dyntable_item_ptr(&proc->memory.mmap_infos, i);
            virt_addr_t reg_start = reg->address;
            virt_addr_t reg_end = reg->address + reg->size;

            if (candidate_start < reg_end && candidate_end > reg_start) {
                occupied = true;
                candidate_start = round_up_4k(reg_end);
                break;
            }
        }

        if (!occupied) {
            *out_vaddr = candidate_start;
            return OK;
        }
    }

    // exhausted the whole available area for mapped memories
    return ERR_NO_MEMORY;
}

// -----------------------------------------------------------------------


error_t proc_shm_create(process_t *proc, size_t bytes, uint32_t flags, shm_id_t *out_id) {
    ASSERT(proc != NULL);

    if (bytes == 0 || out_id == NULL)
        return ERR_INVALID_ARG;

    size_t page_count = round_up_4k(bytes) / PAGE_SIZE;
    return proc_deps.shared_mem->create(proc_deps.shared_mem, page_count, flags, proc->pid, out_id);
}

error_t proc_shm_map(process_t *proc, shm_id_t id, uint32_t flags, virt_addr_t *out_addr) {
    ASSERT(proc != NULL);
    error_t err;

    // four steps, be careful undoing on errors
    // (1) find virtual address to map to, 
    // (2) retain the shared memory (refs++)
    // (3) get physical pages and map them
    // (4) add the reguion in the table of the memory process

    if (id == 0 || out_addr == NULL)
        return ERR_INVALID_ARG;

    shm_seg_info_t seg_info;
    err = proc_deps.shared_mem->get_info(proc_deps.shared_mem, id, &seg_info);
    if (err) return err; // e.g. not found
    if (seg_info.owner_destroyed)
        return ERR_TERMINATED;

    virt_addr_t vaddr;
    err = find_virtual_address_for_mapping(proc, seg_info.page_count, &vaddr);
    if (err)
        return err; // e.g. out of memory

    err = proc_deps.shared_mem->retain(proc_deps.shared_mem, id);
    if (err)
        return err;

    const phys_addr_t *first_page;
    size_t page_count = 0;
    err = proc_deps.shared_mem->get_phpages(proc_deps.shared_mem, id, &first_page, &page_count);
    if (err) return err;

    uint32_t vm_bits = VM_BIT_USER | ((flags & SHM_FLAGS_WRITABLE) ? VM_BIT_RW : 0);
    err = proc_deps.memory_mapper->map_pages(proc_deps.memory_mapper, proc->memory.page_dir, vaddr, first_page, page_count, vm_bits);
    if (err) {
        proc_deps.shared_mem->release(proc_deps.shared_mem, id);
        return err;
    }

    proc_mmap_info_t mminfo = {
        .kind = PROC_MMAP_KIND_SHARED_MEM,
        .region = mem_region_of(vaddr, seg_info.page_count * PAGE_SIZE, 0),
        .shm_id = id
    };
    err = dyntable_append(&proc->memory.mmap_infos, &mminfo);
    if (err) {
        proc_deps.memory_mapper->unmap(proc_deps.memory_mapper, proc->memory.page_dir, vaddr, page_count);
        proc_deps.shared_mem->release(proc_deps.shared_mem, id);
        return err;
    }

    *out_addr = vaddr;
    return OK;
}

error_t proc_shm_unmap(process_t *proc, virt_addr_t addr) {
    ASSERT(proc != NULL);
    error_t err;

    if (addr == 0)
        return ERR_INVALID_ARG;

    // find the mapped segment
    proc_mmap_info_t *info = NULL;
    int target_idx = -1;
    int count = dyntable_count(&proc->memory.mmap_infos);
    for (int i = 0; i < count; i++) {
        info = dyntable_item_ptr(&proc->memory.mmap_infos, i);
        if (info->kind == PROC_MMAP_KIND_SHARED_MEM && info->region.address == addr) {
            target_idx = i;
            break;
        }
    }
    if (target_idx == -1)
        return ERR_NOT_FOUND;

    // really poor error handling from now on... (fingers crossed)

    // remove page_dir the mapping
    err = proc_deps.memory_mapper->unmap(proc_deps.memory_mapper, proc->memory.page_dir, info->region.address, info->region.size / PAGE_SIZE);
    if (err) return err;

    // release the shared memory reference
    err = proc_deps.shared_mem->release(proc_deps.shared_mem, info->shm_id);
    if (err) return err;

    // remove the table segment
    err = dyntable_remove(&proc->memory.mmap_infos, target_idx);
    if (err) return err;

    return OK;
}

error_t proc_shm_destroy(process_t *proc, shm_id_t id) {
    ASSERT(proc != NULL);
    return proc_deps.shared_mem->destroy(proc_deps.shared_mem, id, proc->pid);
}

error_t proc_shm_info(process_t *proc, shm_id_t id, shm_seg_info_t *out_info) {
    ASSERT(proc != NULL);
    if (out_info == NULL)
        return ERR_INVALID_ARG;
    
    return proc_deps.shared_mem->get_info(proc_deps.shared_mem, id, out_info);
}

error_t proc_map_framebuffer(process_t *proc, framebuffer_info_t *out_info, void **out_virt_addr) {
    ASSERT(proc != NULL);
    error_t err;

    if (out_info == NULL || out_virt_addr == NULL)
        return ERR_INVALID_ARG;
    
    // see if already mapped framebuffer
    dyntable_foreach(&proc->memory.mmap_infos, proc_mmap_info_t, mminfo) {
        if (mminfo->kind == PROC_MMAP_KIND_FRAMEBUFFER)
            return ERR_ALREADY_EXISTS;
    }

    uint32_t fb_size_bytes = proc_deps.framebuffer_info.height * proc_deps.framebuffer_info.pitch * (proc_deps.framebuffer_info.bpp / 8);
    uint32_t fb_pages = round_up_4k(fb_size_bytes) / PAGE_SIZE;
    
    virt_addr_t fb_vaddr;
    err = find_virtual_address_for_mapping(proc, fb_pages, &fb_vaddr);
    if (err) return err;
    
    err = proc_deps.memory_mapper->map_fixed(
        proc_deps.memory_mapper,
        proc->memory.page_dir,
        fb_vaddr, 
        proc_deps.framebuffer_info.address,
        fb_pages,
        VM_BIT_USER | VM_BIT_RW | VM_BIT_CACHE_DISABLE | VM_BIT_PWT
    );
    if (err) return err;

    proc_mmap_info_t mminfo = {
        .kind = PROC_MMAP_KIND_FRAMEBUFFER,
        .region = mem_region_of(fb_vaddr, fb_pages * PAGE_SIZE, 0),
        .shm_id = 0
    };
    err = dyntable_append(&proc->memory.mmap_infos, &mminfo);
    if (err) {
        proc_deps.memory_mapper->unmap(proc_deps.memory_mapper, proc->memory.page_dir, fb_vaddr, fb_pages);
        return err;
    }

    framebuffer_info_t fb_info = {
        .width  = proc_deps.framebuffer_info.width,
        .height = proc_deps.framebuffer_info.height,
        .pitch  = proc_deps.framebuffer_info.pitch,
        .bpp    = proc_deps.framebuffer_info.bpp,
    };
    *out_virt_addr = (void *)fb_vaddr;
    *out_info = fb_info;
    return OK;
}

void proc_mmap_on_proc_exit(process_t *proc) {
    // we should release anything we have not released (using the mmap regions)
    // unmap the framebuffer (or will PD destruction take care of it?)
    // at the very least destroy any shared memory segments that we own, still living
    
}