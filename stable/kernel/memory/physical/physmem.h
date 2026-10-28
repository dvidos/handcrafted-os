#pragma once

#include "../../include/ctypes.h"
#include "../../logger/logger.h"

// maybe i need a better base abstraction for panic. 
// dedicated header and source file, not needing the VGA driver.
// we could have the "panic" function just halt, 
// and then add a "panic_set_message_displayer()" method.
// this way, we depend on a linked-in panic() method, but nothing else.



// to be used as a dependency to other systems
typedef struct pmm_allocator_t {
    phys_addr_t (*allocate_physical_page)();
    void (*free_physical_page)(phys_addr_t addr);

    // phys_addr_t (*allocate)(page_allocator_t *self, size_t num_pages);
    // error_t (*retain)(page_allocator_t *self, phys_addr_t page_address);
    // error_t (*release)(page_allocator_t *self, phys_addr_t page_address);

} pmm_allocator_t;


size_t pmm_get_desired_work_area_size(uint64_t machine_max_memory_address);
void pmm_initialize(uint64_t highest_machine_address, phys_addr_t workarea_address, size_t workarea_bytes);
void pmm_mark_region_system_available(phys_addr_t start, size_t length);
void pmm_mark_region_kernel_reserved(phys_addr_t start, size_t length);
void pmm_finish_initialization();

phys_addr_t pmm_allocate_physical_page();
void pmm_free_physical_page(phys_addr_t addr);
phys_addr_t pmm_allocate_consecutive_pages(size_t total_bytes);
void pmm_free_consecutive_pages(phys_addr_t address, size_t total_bytes);

bool pmm_is_page_used(phys_addr_t addr);
bool pmm_is_page_free(phys_addr_t addr);


uint32_t pmm_total_pages();
uint32_t pmm_free_pages();
uint32_t pmm_used_pages();

pmm_allocator_t *pmm_get_pmm_allocator();
void pmm_data_formatter(log_write_stream_t *stream, va_list args);



#define PAGE_SIZE                 4096
#define INVALID_PAGE              0
#define BYTES_TO_PAGES(bytes)     (((bytes) + PAGE_SIZE - 1) / PAGE_SIZE)
