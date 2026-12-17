#ifndef _MEMORY_MAPPER_H
#define _MEMORY_MAPPER_H

#include "../../include/ctypes.h"
#include "../physical/page_allocator.h"
#include "page_table_access.h"
#include "physical_page_ops.h"
#include "vm_bits.h"
#include "../mem_region.h"
#include "../../logger/logger.h"


typedef struct memory_mapper_t memory_mapper_t;

struct memory_mapper_t {

    error_t (*create_address_space)(memory_mapper_t *mapper, page_dir_t *out_pd);
    error_t (*destroy_address_space)(memory_mapper_t *mapper, page_dir_t pd_addr);

    error_t (*map_anonymous)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count, uint32_t vm_bits);
    error_t (*map_fixed)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, phys_addr_t paddr, size_t page_count, uint32_t vm_bits);
    error_t (*map_shared)(memory_mapper_t *mapper, page_dir_t src_pd, virt_addr_t src_vaddr, page_dir_t dst_pd, virt_addr_t dst_vaddr, size_t page_count, uint32_t vm_bits);
    error_t (*map_file)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count, void *vfs_node, size_t file_offset, uint32_t vm_bits);

    error_t (*unmap)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr, size_t page_count);
    phys_addr_t (*resolve)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t vaddr);

    void (*format_memory_mapping)(memory_mapper_t *mapper, page_dir_t pd_addr, log_write_stream_t *stream);
    void (*format_region_mapping)(memory_mapper_t *mapper, page_dir_t pd_addr, mem_region_t *region, log_write_stream_t *stream);
    error_t (*handle_page_fault)(memory_mapper_t *mapper, page_dir_t pd_addr, virt_addr_t fault_vaddr, uint32_t fault_err_code);

    void *private_data;
};

memory_mapper_t *create_memory_mapper(
    page_allocator_t *page_alloc,
    page_table_access_t *pt_access,
    physical_page_ops_t *phys_ops,
    page_dir_t kernel_pd
);


#endif // _MEMORY_MAPPER_H
