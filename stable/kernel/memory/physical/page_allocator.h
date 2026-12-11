#pragma once

#include "../../include/ctypes.h"
#include "../../include/uapi/errors.h"


#define PAGE_SIZE                 4096
#define INVALID_PAGE              0


// this allocator allows for sharing of memory pages
typedef struct page_allocator page_allocator_t;

// this interface to be used by virtual memory manager and the virtual memory areas 
struct page_allocator {
    // allocates contiguous pages, returns start address or zero.
    // initializes usage counter to 1
    phys_addr_t (*allocate)(page_allocator_t *self, size_t num_pages);

    // increases usage counter by 1, used by processes sharing memory page
    error_t (*retain)(page_allocator_t *self, phys_addr_t addr, size_t num_pages);

    // decreases counter by 1, if zero, page is back to allocatable
    error_t (*release)(page_allocator_t *self, phys_addr_t addr, size_t num_pages);

    // allocator private data
    void *private_data;
};

size_t page_allocator_workspace_needed(uint64_t highest_memory_address);
page_allocator_t *create_page_allocator(
    uint64_t highest_memory_address, // how much memory do we have? supporting up to 4GB
    mem_t allocator_workspace,       // inside kernel, predefined 2MB for counters, later identity mapped
    mem_list_t available_regions,   // from BIOS discovery
    mem_list_t reserved_regions     // kernel, etc
);
