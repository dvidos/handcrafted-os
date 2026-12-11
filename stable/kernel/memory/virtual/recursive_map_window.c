#include "recursive_map_window.h"
#include "../../utils/assert.h"
#include "../../logger/logger.h"

MODULE("RMW", LOG_LEVEL_ERROR);


// RMW = Recursive Mapping Window, the top 4MB of virtual memory. 
// we enable this by mapping EVERY page directory we create to 0xFFC00000
// it allows us to manipulate mapping transparently, in EVERY page directory.

typedef struct rmw_private_data {
    int unused;
} rmw_private_data_t;

static rmw_private_data_t rmw_data;
static recursive_map_window_t rmw;


static virt_addr_t rmw_base_address(recursive_map_window_t *rmw) {
    return 0xFFC00000; // 4GB - 4MB
}

static virt_addr_t rmw_get_pd_address(recursive_map_window_t *rmw) {
    return 0xFFFFF000; // 4GB - 4KB (very last page)
}

static virt_addr_t rmw_get_pt_address(recursive_map_window_t *rmw, uint32_t index) {
    ASSERT(index < 1024);
    return rmw_base_address(rmw) + (virt_addr_t)(index * 4096);
}

static uint32_t rmw_get_pd_entry(recursive_map_window_t *rmw, uint32_t index) {
    ASSERT(index < 1024);
    uint32_t *pd = (uint32_t *)rmw_get_pd_address(rmw);
    return pd[index];
}

static void rmw_set_pd_entry(recursive_map_window_t *rmw, uint32_t index, uint32_t value) {
    ASSERT(index < 1024);
    uint32_t *pd = (uint32_t *)rmw_get_pd_address(rmw);
    pd[index] = value;
}

static uint32_t rmw_get_pt_entry(recursive_map_window_t *rmw, uint32_t pd_index, uint32_t pt_index) {
    ASSERT(pd_index < 1024);
    ASSERT(pt_index < 1024);
    uint32_t *pt = (uint32_t *)rmw_get_pt_address(rmw, pd_index);
    return pt[pt_index];
}

static void rmw_set_pt_entry(recursive_map_window_t *rmw, uint32_t pd_index, uint32_t pt_index, uint32_t value) {
    ASSERT(pd_index < 1024);
    ASSERT(pt_index < 1024);
    uint32_t *pt = (uint32_t *)rmw_get_pt_address(rmw, pd_index);
    pt[pt_index] = value;
}

recursive_map_window_t *create_recursive_map_window(void) {
    rmw.base_address   = rmw_base_address;
    rmw.get_pd_address = rmw_get_pd_address;
    rmw.get_pt_address = rmw_get_pt_address;
    rmw.get_pd_entry   = rmw_get_pd_entry;
    rmw.set_pd_entry   = rmw_set_pd_entry;
    rmw.get_pt_entry   = rmw_get_pt_entry;
    rmw.set_pt_entry   = rmw_set_pt_entry;
    rmw.private_data   = &rmw_data;

    return &rmw;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

void recursive_map_window_unit_tests() {
    log_info("Running recursive_map_window unit tests...");

}

#endif // INCLUDE_UNIT_TESTS
