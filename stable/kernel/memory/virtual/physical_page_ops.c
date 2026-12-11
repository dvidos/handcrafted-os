#include "physical_page_ops.h"
#include "../../utils/assert.h"
#include "../../include/macros.h"
#include "../../klib/string.h"
#include "../../logger/logger.h"

MODULE("PHPG_OPS", LOG_LEVEL_ERROR);


#define PHYS_PAGE_SIZE      4096u
#define PHYS_PAGE_ENTRIES   1024
#define PTE_PRESENT        0x001u
#define PTE_WRITABLE       0x002u


typedef struct physical_page_private_data {
    recursive_map_window_t *rmw;
    paging_control_t *paging_ctrl;

    virt_addr_t work_vaddr_a;
    virt_addr_t work_vaddr_b;
} physical_page_private_data_t;

static physical_page_private_data_t physical_page_data;
static physical_page_ops_t physical_page_ops;



static void map_work_page(physical_page_private_data_t *data, virt_addr_t vaddr, phys_addr_t paddr, bool writable) {
    uint32_t pd_index = (uint32_t)((vaddr >> 22) & 0x3FFu);
    uint32_t pt_index = (uint32_t)((vaddr >> 12) & 0x3FFu);
    uint32_t flags = PTE_PRESENT | (writable ? PTE_WRITABLE : 0u);

    data->rmw->set_pt_entry(data->rmw, pd_index, pt_index, (uint32_t)paddr | flags);
    data->paging_ctrl->invalidate_page(data->paging_ctrl, vaddr);
}

static void unmap_work_page(physical_page_private_data_t *data, virt_addr_t vaddr) {
    uint32_t pd_index = (uint32_t)((vaddr >> 22) & 0x3FFu);
    uint32_t pt_index = (uint32_t)((vaddr >> 12) & 0x3FFu);

    data->rmw->set_pt_entry(data->rmw, pd_index, pt_index, 0u);
    data->paging_ctrl->invalidate_page(data->paging_ctrl, vaddr);
}

static void physpg_clear(physical_page_ops_t *ops, phys_addr_t paddr) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(is_4k_aligned(paddr));
    physical_page_private_data_t *data = (physical_page_private_data_t *)ops->private_data;

    map_work_page(data, data->work_vaddr_a, paddr, true);
    memset((uint8_t *)data->work_vaddr_a, 0, PHYS_PAGE_SIZE);
    unmap_work_page(data, data->work_vaddr_a);
}

static void physpg_read(physical_page_ops_t *ops, phys_addr_t paddr, size_t offset, void *buffer, size_t size) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(buffer != NULL);
    ASSERT(is_4k_aligned(paddr));
    ASSERT(offset <= PHYS_PAGE_SIZE && size <= PHYS_PAGE_SIZE - offset);
    physical_page_private_data_t *data = (physical_page_private_data_t *)ops->private_data;

    map_work_page(data, data->work_vaddr_a, paddr, false);
    memcpy(buffer, (const uint8_t *)data->work_vaddr_a + offset, size);
    unmap_work_page(data, data->work_vaddr_a);
}

static void physpg_write(physical_page_ops_t *ops, phys_addr_t paddr, size_t offset, const void *buffer, size_t size) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(buffer != NULL);
    ASSERT(is_4k_aligned(paddr));
    ASSERT(offset <= PHYS_PAGE_SIZE && size <= PHYS_PAGE_SIZE - offset);
    physical_page_private_data_t *data = (physical_page_private_data_t *)ops->private_data;

    map_work_page(data, data->work_vaddr_a, paddr, true);
    memcpy((uint8_t *)data->work_vaddr_a + offset, buffer, size);
    unmap_work_page(data, data->work_vaddr_a);
}

static uint32_t physpg_get_entry(physical_page_ops_t *ops, phys_addr_t paddr, uint32_t index) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(index < PHYS_PAGE_ENTRIES);
    uint32_t value = 0;
    physpg_read(ops, paddr, (size_t)index * sizeof(uint32_t), &value, sizeof(value));
    return value;
}

static void physpg_set_entry(physical_page_ops_t *ops, phys_addr_t paddr, uint32_t index, uint32_t value) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(index < PHYS_PAGE_ENTRIES);
    physpg_write(ops, paddr, (size_t)index * sizeof(uint32_t), &value, sizeof(value));
}

static void physpg_copy(physical_page_ops_t *ops, phys_addr_t pdest, phys_addr_t psource) {
    ASSERT(ops != NULL && ops->private_data != NULL);
    ASSERT(is_4k_aligned(pdest));
    ASSERT(is_4k_aligned(psource));
    physical_page_private_data_t *data = (physical_page_private_data_t *)ops->private_data;

    map_work_page(data, data->work_vaddr_a, psource, false);
    map_work_page(data, data->work_vaddr_b, pdest, true);
    memcpy((uint8_t *)data->work_vaddr_b, (const uint8_t *)data->work_vaddr_a, PHYS_PAGE_SIZE);
    unmap_work_page(data, data->work_vaddr_b);
    unmap_work_page(data, data->work_vaddr_a);
}

physical_page_ops_t *create_physical_page_ops(recursive_map_window_t *rmw,
                                      paging_control_t *paging_ctrl,
                                      virt_addr_t work_vaddr_a,
                                      virt_addr_t work_vaddr_b) {
    ASSERT(rmw != NULL);
    ASSERT(paging_ctrl != NULL);
    ASSERT(is_4k_aligned(work_vaddr_a));
    ASSERT(is_4k_aligned(work_vaddr_b));
    ASSERT(work_vaddr_a != work_vaddr_b);

    physical_page_data.rmw = rmw;
    physical_page_data.paging_ctrl = paging_ctrl;
    physical_page_data.work_vaddr_a = work_vaddr_a;
    physical_page_data.work_vaddr_b = work_vaddr_b;

    physical_page_ops.clear = physpg_clear;
    physical_page_ops.read = physpg_read;
    physical_page_ops.write = physpg_write;
    physical_page_ops.get_entry = physpg_get_entry;
    physical_page_ops.set_entry = physpg_set_entry;
    physical_page_ops.copy = physpg_copy;
    physical_page_ops.private_data = &physical_page_data;

    return &physical_page_ops;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

void physical_page_ops_unit_tests() {
    log_info("Running physical_page_ops unit tests...");

}

#endif // INCLUDE_UNIT_TESTS
