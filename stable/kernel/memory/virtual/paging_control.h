#ifndef _PAGING_CONTROL
#define _PAGING_CONTROL

#include "../../include/ctypes.h"

typedef struct paging_control paging_control_t;

struct paging_control {
    page_dir_t (*get_page_directory)(paging_control_t *ctrl);
    void       (*set_page_directory)(paging_control_t *ctrl, page_dir_t pd_addr);
    void       (*enable_paging)(paging_control_t *ctrl);
    void       (*disable_paging)(paging_control_t *ctrl);
    bool       (*is_paging_enabled)(paging_control_t *ctrl);
    void       (*invalidate_page)(paging_control_t *ctrl, virt_addr_t vaddr);

    void *private_data;
};

paging_control_t *create_paging_control();



#endif // _PAGING_CONTROL
