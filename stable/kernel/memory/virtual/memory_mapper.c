#include "memory_mapper.h"
#include "../../utils/assert.h"
#include "../../include/macros.h"
#include "../../logger/logger.h"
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

    // PD/PT frames are reclained anyway, no need to mark SW_MANAGED
    uint32_t new_pd_entry = vm_create_page_dir_entry((uintptr_t)pt_addr, user_accessible, true, true);
    mm->indexer->set_dir_entry(mm->indexer, pd_addr, pd_idx, new_pd_entry);
    return OK;
}

static error_t mm_map_anonymous(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    error_t err;

    if (pd_addr == 0 || vaddr == 0 || page_count == 0 || !vm_is_page_aligned(vaddr) || (vm_bits & ~VM_MAP_ANON_ALLOWED_BITS))
        return ERR_INVALID_ARG;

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
        uint32_t entry = vm_create_page_table_entry((uintptr_t)paddr, vm_bits | VM_BIT_PRESENT | VM_ALLOCATOR_MANAGED);

        mm->indexer->set_table_entry(mm->indexer, pd_addr, pd_idx, pt_idx, entry);
        mm->indexer->invalidate_if_active(mm->indexer, pd_addr, curr_vaddr);
        curr_vaddr += PAGE_SIZE;
    }

    return OK;
}

static error_t mm_map_fixed(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, phys_addr_t paddr, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    return ERR_NOT_IMPLEMENTED;
}

static error_t mm_map_shared(memory_mapper_t *mapper, page_dir_t src_pd, virt_addr_t src_vaddr, page_dir_t dst_pd, virt_addr_t dst_vaddr, size_t page_count, uint32_t vm_bits) {
    ASSERT(mapper != NULL && mapper->private_data != NULL);
    memory_mapper_private_data_t *mm = (memory_mapper_private_data_t *)mapper->private_data;
    return ERR_NOT_IMPLEMENTED;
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
    return 0;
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
    mapper_instance.map_shared = mm_map_shared;
    mapper_instance.map_file = mm_map_file;
    mapper_instance.unmap = mm_unmap;
    mapper_instance.resolve = mm_resolve;
    mapper_instance.handle_page_fault = mm_handle_page_fault;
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
    ASSERT((pte_first & VM_ALLOCATOR_MANAGED) != 0u);

    ASSERT((pte_second & VM_BIT_PRESENT) != 0u);
    ASSERT((pte_second & VM_BIT_RW) != 0u);
    ASSERT((pte_second & VM_BIT_USER) != 0u);
    ASSERT((pte_second & VM_ALLOCATOR_MANAGED) != 0u);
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
    ASSERT((ro_pte & VM_ALLOCATOR_MANAGED) != 0u);

    ASSERT((rw_pte & VM_BIT_PRESENT) != 0u);
    ASSERT((rw_pte & VM_BIT_RW) != 0u);
    ASSERT((rw_pte & VM_BIT_USER) != 0u);
    ASSERT((rw_pte & VM_ALLOCATOR_MANAGED) != 0u);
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
