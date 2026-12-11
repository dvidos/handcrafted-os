#include "../../include/ctypes.h"
#include "vm_bits.h"
#include "page_table_access.h"
#include "physical_page_ops.h"
#include "paging_control.h"
#include "recursive_map_window.h"
#include "../physical/page_allocator.h"
#include "../../klib/string.h"

// included in memory_mapper.c for unit tests only

#define MOCK_PD_SLOTS 8u
#define MOCK_PT_SLOTS 32u


typedef struct mock_page_table_access {
    page_table_access_t iface;
    page_dir_t pd_addrs[MOCK_PD_SLOTS];
    uint32_t pds[MOCK_PD_SLOTS][VM_NUM_ENTRIES];
    phys_addr_t pt_addrs[MOCK_PT_SLOTS];
    uint32_t pts[MOCK_PT_SLOTS][VM_NUM_ENTRIES];
    uint32_t next_pt_slot;
    uint32_t invalidate_count;
    virt_addr_t last_invalidated_vaddr;
    page_dir_t last_invalidated_pd;
} mock_page_table_access_t;

typedef struct mock_physical_page_ops {
    physical_page_ops_t iface;
    uint32_t clear_count;
    phys_addr_t last_cleared_addr;
} mock_physical_page_ops_t;

typedef struct mock_paging_control {
    paging_control_t iface;
    page_dir_t active_pd;
    uint32_t flush_count;
    virt_addr_t last_flushed_vaddr;
} mock_paging_control_t;

typedef struct mock_recursive_map_window {
    recursive_map_window_t iface;
    uint32_t acquire_count;
    uint32_t release_count;
    phys_addr_t last_acquired_paddr;
} mock_recursive_map_window_t;

typedef struct mock_page_allocator {
    page_allocator_t iface;
    phys_addr_t next_addr;
    uint32_t alloc_count;
    uint32_t release_count;
    uint32_t fail_on_alloc_num; /* 0 = never fail; N = fail on Nth call */
    phys_addr_t last_released_addr;
    size_t last_released_pages;
} mock_page_allocator_t;

static uint32_t mock_find_or_assign_pd_slot(mock_page_table_access_t *m, page_dir_t pd) {
    for (uint32_t i = 0u; i < MOCK_PD_SLOTS; i++) {
        if (m->pd_addrs[i] == pd)
            return i;
    }
    for (uint32_t i = 0u; i < MOCK_PD_SLOTS; i++) {
        if (m->pd_addrs[i] == 0) {
            m->pd_addrs[i] = pd;
            return i;
        }
    }
    ASSERT(false);
    return 0u;
}

static uint32_t mock_find_or_assign_pt_slot(mock_page_table_access_t *m, phys_addr_t pt_addr) {
    for (uint32_t i = 0u; i < MOCK_PT_SLOTS; i++) {
        if (m->pt_addrs[i] == pt_addr)
            return i;
    }
    ASSERT(m->next_pt_slot < MOCK_PT_SLOTS);
    uint32_t slot = m->next_pt_slot++;
    m->pt_addrs[slot] = pt_addr;
    return slot;
}

static uint32_t mock_page_table_access_get_dir_entry(page_table_access_t *self,
                                                   page_dir_t pd,
                                                   uint32_t pd_idx) {
    ASSERT(self != NULL);
    ASSERT(pd_idx < VM_NUM_ENTRIES);
    mock_page_table_access_t *m = (mock_page_table_access_t *)self;
    uint32_t pd_slot = mock_find_or_assign_pd_slot(m, pd);
    return m->pds[pd_slot][pd_idx];
}

static void mock_page_table_access_set_dir_entry(page_table_access_t *self,
                                                 page_dir_t pd,
                                                 uint32_t pd_idx,
                                                 uint32_t val) {
    ASSERT(self != NULL);
    ASSERT(pd_idx < VM_NUM_ENTRIES);
    mock_page_table_access_t *m = (mock_page_table_access_t *)self;
    uint32_t pd_slot = mock_find_or_assign_pd_slot(m, pd);
    m->pds[pd_slot][pd_idx] = val;
}

static uint32_t mock_page_table_access_get_table_entry(page_table_access_t *self,
                                                     page_dir_t pd,
                                                     uint32_t pd_idx,
                                                     uint32_t pt_idx) {
    ASSERT(self != NULL);
    ASSERT(pd_idx < VM_NUM_ENTRIES && pt_idx < VM_NUM_ENTRIES);
    mock_page_table_access_t *m = (mock_page_table_access_t *)self;
    uint32_t pd_slot = mock_find_or_assign_pd_slot(m, pd);
    uint32_t pde = m->pds[pd_slot][pd_idx];
    if (!vm_is_entry_present(pde))
        return 0u;
    uint32_t pt_slot = mock_find_or_assign_pt_slot(m, vm_get_entry_address(pde));
    return m->pts[pt_slot][pt_idx];
}

static void mock_page_table_access_set_table_entry(page_table_access_t *self,
                                                   page_dir_t pd,
                                                   uint32_t pd_idx,
                                                   uint32_t pt_idx,
                                                   uint32_t val) {
    ASSERT(self != NULL);
    ASSERT(pd_idx < VM_NUM_ENTRIES && pt_idx < VM_NUM_ENTRIES);
    mock_page_table_access_t *m = (mock_page_table_access_t *)self;
    uint32_t pd_slot = mock_find_or_assign_pd_slot(m, pd);
    uint32_t pde = m->pds[pd_slot][pd_idx];
    ASSERT(vm_is_entry_present(pde));
    uint32_t pt_slot = mock_find_or_assign_pt_slot(m, vm_get_entry_address(pde));
    m->pts[pt_slot][pt_idx] = val;
}

static void mock_page_table_access_invalidate_if_active(page_table_access_t *self,
                                                        page_dir_t pd,
                                                        virt_addr_t vaddr) {
    ASSERT(self != NULL);
    mock_page_table_access_t *m = (mock_page_table_access_t *)self;
    m->invalidate_count++;
    m->last_invalidated_pd = pd;
    m->last_invalidated_vaddr = vaddr;
}

static void mock_physical_page_ops_clear(physical_page_ops_t *self, phys_addr_t addr) {
    ASSERT(self != NULL);
    mock_physical_page_ops_t *m = (mock_physical_page_ops_t *)self;
    m->clear_count++;
    m->last_cleared_addr = addr;
}

static void mock_paging_control_invalidate_page(paging_control_t *self, virt_addr_t vaddr) {
    ASSERT(self != NULL);
    mock_paging_control_t *m = (mock_paging_control_t *)self;
    m->flush_count++;
    m->last_flushed_vaddr = vaddr;
}

static void *mock_recursive_map_window_acquire(recursive_map_window_t *self, phys_addr_t paddr) {
    ASSERT(self != NULL);
    mock_recursive_map_window_t *m = (mock_recursive_map_window_t *)self;
    m->acquire_count++;
    m->last_acquired_paddr = paddr;
    return (void *)(uintptr_t)paddr;
}

static void mock_recursive_map_window_release(recursive_map_window_t *self, void *win) {
    ASSERT(self != NULL);
    (void)win;
    mock_recursive_map_window_t *m = (mock_recursive_map_window_t *)self;
    m->release_count++;
}

static phys_addr_t mock_page_allocator_allocate(page_allocator_t *self, size_t num_pages) {
    ASSERT(self != NULL);
    mock_page_allocator_t *m = (mock_page_allocator_t *)self;
    if (num_pages == 0u)
        return 0u;
    m->alloc_count++;
    if (m->fail_on_alloc_num > 0u && m->alloc_count == m->fail_on_alloc_num)
        return 0u;
    phys_addr_t addr = m->next_addr;
    m->next_addr += (phys_addr_t)(num_pages * PAGE_SIZE);
    return addr;
}

static error_t mock_page_allocator_release(page_allocator_t *self, phys_addr_t addr, size_t num_pages) {
    ASSERT(self != NULL);
    mock_page_allocator_t *m = (mock_page_allocator_t *)self;
    m->release_count++;
    m->last_released_addr = addr;
    m->last_released_pages = num_pages;
    return OK;
}

static void mock_page_table_access_init(mock_page_table_access_t *m) {
    ASSERT(m != NULL);
    memset(m, 0, sizeof(*m));
    m->iface.get_dir_entry = mock_page_table_access_get_dir_entry;
    m->iface.set_dir_entry = mock_page_table_access_set_dir_entry;
    m->iface.get_table_entry = mock_page_table_access_get_table_entry;
    m->iface.set_table_entry = mock_page_table_access_set_table_entry;
    m->iface.invalidate_if_active = mock_page_table_access_invalidate_if_active;
}

static void mock_physical_page_ops_init(mock_physical_page_ops_t *m) {
    ASSERT(m != NULL);
    memset(m, 0, sizeof(*m));
    m->iface.clear = mock_physical_page_ops_clear;
}

static void mock_paging_control_init(mock_paging_control_t *m, page_dir_t initial_pd) {
    ASSERT(m != NULL);
    memset(m, 0, sizeof(*m));
    m->active_pd = initial_pd;
    m->iface.invalidate_page = mock_paging_control_invalidate_page;
}

static void mock_recursive_map_window_init(mock_recursive_map_window_t *m) {
    ASSERT(m != NULL);
    memset(m, 0, sizeof(*m));
    // m->iface.acquire = mock_recursive_map_window_acquire;
    // m->iface.release = mock_recursive_map_window_release;
}

static void mock_page_allocator_init(mock_page_allocator_t *m, phys_addr_t base_addr) {
    ASSERT(m != NULL);
    memset(m, 0, sizeof(*m));
    m->next_addr = base_addr;
    m->iface.allocate = mock_page_allocator_allocate;
    m->iface.release = mock_page_allocator_release;
}

