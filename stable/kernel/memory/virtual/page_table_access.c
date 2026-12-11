#include "page_table_access.h"
#include "../../utils/assert.h"
#include "../../logger/logger.h"

MODULE("PT_ACC", LOG_LEVEL_ERROR);


#define PDE_ADDR_MASK   0xFFFFF000u
#define PDE_PRESENT     0x001u
#define PT_ENTRIES      1024


typedef struct page_table_access_private_data {
    recursive_map_window_t *rmw;
    paging_control_t *paging_ctrl;
    physical_page_ops_t *phys_ops;
} page_table_access_private_data_t;

static page_table_access_private_data_t pt_access_data;
static page_table_access_t pt_access_ops;


static inline bool is_current_page_directory(const page_table_access_private_data_t *data, page_dir_t pd_addr) {
    return data->paging_ctrl->get_page_directory(data->paging_ctrl) == pd_addr;
}

static inline phys_addr_t get_pt_frame_from_pde(uint32_t pde) {
    return (phys_addr_t)(pde & PDE_ADDR_MASK);
}


static uint32_t pt_access_get_dir_entry(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index) {
    ASSERT(pt != NULL && pt->private_data != NULL);
    ASSERT(pd_index < PT_ENTRIES);
    page_table_access_private_data_t *data = (page_table_access_private_data_t *)pt->private_data;
    uint32_t result = 0u;

    if (is_current_page_directory(data, pd_addr)) {
        result = data->rmw->get_pd_entry(data->rmw, pd_index);
    } else {
        result = data->phys_ops->get_entry(data->phys_ops, (phys_addr_t)pd_addr, pd_index);
    }

    return result;
}

static void pt_access_set_dir_entry(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t value) {
    ASSERT(pt != NULL && pt->private_data != NULL);
    ASSERT(pd_index < PT_ENTRIES);
    page_table_access_private_data_t *data = (page_table_access_private_data_t *)pt->private_data;

    if (is_current_page_directory(data, pd_addr)) {
        data->rmw->set_pd_entry(data->rmw, pd_index, value);
    } else {
        data->phys_ops->set_entry(data->phys_ops, (phys_addr_t)pd_addr, pd_index, value);
    }
}

static uint32_t pt_access_get_table_entry(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t pt_index) {
    ASSERT(pt != NULL && pt->private_data != NULL);
    ASSERT(pd_index < PT_ENTRIES);
    ASSERT(pt_index < PT_ENTRIES);
    page_table_access_private_data_t *data = (page_table_access_private_data_t *)pt->private_data;
    uint32_t result = 0u;

    if (is_current_page_directory(data, pd_addr)) {
        result = data->rmw->get_pt_entry(data->rmw, pd_index, pt_index);
    } else {
        uint32_t pde = data->phys_ops->get_entry(data->phys_ops, (phys_addr_t)pd_addr, pd_index);
        if ((pde & PDE_PRESENT) != 0u) {
            result = data->phys_ops->get_entry(data->phys_ops, get_pt_frame_from_pde(pde), pt_index);
        } else {
            result = 0u;
        }
    }

    return result;
}

static void pt_access_set_table_entry(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t pt_index, uint32_t value) {
    ASSERT(pt != NULL && pt->private_data != NULL);
    ASSERT(pd_index < PT_ENTRIES);
    ASSERT(pt_index < PT_ENTRIES);
    page_table_access_private_data_t *data = (page_table_access_private_data_t *)pt->private_data;

    if (is_current_page_directory(data, pd_addr)) {
        data->rmw->set_pt_entry(data->rmw, pd_index, pt_index, value);
    } else {
        uint32_t pde = data->phys_ops->get_entry(data->phys_ops, (phys_addr_t)pd_addr, pd_index);
        ASSERT((pde & PDE_PRESENT) != 0u);
        data->phys_ops->set_entry(data->phys_ops, get_pt_frame_from_pde(pde), pt_index, value);
    }
}

static void pt_access_invalidate_if_active(page_table_access_t *pt, page_dir_t pd_addr, virt_addr_t vaddr) {
    ASSERT(pt != NULL && pt->private_data != NULL);
    page_table_access_private_data_t *data = (page_table_access_private_data_t *)pt->private_data;

    if (is_current_page_directory(data, pd_addr)) {
        data->paging_ctrl->invalidate_page(data->paging_ctrl, vaddr);
    } else {
        // Inactive page directory entries are not currently cached in the active TLB
    }
}

page_table_access_t *create_page_table_access(
    recursive_map_window_t *rmw,
    paging_control_t *paging_ctrl,
    physical_page_ops_t *phys_ops
) {
    ASSERT(rmw != NULL);
    ASSERT(paging_ctrl != NULL);
    ASSERT(phys_ops != NULL);

    pt_access_data.rmw = rmw;
    pt_access_data.paging_ctrl = paging_ctrl;
    pt_access_data.phys_ops = phys_ops;

    pt_access_ops.get_dir_entry = pt_access_get_dir_entry;
    pt_access_ops.set_dir_entry = pt_access_set_dir_entry;
    pt_access_ops.get_table_entry = pt_access_get_table_entry;
    pt_access_ops.set_table_entry = pt_access_set_table_entry;
    pt_access_ops.invalidate_if_active = pt_access_invalidate_if_active;
    pt_access_ops.private_data = &pt_access_data;

    return &pt_access_ops;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

void page_table_access_unit_tests() {
    log_info("Running page_table_access unit tests...");

}

#endif // INCLUDE_UNIT_TESTS
