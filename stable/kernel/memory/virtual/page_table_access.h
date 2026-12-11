#ifndef _PAGE_TABLE_ACCESS
#define _PAGE_TABLE_ACCESS

#include "../../include/ctypes.h"
#include "recursive_map_window.h"
#include "paging_control.h"
#include "physical_page_ops.h"

typedef struct page_table_access_t page_table_access_t;

struct page_table_access_t {
    uint32_t (*get_dir_entry)(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index);
    void     (*set_dir_entry)(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t value);
    uint32_t (*get_table_entry)(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t pt_index);
    void     (*set_table_entry)(page_table_access_t *pt, page_dir_t pd_addr, uint32_t pd_index, uint32_t pt_index, uint32_t value);
    void     (*invalidate_if_active)(page_table_access_t *pt, page_dir_t pd_addr, virt_addr_t vaddr);

    void *private_data;
};

page_table_access_t *create_page_table_access(
    recursive_map_window_t *rmw,
    paging_control_t *paging_ctrl,
    physical_page_ops_t *phys_ops
);


#endif // _PAGE_TABLE_ACCESS
