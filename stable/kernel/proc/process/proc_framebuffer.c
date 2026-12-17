#include "process.h"
#include "proc_internal.h"
#include "../../utils/assert.h"
#include "../../include/macros.h"


MODULE("PROC_FB", LOG_LEVEL_WARN);


error_t proc_map_framebuffer(process_t *proc, framebuffer_info_t *out_info, void **out_virt_addr) {
    ASSERT(proc != NULL);
    error_t err;

    if (out_info == NULL || out_virt_addr == NULL)
        return ERR_INVALID_ARG;
    
    if (proc->memory.has_mapped_framebuffer)
        return ERR_ALREADY_EXISTS;
    
    uint32_t fb_vaddr = 0x40000000; // 1 GB
    uint32_t fb_size_bytes = proc_deps.framebuffer_info.height * proc_deps.framebuffer_info.pitch * (proc_deps.framebuffer_info.bpp / 8);
    uint32_t fb_pages = round_up_4k(fb_size_bytes) / PAGE_SIZE;

    err = proc_deps.memory_mapper->map_fixed(
        proc_deps.memory_mapper,
        proc->memory.page_dir,
        fb_vaddr, 
        proc_deps.framebuffer_info.address,
        fb_pages,
        VM_BIT_USER | VM_BIT_RW | VM_BIT_CACHE_DISABLE | VM_BIT_PWT
    );
    if (err)
        return err;
    proc->memory.has_mapped_framebuffer = true;
    // TODO: make a decent region or something... at least release on destroy.
    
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

