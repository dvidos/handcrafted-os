#include "memory_mapper.h"
#include "../../utils/assert.h"
#include "../../include/macros.h"
#include "../../logger/logger.h"
#include "../mem_region.h"
#include "vm_bits.h"


MODULE("MEM_MAP", LOG_LEVEL_ERROR);


typedef struct memory_mapper_private_data {
    page_allocator_t *allocator;
    page_table_access_t *indexer;
    physical_page_ops_t *phys_ops;
    page_dir_t kernel_pd;
} memory_mapper_private_data_t;


static memory_mapper_private_data_t mapper_data;
static memory_mapper_t mapper_instance;


static error_t mm_create_address_space(memory_mapper_t *mapper, page_dir_t *out_pd) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    ASSERT(out_pd != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    phys_addr_t new_pd = mm->allocator->allocate(mm->allocator, 1);
    if (new_pd == 0)
        return ERR_NO_MEMORY;
    mm->phys_ops->clear(mm->phys_ops, new_pd);

    // copy any PD entries from the kernel PD, ideally split based on kernel/user memory split (e.g. low/high kernel)
    for (uint32_t idx = 0; idx < VM_NUM_ENTRIES; idx++) {
        uint32_t kpde = mm->indexer->get_dir_entry(mm->indexer, mm->kernel_pd, idx);
        if (!vm_is_entry_present(kpde))
            continue;

        mm->indexer->set_dir_entry(mm->indexer, (page_dir_t)new_pd, idx, kpde);
    }

    // set the recursive reference from PD to itself (this bug took 3 days to find)
    mm->indexer->set_dir_entry(mm->indexer, (page_dir_t)new_pd, 1023, vm_create_page_dir_entry(new_pd, true, true, true));

    *out_pd = (page_dir_t)new_pd;
    return OK;
}

static error_t mm_destroy_address_space(memory_mapper_t *mapper, page_dir_t pd_address) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    ASSERT(pd_address != 0);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    if (pd_address == mm->kernel_pd)
        return ERR_INVALID_ARG;
    if (!vm_is_page_aligned(pd_address))
        return ERR_INVALID_ARG;
    
    for (uint32_t pd_idx = 0u; pd_idx < VM_NUM_ENTRIES; pd_idx++) {
        uint32_t kpde = mm->indexer->get_dir_entry(mm->indexer, mm->kernel_pd, pd_idx);
        if (vm_is_entry_present(kpde))
            continue; // we do not destroy kernel owned (pointed) page tables.
        
        uint32_t pde = mm->indexer->get_dir_entry(mm->indexer, pd_address, pd_idx);
        if (!vm_is_entry_present(pde))
            continue;

        phys_addr_t pt_address = vm_get_entry_address(pde);
        for (uint32_t pt_idx = 0u; pt_idx < VM_NUM_ENTRIES; pt_idx++) {

            uint32_t pte = mm->indexer->get_table_entry(mm->indexer, pd_address, pd_idx, pt_idx);
            if (!vm_is_entry_present(pte))
                continue;
            
            virt_addr_t vaddr = vm_make_virtual_address(pd_idx, pt_idx);
            phys_addr_t paddr = vm_get_entry_address(pte);

            mm->indexer->set_table_entry(mm->indexer, pd_address, pd_idx, pt_idx, 0);
            mm->indexer->invalidate_if_active(mm->indexer, pd_address, vaddr);

            bool is_sw_managed = vm_is_entry_sw_managed_frame(pte);
            if (is_sw_managed) {
                // we only release pages we allocated, not mmio or others
                mm->allocator->release(mm->allocator, paddr, 1);
            }
        }

        mm->indexer->set_dir_entry(mm->indexer, pd_address, pd_idx, 0u);
        mm->allocator->release(mm->allocator, pt_address, 1); // PT pages were definitely allocated
    }

    mm->allocator->release(mm->allocator, pd_address, 1); // PD page was definitely allocated
    return OK;    
}

static error_t ensure_page_table_exists(memory_mapper_private_data_t *mm, page_dir_t pd_addr, uint32_t pd_idx, bool user_accessible) {
    ASSERT(mm != NULL);
    ASSERT(mm->indexer != NULL);
    ASSERT(mm->allocator != NULL);
    ASSERT(mm->phys_ops != NULL);

    uint32_t pd_entry = mm->indexer->get_dir_entry(mm->indexer, pd_addr, pd_idx);
    if (vm_is_entry_present(pd_entry)) {
        // already there, see if we need to lower access level
        if (user_accessible && !vm_is_entry_user_accessible(pd_entry))
            mm->indexer->set_dir_entry(mm->indexer, pd_addr, pd_idx, pd_entry | VM_BIT_USER);
        
        return OK;
    }

    phys_addr_t pt_addr = mm->allocator->allocate(mm->allocator, 1);
    if (pt_addr == 0)
        return ERR_NO_MEMORY;

    mm->phys_ops->clear(mm->phys_ops, pt_addr);

    // PD/PT frames are reclaimed anyway, no need to mark SW_MANAGED
    uint32_t new_pd_entry = vm_create_page_dir_entry((uintptr_t)pt_addr, user_accessible, true, true);

    log_debug("ensure_page_table_exists(): adding new page table at phys 0x%08x in pd_idx=%d, using entry 0x%08x", pt_addr, pd_idx, new_pd_entry);
    mm->indexer->set_dir_entry(mm->indexer, pd_addr, pd_idx, new_pd_entry);
    return OK;
}

static error_t mm_map_anonymous(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    error_t err;

    if (pd_addr == 0 || vaddr == 0 || page_count == 0 || !vm_is_page_aligned(vaddr) || (vm_bits & ~VM_MAP_ANON_ALLOWED_BITS))
        return ERR_INVALID_ARG;

    log_debug("pd_addr=0x%08x, vaddr=0x%08x, page_count=%d, vm_bits=0x%03x", pd_addr, vaddr, page_count, vm_bits);

    // we don't need continuous physical pages, we're flexible
    virt_addr_t curr_vaddr = vaddr;
    for (size_t page_no = 0; page_no < page_count; page_no++) {
        uint32_t pd_idx = vm_page_dir_index(curr_vaddr);
        uint32_t pt_idx = vm_page_table_index(curr_vaddr);

        err = ensure_page_table_exists(mm, pd_addr, pd_idx, (vm_bits & VM_BIT_USER));
        if (err) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return err;
        }

        uint32_t existing = mm->indexer->get_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx);
        if (vm_is_entry_present(existing)) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return ERR_ALREADY_EXISTS;
        }

        phys_addr_t paddr = mm->allocator->allocate(mm->allocator, 1);
        if (paddr == 0) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return ERR_NO_MEMORY;
        }

        mm->phys_ops->clear(mm->phys_ops, paddr);
        uint32_t entry = vm_create_page_table_entry((uintptr_t)paddr, vm_bits | VM_BIT_PRESENT | VM_BIT_ALLOCATOR_MANAGED);

        log_debug("mm_map_anonymous(): adding new entry 0x%08x, at pd[%d].pt[%d]", entry, pd_idx, pt_idx);
        mm->indexer->set_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx, entry);
        mm->indexer->invalidate_if_active(mm->indexer, pd_addr, curr_vaddr);
        curr_vaddr += PAGE_SIZE;
    }

    return OK;
}

static error_t mm_map_fixed(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, phys_addr_t paddr, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    if (pd_addr == 0 || vaddr == 0 || paddr == 0 || page_count == 0 || !vm_is_page_aligned(vaddr) || !vm_is_page_aligned(paddr) || (vm_bits & ~VM_MAP_FIXED_ALLOWED_BITS))
        return ERR_INVALID_ARG;

    virt_addr_t curr_vaddr = vaddr;
    phys_addr_t curr_paddr = paddr;
    error_t err;

    for (size_t page_no = 0; page_no < page_count; page_no++) {
        uint32_t pd_idx = vm_page_dir_index(curr_vaddr);
        uint32_t pt_idx = vm_page_table_index(curr_vaddr);

        err = ensure_page_table_exists(mm, pd_addr, pd_idx, (vm_bits & VM_BIT_USER));
        if (err) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return err;
        }

        uint32_t existing = mm->indexer->get_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx);
        if (vm_is_entry_present(existing)) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return ERR_ALREADY_EXISTS;
        }

        // important: this is *NOT* allocator managed
        uint32_t entry = vm_create_page_table_entry((uintptr_t)curr_paddr, vm_bits | VM_BIT_PRESENT);

        mm->indexer->set_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx, entry);
        mm->indexer->invalidate_if_active(mm->indexer, pd_addr, curr_vaddr);

        curr_vaddr += PAGE_SIZE;
        curr_paddr += PAGE_SIZE;
    }

    return OK;
}

static error_t mm_map_pages(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, const phys_addr_t *paddr_array, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    if (pd_addr == 0 || vaddr == 0 || paddr_array == NULL || page_count == 0 || !vm_is_page_aligned(vaddr) || (vm_bits & ~VM_MAP_PAGES_ALLOWED_BITS))
        return ERR_INVALID_ARG;
    
    virt_addr_t curr_vaddr = vaddr;
    error_t err;

    for (size_t page_no = 0; page_no < page_count; page_no++) {
        uint32_t pd_idx = vm_page_dir_index(curr_vaddr);
        uint32_t pt_idx = vm_page_table_index(curr_vaddr);

        err = ensure_page_table_exists(mm, pd_addr, pd_idx, (vm_bits & VM_BIT_USER));
        if (err) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return err;
        }

        uint32_t existing = mm->indexer->get_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx);
        if (vm_is_entry_present(existing)) {
            if (page_no > 0) mapper->unmap(mapper, pd_addr, vaddr, page_no);
            return ERR_ALREADY_EXISTS;
        }

        // important: this is *NOT* allocator managed
        uint32_t entry = vm_create_page_table_entry((uintptr_t)paddr_array[page_no], vm_bits | VM_BIT_PRESENT);

        mm->indexer->set_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx, entry);
        mm->indexer->invalidate_if_active(mm->indexer, pd_addr, curr_vaddr);

        curr_vaddr += PAGE_SIZE;
    }
    
    return OK;
}

static error_t mm_map_file(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count, void *vfs_node, size_t file_offset, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    return ERR_NOT_IMPLEMENTED;
}

static error_t mm_unmap(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    if (pd_addr == 0 || vaddr == 0 || !vm_is_page_aligned(vaddr) || page_count == 0)
        return ERR_INVALID_ARG;

    virt_addr_t curr_vaddr = vaddr;
    for (size_t page_no = 0; page_no < page_count; page_no++) {
        uint32_t pd_idx = (uint32_t)vm_page_dir_index(curr_vaddr);
        uint32_t pt_idx = (uint32_t)vm_page_table_index(curr_vaddr);

        uint32_t pde = mm->indexer->get_dir_entry(mm->indexer, pd_addr, pd_idx);
        if (!vm_is_entry_present(pde)) {
            curr_vaddr += PAGE_SIZE;
            continue;
        }

        uint32_t pte = mm->indexer->get_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx);
        if (!vm_is_entry_present(pte)) {
            curr_vaddr += PAGE_SIZE;
            continue;
        }

        phys_addr_t paddr = vm_get_entry_address(pte);
        bool is_sw_managed = vm_is_entry_sw_managed_frame(pte);

        mm->indexer->set_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx, 0);
        mm->indexer->invalidate_if_active(mm->indexer, pd_addr, curr_vaddr);

        if (is_sw_managed) {
            mm->allocator->release(mm->allocator, paddr, 1);
        }

        curr_vaddr += PAGE_SIZE;
    }

    return OK;
}

static phys_addr_t mm_resolve(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;

    if (pd_addr == 0 || mm->phys_ops == NULL)
        return 0;

    uint32_t pd_idx = (vaddr >> 22) & VM_1024_INDEX_MASK;
    uint32_t pt_idx = (vaddr >> 12) & VM_1024_INDEX_MASK;

    uint32_t pde = mm->phys_ops->get_entry(mm->phys_ops, (phys_addr_t)pd_addr, pd_idx);
    if (!(pde & VM_BIT_PRESENT))
        return 0; // not mapped

    phys_addr_t pt_phys = (phys_addr_t)(pde & VM_ADDR_MASK);
    uint32_t pte = mm->phys_ops->get_entry(mm->phys_ops, (phys_addr_t)pt_phys, pt_idx);
    if (!(pte & VM_BIT_PRESENT))
        return 0; // not mapped

    return (phys_addr_t)((pte & VM_ADDR_MASK) | (vaddr & VM_4K_MASK));
}

static void mm_format_memory_mapping(memory_mapper_t *mapper, page_dir_t pd_addr, log_write_stream_t *stream) {
    if (!mapper || !stream || pd_addr == 0)
        return;
    memory_mapper_private_data_t *mm = mapper->private_data;
    if (!mm || !mm->phys_ops)
        return;

    uint32_t pde_table[VM_NUM_ENTRIES];
    mm->phys_ops->read(mm->phys_ops, (phys_addr_t)pd_addr, 0, pde_table, sizeof(pde_table));

    for (uint32_t pd_idx = 0; pd_idx < VM_NUM_ENTRIES; pd_idx++) {
        uint32_t pde = pde_table[pd_idx];
        if (!(pde & VM_BIT_PRESENT)) {
            if ((pde & VM_BIT_RW) || (pde & VM_BIT_USER)) { stream->printf(stream, "    (pd[%d] not present, but bits RW=%d, US=%d)", pd_idx, (pde & VM_BIT_RW)?1:0, (pde & VM_BIT_USER)?1:0); }
            continue;
        }

        uint32_t pd_flags = pde & ~(VM_ADDR_MASK | VM_DYNAMIC_STATUS_BITS);
        uint32_t pt_paddr = pde & VM_ADDR_MASK;
        uint32_t pt_table[VM_NUM_ENTRIES];
        mm->phys_ops->read(mm->phys_ops, (phys_addr_t)pt_paddr, 0, pt_table, sizeof(pt_table));

        for (uint32_t pt_idx = 0; pt_idx < VM_NUM_ENTRIES; pt_idx++) {
            uint32_t pte = pt_table[pt_idx];
            if (!(pte & VM_BIT_PRESENT)) {
                if ((pte & VM_BIT_RW) || (pte & VM_BIT_USER)) { stream->printf(stream, "    (pd[%d].pt[%d] not present, but bits RW=%d, US=%d)", pd_idx, pt_idx, (pte & VM_BIT_RW)?1:0, (pte & VM_BIT_USER)?1:0); }
                continue;
            }

            uint32_t range_start_idx = pt_idx;
            uint32_t range_pt_flags = pte & ~(VM_ADDR_MASK | VM_DYNAMIC_STATUS_BITS);
            uint32_t expected_phys = pte & VM_ADDR_MASK;
            uint32_t range_phys_start = expected_phys;

            // find end of range
            while (pt_idx < VM_NUM_ENTRIES) {
                uint32_t pte2 = pt_table[pt_idx];
                uint32_t curr_paddr = pte2 & VM_ADDR_MASK;
                uint32_t curr_pt_flags = pte2 & ~(VM_ADDR_MASK | VM_DYNAMIC_STATUS_BITS);

                if (!(pte2 & VM_BIT_PRESENT) || curr_pt_flags != range_pt_flags || curr_paddr != expected_phys)
                    break;

                expected_phys += VM_PAGE_SIZE;
                pt_idx++;
            }

            uint32_t page_count = pt_idx - range_start_idx;
            uint32_t vaddr_start = (pd_idx << 22) | ((range_start_idx & VM_1024_INDEX_MASK) << 12);
            uint32_t vaddr_end = vaddr_start + (page_count * VM_PAGE_SIZE);

            stream->printf(
                stream,
                "    virt 0x%08x..0x%08x -> phys 0x%08x  %4u pages  PT:%c%c%c%c%c%c%c%c%c%c  PD:%c%c%c%c%c%c%c%c%c%c  PDE:0x%08x",
                vaddr_start,
                vaddr_end,
                range_phys_start,
                page_count,

                (range_pt_flags & VM_BIT_ALLOCATOR_MANAGED) ? 'M' : '-',
                (range_pt_flags & VM_BIT_GLOBAL) ? 'G' : '-',
                (range_pt_flags & VM_BIT_PAT) ? 'P' : '-',
                (range_pt_flags & VM_BIT_DIRTY) ? 'D' : 'x',
                (range_pt_flags & VM_BIT_ACCESSED) ? 'A' : 'x',
                (range_pt_flags & VM_BIT_CACHE_DISABLE) ? 'C' : '-',
                (range_pt_flags & VM_BIT_PWT) ? 'W' : '-',
                (range_pt_flags & VM_BIT_USER) ? 'U' : '-',
                (range_pt_flags & VM_BIT_RW) ? 'W' : '-',
                (range_pt_flags & VM_BIT_PRESENT) ? 'P' : '-',

                (pd_flags & VM_BIT_ALLOCATOR_MANAGED) ? 'M' : '-',
                (pd_flags & VM_BIT_GLOBAL) ? 'G' : '-',
                (pd_flags & VM_BIT_PAT) ? 'P' : '-',
                (pd_flags & VM_BIT_DIRTY) ? 'D' : 'x',
                (pd_flags & VM_BIT_ACCESSED) ? 'A' : 'x',
                (pd_flags & VM_BIT_CACHE_DISABLE) ? 'C' : '-',
                (pd_flags & VM_BIT_PWT) ? 'W' : '-',
                (pd_flags & VM_BIT_USER) ? 'U' : '-',
                (pd_flags & VM_BIT_RW) ? 'W' : '-',
                (pd_flags & VM_BIT_PRESENT) ? 'P' : '-',

                ((pde & VM_ADDR_MASK))
            );
        }
    }
}

static void mm_format_region_mapping(memory_mapper_t *mapper, page_dir_t pd_addr, mem_region_t *region, log_write_stream_t *stream) {
    // for the whole region, without skipping.
    if (!mapper || !stream || pd_addr == 0)
        return;
    memory_mapper_private_data_t *mm = mapper->private_data;
    if (!mm || !mm->phys_ops)
        return;

    virt_addr_t vaddr_begin = region->address;
    virt_addr_t vaddr_end = region->address + region->size;

    uint32_t pd_idx_begin = vm_page_dir_index(vaddr_begin);
    uint32_t pd_idx_end = vm_page_dir_index(vaddr_end) + 1;
    for (uint32_t pd_idx = pd_idx_begin; pd_idx < pd_idx_end; pd_idx++) {
        uint32_t pde = mm->phys_ops->get_entry(mm->phys_ops, pd_addr, pd_idx);
        uint32_t pd_flags = pde & ~VM_ADDR_MASK;
        phys_addr_t pt_addr = (pde & VM_ADDR_MASK);

        // we still need to group similar PTEs
        for (uint32_t pt_idx = 0; pt_idx < VM_NUM_ENTRIES; pt_idx++) {
            virt_addr_t vaddr = vm_make_virtual_address(pd_idx, pt_idx);
            if (vaddr < vaddr_begin || vaddr >= vaddr_end) continue;

            uint32_t pte = mm->phys_ops->get_entry(mm->phys_ops, pt_addr, pt_idx);
            uint32_t range_paddr_begin = pte & VM_ADDR_MASK;
            uint32_t range_paddr_end = range_paddr_begin + PAGE_SIZE;
            uint32_t range_flags = pte & ~VM_ADDR_MASK;

            // as long as flags and mappings are as expected, expand range
            while (pt_idx < VM_NUM_ENTRIES - 1) {
                uint32_t next_pte = mm->phys_ops->get_entry(mm->phys_ops, pt_addr, pt_idx + 1);

                uint32_t next_paddr = next_pte & VM_ADDR_MASK;
                uint32_t next_flags = next_pte & ~VM_ADDR_MASK;
                if (next_paddr != range_paddr_end || next_flags != range_flags)
                    break; // this next entry not part of this group

                range_paddr_end = next_paddr + PAGE_SIZE;
                pt_idx++;
            }

            stream->printf(stream, "    virt 0x%08x..0x%08x -> phys 0x%08x..0x%08x  %4d pages  PT %c%c%c%c%c%c%c%c%c%c  PD %c%c%c%c%c%c%c%c%c%c",
                vaddr, 
                vaddr + (range_paddr_end - range_paddr_begin),
                range_paddr_begin,
                range_paddr_end,
                (range_paddr_end - range_paddr_begin) / PAGE_SIZE,

                (range_flags & VM_BIT_ALLOCATOR_MANAGED) ? 'M' : '-',
                (range_flags & VM_BIT_GLOBAL) ? 'G' : '-',
                (range_flags & VM_BIT_PAT) ? 'P' : '-',
                (range_flags & VM_BIT_DIRTY) ? 'D' : '-',
                (range_flags & VM_BIT_ACCESSED) ? 'A' : '-',
                (range_flags & VM_BIT_CACHE_DISABLE) ? 'C' : '-',
                (range_flags & VM_BIT_PWT) ? 'W' : '-',
                (range_flags & VM_BIT_USER) ? 'U' : '-',
                (range_flags & VM_BIT_RW) ? 'W' : '-',
                (range_flags & VM_BIT_PRESENT) ? 'P' : '-',

                (pd_flags & VM_BIT_ALLOCATOR_MANAGED) ? 'M' : '-',
                (pd_flags & VM_BIT_GLOBAL) ? 'G' : '-',
                (pd_flags & VM_BIT_PAT) ? 'P' : '-',
                (pd_flags & VM_BIT_DIRTY) ? 'D' : '-',
                (pd_flags & VM_BIT_ACCESSED) ? 'A' : '-',
                (pd_flags & VM_BIT_CACHE_DISABLE) ? 'C' : '-',
                (pd_flags & VM_BIT_PWT) ? 'W' : '-',
                (pd_flags & VM_BIT_USER) ? 'U' : '-',
                (pd_flags & VM_BIT_RW) ? 'W' : '-',
                (pd_flags & VM_BIT_PRESENT) ? 'P' : '-'
            );
        }
    }
}

static error_t mm_handle_page_fault(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t fault_vaddr, uint32_t fault_err_code) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    return ERR_NOT_IMPLEMENTED;
}


memory_mapper_t *create_memory_mapper(
    page_allocator_t *page_alloc,
    page_table_access_t *pt_access,
    physical_page_ops_t *phys_ops,
    page_dir_t kernel_pd
) {
    ASSERT(page_alloc != NULL);
    ASSERT(pt_access != NULL);
    ASSERT(phys_ops != NULL);
    ASSERT(kernel_pd != 0);
    ASSERT(is_4k_aligned((phys_addr_t)kernel_pd));

    mapper_data.allocator = page_alloc;
    mapper_data.indexer = pt_access;
    mapper_data.phys_ops = phys_ops;
    mapper_data.kernel_pd = kernel_pd;

    mapper_instance.create_address_space = mm_create_address_space;
    mapper_instance.destroy_address_space = mm_destroy_address_space;
    mapper_instance.map_anonymous = mm_map_anonymous;
    mapper_instance.map_fixed = mm_map_fixed;
    mapper_instance.map_pages = mm_map_pages;
    mapper_instance.map_file = mm_map_file;
    mapper_instance.unmap = mm_unmap;
    mapper_instance.resolve = mm_resolve;
    mapper_instance.handle_page_fault = mm_handle_page_fault;
    mapper_instance.format_memory_mapping = mm_format_memory_mapping;
    mapper_instance.format_region_mapping = mm_format_region_mapping;
    mapper_instance.private_data = &mapper_data;

    return &mapper_instance;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS
#include "memory_mapper_mocks.inc.c"


#define TEST_KERNEL_PD_ADDR      0x00100000u
#define TEST_ALLOC_BASE_ADDR     0x00200000u
#define TEST_KERNEL_PDE_IDX      768u
#define TEST_USER_PDE_IDX        10u
#define TEST_KERNEL_PT_PADDR     0x00101000u

static void test_mm_create_address_space_copies_kernel_pdes(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    // Seed kernel_pd with one present kernel PDE and one non-present PDE
    uint32_t kernel_pde = vm_create_page_dir_entry(TEST_KERNEL_PT_PADDR, false, true, true);
    mock_pt.iface.set_dir_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, TEST_KERNEL_PDE_IDX, kernel_pde);
    mock_pt.iface.set_dir_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, TEST_USER_PDE_IDX, 0);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    page_dir_t new_pd = 0u;
    error_t err = mm_create_address_space(mm, &new_pd);

    ASSERT(err == OK);
    ASSERT(new_pd == TEST_ALLOC_BASE_ADDR);
    ASSERT(mock_alloc.alloc_count == 1);
    ASSERT(mock_phys.clear_count == 1);
    ASSERT(mock_phys.last_cleared_addr == TEST_ALLOC_BASE_ADDR);

    uint32_t copied_kernel_pde = mock_pt.iface.get_dir_entry(&mock_pt.iface, new_pd, TEST_KERNEL_PDE_IDX);
    uint32_t copied_user_pde = mock_pt.iface.get_dir_entry(&mock_pt.iface, new_pd, TEST_USER_PDE_IDX);

    ASSERT(copied_kernel_pde == kernel_pde);
    ASSERT(!vm_is_entry_present(copied_user_pde));
}

static void test_mm_create_address_space_fails_when_alloc_fails(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_alloc.fail_on_alloc_num = 1u;
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    page_dir_t new_pd = TEST_KERNEL_PD_ADDR;
    error_t err = mm_create_address_space(mm, &new_pd);

    ASSERT(err != OK);
    ASSERT(new_pd == TEST_KERNEL_PD_ADDR);
    ASSERT(mock_phys.clear_count == 0u);
}

static void test_mm_map_anonymous_maps_page_and_sets_flags(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    // Virtual address in PDE index 1, PTE index 2 -> 0x00402000
    virt_addr_t vaddr = vm_make_virtual_address(1, 2);

    error_t err = mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, vaddr, 1, VM_BIT_RW | VM_BIT_USER);

    ASSERT(err == OK);
    ASSERT(mock_alloc.alloc_count >= 1u);

    uint32_t pde = mock_pt.iface.get_dir_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u);
    ASSERT(vm_is_entry_present(pde));

    uint32_t pte = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u, 2u);
    ASSERT(vm_is_entry_present(pte));
    ASSERT((pte & VM_BIT_RW) != 0u);
    ASSERT((pte & VM_BIT_USER) != 0u);
}

static void test_mm_unmap_clears_pte_and_invalidates(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    virt_addr_t vaddr = vm_make_virtual_address(1, 2);
    error_t err;

    err = mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, vaddr, 1, VM_BIT_RW);
    ASSERT(!err);

    err = mm_unmap(mm, TEST_KERNEL_PD_ADDR, vaddr, 1);
    ASSERT(!err);

    uint32_t pte_after = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u, 2u);
    ASSERT(vm_is_entry_present(pte_after) == false);
}

static void test_mm_map_anonymous_spans_page_table_boundary(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    /* Last PTE (index 1023) of PDE index 1 -> 0x007FF000 */
    virt_addr_t start_vaddr = vm_make_virtual_address(1, 1023);
    uint32_t vm_bits = VM_BIT_RW | VM_BIT_USER;

    error_t err = mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, start_vaddr, 2u, vm_bits);

    ASSERT(err == OK);

    uint32_t pde1 = mock_pt.iface.get_dir_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u);
    uint32_t pde2 = mock_pt.iface.get_dir_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 2u);
    ASSERT((pde1 & VM_BIT_PRESENT) != 0u);
    ASSERT((pde2 & VM_BIT_PRESENT) != 0u);

    uint32_t pte_first = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u, 1023u);
    uint32_t pte_second = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 2u, 0u);

    ASSERT((pte_first & VM_BIT_PRESENT) != 0u);
    ASSERT((pte_first & VM_BIT_RW) != 0u);
    ASSERT((pte_first & VM_BIT_USER) != 0u);
    ASSERT((pte_first & VM_BIT_ALLOCATOR_MANAGED) != 0u);

    ASSERT((pte_second & VM_BIT_PRESENT) != 0u);
    ASSERT((pte_second & VM_BIT_RW) != 0u);
    ASSERT((pte_second & VM_BIT_USER) != 0u);
    ASSERT((pte_second & VM_BIT_ALLOCATOR_MANAGED) != 0u);
}

static void test_mm_map_anonymous_respects_ro_kernel_and_rw_user_bits(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    virt_addr_t ro_kernel_vaddr = vm_make_virtual_address(1, 0);
    virt_addr_t rw_user_vaddr   = vm_make_virtual_address(1, 1);

    ASSERT(mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, ro_kernel_vaddr, 1u, 0u) == OK);
    ASSERT(mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, rw_user_vaddr, 1u, VM_BIT_RW | VM_BIT_USER) == OK);

    uint32_t ro_pte = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u, 0u);
    uint32_t rw_pte = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 1u, 1u);

    ASSERT((ro_pte & VM_BIT_PRESENT) != 0u);
    ASSERT((ro_pte & VM_BIT_RW) == 0u);
    ASSERT((ro_pte & VM_BIT_USER) == 0u);
    ASSERT((ro_pte & VM_BIT_ALLOCATOR_MANAGED) != 0u);

    ASSERT((rw_pte & VM_BIT_PRESENT) != 0u);
    ASSERT((rw_pte & VM_BIT_RW) != 0u);
    ASSERT((rw_pte & VM_BIT_USER) != 0u);
    ASSERT((rw_pte & VM_BIT_ALLOCATOR_MANAGED) != 0u);
}

static void test_mm_map_anonymous_clears_allocated_data_frame(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    uint32_t clears_before = mock_phys.clear_count;
    virt_addr_t vaddr = vm_make_virtual_address(1, 4);

    ASSERT(mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, vaddr, 1u, VM_BIT_RW) == OK);
    ASSERT(mock_phys.clear_count > clears_before);
}

static void test_mm_map_anonymous_fails_on_later_frame_alloc(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_alloc.fail_on_alloc_num = 3u;
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    virt_addr_t vaddr = (1u << 22) | (0u << 12);
    error_t err = mm_map_anonymous(mm, TEST_KERNEL_PD_ADDR, vaddr, 2u, VM_BIT_RW);

    ASSERT(err != OK);
}

static void test_mm_map_pages_happy_path(void) {
    mock_page_table_access_t pta;
    mock_physical_page_ops_t phys_ops;
    mock_page_allocator_t page_alloc;

    mock_page_table_access_init(&pta);
    mock_physical_page_ops_init(&phys_ops);
    mock_page_allocator_init(&page_alloc, 0x01000000u);

    page_dir_t pd = 0x00090000u;

    memory_mapper_private_data_t mm = {
        .allocator = &page_alloc.iface,
        .indexer = &pta.iface,
        .phys_ops = &phys_ops.iface,
        .kernel_pd = pd,
    };

    memory_mapper_t mapper = {
        .private_data = &mm,
        .map_pages = mm_map_pages,
    };

    virt_addr_t vaddr = 0x30000000u;
    phys_addr_t frames[3] = { 0x00500000u, 0x00123000u, 0x009ab000u };

    ASSERT(mapper.map_pages(&mapper, pd, vaddr, frames, 3, VM_BIT_USER | VM_BIT_RW) == OK);

    for (size_t i = 0; i < 3; i++) {
        virt_addr_t page_va = vaddr + (virt_addr_t)(i * PAGE_SIZE);
        uint32_t pd_idx = vm_page_dir_index(page_va);
        uint32_t pt_idx = vm_page_table_index(page_va);
        uint32_t pte = pta.iface.get_table_entry(&pta.iface, pd, pd_idx, pt_idx);

        ASSERT((pte & ~0xFFFu) == frames[i]);
        ASSERT((pte & VM_BIT_PRESENT) != 0);
        ASSERT((pte & VM_BIT_USER) != 0);
        ASSERT((pte & VM_BIT_RW) != 0);
    }
}

static void test_mm_unmap_handles_unmapped_vaddr(void) {
    mock_page_allocator_t mock_alloc;
    mock_page_table_access_t mock_pt;
    mock_physical_page_ops_t mock_phys;

    mock_page_allocator_init(&mock_alloc, TEST_ALLOC_BASE_ADDR);
    mock_page_table_access_init(&mock_pt);
    mock_physical_page_ops_init(&mock_phys);

    memory_mapper_t *mm = create_memory_mapper(&mock_alloc.iface, &mock_pt.iface, &mock_phys.iface, TEST_KERNEL_PD_ADDR);
    ASSERT(mm != NULL);

    virt_addr_t unmapped_vaddr = (3u << 22) | (5u << 12);
    error_t err = mm_unmap(mm, TEST_KERNEL_PD_ADDR, unmapped_vaddr, 1);

    ASSERT(err == OK);
    uint32_t pte = mock_pt.iface.get_table_entry(&mock_pt.iface, TEST_KERNEL_PD_ADDR, 3, 5);
    ASSERT((pte & VM_BIT_PRESENT) == 0);
}

void memory_mapper_unit_tests() {
    log_info("Running memory_mapper unit tests...");

    RUN_TEST(test_mm_create_address_space_copies_kernel_pdes);
    RUN_TEST(test_mm_create_address_space_fails_when_alloc_fails);
    RUN_TEST(test_mm_map_anonymous_maps_page_and_sets_flags);
    RUN_TEST(test_mm_unmap_clears_pte_and_invalidates);
    RUN_TEST(test_mm_map_anonymous_spans_page_table_boundary);
    RUN_TEST(test_mm_map_anonymous_respects_ro_kernel_and_rw_user_bits);
    RUN_TEST(test_mm_map_anonymous_clears_allocated_data_frame);
    RUN_TEST(test_mm_map_anonymous_fails_on_later_frame_alloc);
    RUN_TEST(test_mm_unmap_handles_unmapped_vaddr);
}

#endif // INCLUDE_UNIT_TESTS
