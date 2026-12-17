#pragma once
#include "mem_region.h"
#include "mem_regions.h"


typedef struct kernel_memory_map {
    // this area to be identity mapped, no allocations for user procs
    phys_addr_t reserved_start;
    phys_addr_t reserved_end;
    uint64_t machine_max_memory_address;

    // to be used for kernel mapping
    virt_addr_t kernel_page_dir;

    // for physical page operations
    virt_addr_t work_page_a_addr;
    virt_addr_t work_page_b_addr;

    // for address mapping owned by kernel
    struct {
        virt_addr_t base_address;  // base address of the available pages
        int total;         // e.g. 32 pages available
        int allocated;     // e.g. 12 allocated so far
    } pt_pages;



    // regions on the map
    mem_regions_t regions;

} kernel_memory_map_t;


void kernel_memory_map_formatter(log_write_stream_t *stream, va_list args);




