#ifndef _PHYSICAL_PAGE_OPS
#define _PHYSICAL_PAGE_OPS

#include "../../include/ctypes.h"
#include "recursive_map_window.h"
#include "paging_control.h"

typedef struct physical_page_ops_t physical_page_ops_t;

struct physical_page_ops_t {
    void     (*clear)(physical_page_ops_t *ops, phys_addr_t paddr);
    void     (*read)(physical_page_ops_t *ops, phys_addr_t paddr, size_t offset, void *buffer, size_t size);
    void     (*write)(physical_page_ops_t *ops, phys_addr_t paddr, size_t offset, const void *buffer, size_t size);
    uint32_t (*get_entry)(physical_page_ops_t *ops, phys_addr_t paddr, uint32_t index);
    void     (*set_entry)(physical_page_ops_t *ops, phys_addr_t paddr, uint32_t index, uint32_t value);
    void     (*copy)(physical_page_ops_t *ops, phys_addr_t pdest, phys_addr_t psource);

    void *private_data;
};

physical_page_ops_t *create_physical_page_ops(
    recursive_map_window_t *rmw,
    paging_control_t *paging_ctrl,
    virt_addr_t work_vaddr_a,
    virt_addr_t work_vaddr_b
);


#endif // _PHYSICAL_PAGE_OPS
