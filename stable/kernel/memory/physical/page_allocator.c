#include "page_allocator.h"
#include "../../include/macros.h"
#include "../../logger/logger.h"
#include "../../utils/panic.h"
#include "../../utils/assert.h"  // Added for unit tests
#include "../../klib/string.h" // Added for unit tests (memset, memcpy)
#include "../../memory/kheap/kheap.h" // Added for kmalloc/kfree

MODULE("PG_ALLOC", LOG_LEVEL_INFO);

typedef struct page_allocator_data {
    uint64_t highest_memory_address;
    uint32_t num_pages;

    // pointer to array of 1M of 16 bit pointers (total 2MB of memory)
    // the array may be page aligned in size, but we care about [ 0..(num_pages-1) ]
    uint16_t *page_counters;

    // which page to check next
    uint32_t next_allocation_hint; 
} page_allocator_data_t;

#define COUNTER_FREE                 0        // the page is unused [1..MAX_SHARED] is used
#define COUNTER_SYSTEM_UNAVAILABLE   0xFFFF   // not available by hardware (e.g. BIOS area)
#define COUNTER_KERNEL_RESERVED      0xFFFE   // reserved by kernel, never to be released
#define COUNTER_MAX_SHARED           0xFFFD   // max value a share can have, one below special cases
#define PAGE_SIZE                    4096

#define ADDR_TO_PAGE_NO(addr)        ((addr) >> 12)
#define PAGE_NO_TO_ADDR(page_no)     ((page_no) << 12)
#define SIZE_TO_NUM_PAGES(bytes)     (((bytes) + 0xFFF) >> 12)
#define PAGE_ALIGNED(addr)           (((addr) & 0xFFF) == 0)

// ------------------------------------------------------------------

static inline bool is_valid_page_no(page_allocator_data_t *data, size_t page_no) {
    return page_no > 0 && page_no < data->num_pages;
}

static inline uint16_t page_counter_value(page_allocator_data_t *data, size_t page_no) {
    return data->page_counters[page_no];
}

static inline uint16_t *page_counter_ptr(page_allocator_data_t *data, size_t page_no) {
    return &data->page_counters[page_no];
}

static inline bool is_page_free(page_allocator_data_t *data, size_t page_no) {
    return (data->page_counters[page_no] == COUNTER_FREE);
}

static inline bool is_page_allocated(page_allocator_data_t *data, size_t page_no) {
    uint16_t counter = page_counter_value(data, page_no);
    return (counter > COUNTER_FREE) && (counter <= COUNTER_MAX_SHARED);
}

static inline bool is_page_reserved(page_allocator_data_t *data, size_t page_no) {
    uint16_t counter = page_counter_value(data, page_no);
    return (counter == COUNTER_KERNEL_RESERVED || counter == COUNTER_SYSTEM_UNAVAILABLE);
}

static inline void set_page_counter(page_allocator_data_t *data, size_t page_no, uint16_t value) {
    uint16_t *ptr = page_counter_ptr(data, page_no);
    *ptr = value;
}

static inline bool are_consecutive_pages_free(page_allocator_data_t *data, size_t first_page_no, size_t num_pages) {
    uint16_t *ptr = page_counter_ptr(data, first_page_no);
    while (num_pages-- > 0) {
        if (*ptr++ != COUNTER_FREE)
            return false;
    }
    
    return true;
}

static inline void set_consecutive_pages_value(page_allocator_data_t *data, size_t first_page_no, size_t num_pages, uint16_t value) {
    uint16_t *ptr = page_counter_ptr(data, first_page_no);
    while (num_pages-- > 0) {
        *ptr++ = value;
    }
}

static inline void set_mem_counter_value(page_allocator_data_t *data, mem_t region, uint16_t value) {
    set_consecutive_pages_value(data, ADDR_TO_PAGE_NO(region.addr), SIZE_TO_NUM_PAGES(region.size), value);
}

static inline void set_mem_list_counter_value(page_allocator_data_t *data, mem_list_t list, uint16_t value) {
    if (list.items == NULL || list.count == 0)
        return;
    for (size_t s = 0; s < list.count; s++)
        set_mem_counter_value(data, list.items[s], value);
}

// -------------------------------------------------------------------

static mem_t page_allocator_allocate(page_allocator_t *self, size_t num_pages) {
    // allocates contiguous pages, returns start address or zero.
    // initializes usage counter to 1
    page_allocator_data_t *data = (page_allocator_data_t *)self->private_data;
    uint32_t first_page_no = 0;

    if (num_pages == 0 || num_pages > data->num_pages)
        return (mem_t){ 0, 0};

    size_t upper_bound = data->num_pages - num_pages + 1;
    for (size_t p = data->next_allocation_hint; p < upper_bound; p++) {
        if (are_consecutive_pages_free(data, p, num_pages)) {
            first_page_no = p;
            break;
        }
    }

    // wrap around, if needed
    if (first_page_no == 0) { // If not found from hint, try from beginning up to hint
        upper_bound = min(data->next_allocation_hint, data->num_pages - num_pages + 1);
        for (size_t p = 1; p < upper_bound; p++) {
            if (are_consecutive_pages_free(data, p, num_pages)) {
                first_page_no = p;
                break;
            }
        }
    }

    // maybe we failed to find something
    if (first_page_no == 0)
        return (mem_t){ 0, 0 };

    // mark pages
    set_consecutive_pages_value(data, first_page_no, num_pages, 1);

    // set next allocation hint, wrap around if needed
    data->next_allocation_hint = first_page_no + num_pages;
    if (data->next_allocation_hint >= data->num_pages)
        data->next_allocation_hint = 1; // Wrap around to start if end reached

    return (mem_t){ PAGE_NO_TO_ADDR(first_page_no), num_pages * PAGE_SIZE };
}

static error_t page_allocator_retain(page_allocator_t *self, mem_t memory) {
    // increases usage counter by 1, used by processes sharing memory page
    page_allocator_data_t *data = (page_allocator_data_t *)self->private_data;
    uint32_t first_page_no = ADDR_TO_PAGE_NO(memory.addr);
    size_t num_pages = SIZE_TO_NUM_PAGES(memory.size);

    if (first_page_no == 0 || num_pages == 0)
        return ERR_INVALID_ARG;
    if (!is_valid_page_no(data, first_page_no))
        return ERR_INVALID_ARG;
    if (num_pages > 1 && !is_valid_page_no(data, first_page_no + num_pages - 1))
        return ERR_INVALID_ARG;

    // validate all pages before any changes
    size_t remain = num_pages;
    uint16_t *ptr = page_counter_ptr(data, first_page_no);
    while (remain-- > 0) {
        if (*ptr == COUNTER_SYSTEM_UNAVAILABLE) {
            log_error("Asked to retain a memory with a system reserved page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }
        if (*ptr == COUNTER_KERNEL_RESERVED) {
            log_error("Asked to retain a memory with a kernel reserved page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }
        if (*ptr == COUNTER_FREE) {
            log_error("Asked to retain a memory with a free page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }
        if (*ptr == COUNTER_MAX_SHARED)
            return ERR_MEM_MAX_SHARED;

        ptr++;
    }

    // now make all the changes
    remain = num_pages;
    ptr = page_counter_ptr(data, first_page_no);
    while (remain-- > 0) {
        (*ptr) += 1;
        ptr++;
    }

    return OK;
}

static error_t page_allocator_release(page_allocator_t *self, mem_t memory) {
    // decreases usage counter by 1, used by processes sharing memory page
    page_allocator_data_t *data = (page_allocator_data_t *)self->private_data;
    uint32_t first_page_no = ADDR_TO_PAGE_NO(memory.addr);
    size_t num_pages = SIZE_TO_NUM_PAGES(memory.size);

    if (first_page_no == 0 || num_pages == 0)
        return ERR_INVALID_ARG;
    if (!is_valid_page_no(data, first_page_no))
        return ERR_INVALID_ARG;
    if (num_pages > 1 && !is_valid_page_no(data, first_page_no + num_pages - 1))
        return ERR_INVALID_ARG;

    // validate all pages before any changes
    size_t remain = num_pages;
    uint16_t *ptr = page_counter_ptr(data, first_page_no);
    while (remain-- > 0) {
        if (*ptr == COUNTER_SYSTEM_UNAVAILABLE) {
            log_error("Asked to release a memory with a system reserved page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }
        if (*ptr == COUNTER_KERNEL_RESERVED) {
            log_error("Asked to release a memory with a kernel reserved page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }
        if (*ptr == COUNTER_FREE) {
            log_error("Asked to release a memory with an already free page, mem={%u, %u}", memory.addr, memory.size);
            return ERR_INVALID_ARG;
        }

        ptr++;
    }

    // now make all the changes
    remain = num_pages;
    ptr = page_counter_ptr(data, first_page_no);
    while (remain-- > 0) {
        (*ptr) -= 1;
        ptr++;
    }

    return OK;
}

static page_allocator_t static_page_allocator;
static page_allocator_data_t static_allocator_data; // allocated in data segment to avoid needing a heap

size_t page_allocator_workspace_needed(uint64_t highest_memory_address) {
    size_t num_pages = SIZE_TO_NUM_PAGES(highest_memory_address);
    size_t workspace = num_pages * sizeof(uint16_t);
    return round_up_4k(workspace);
}

static void page_allocator_initialize(
    page_allocator_t *allocator,
    page_allocator_data_t *data,
    uint64_t highest_memory_address,  // what is the highest memory address? (exclusive)
    mem_t workspace,                  // inside kernel, predefined 2MB for counters, later identity mapped
    mem_list_t available_regions,     // from BIOS discovery
    mem_list_t reserved_regions       // kernel, etc
) { 
    ASSERT(PAGE_ALIGNED(highest_memory_address));
    ASSERT(highest_memory_address > 0);

    // ensure workspace area has enough space
    size_t workspace_needed = page_allocator_workspace_needed(highest_memory_address);
    if (workspace.size < workspace_needed)
        panic("page allocator needs %lu bytes for counters, but %lu was given", workspace_needed, workspace.size);

    memset(data, 0, sizeof(page_allocator_data_t));
    data->highest_memory_address = highest_memory_address;
    data->num_pages = ADDR_TO_PAGE_NO(data->highest_memory_address);
    data->next_allocation_hint = 1; // skip zero, unused anyway
    data->page_counters = (void *)workspace.addr;
        
    // start with marking everying as unavailable, then available, then reserved
    for (size_t i = 0; i < data->num_pages; i++)
        data->page_counters[i] = COUNTER_SYSTEM_UNAVAILABLE;
    set_mem_list_counter_value(data, available_regions, COUNTER_FREE);
    set_mem_list_counter_value(data, reserved_regions, COUNTER_KERNEL_RESERVED);
    set_mem_counter_value(data, workspace, COUNTER_KERNEL_RESERVED);
    
    // first page is reserved, page zero is the empty value
    data->page_counters[0] = COUNTER_KERNEL_RESERVED;

    // finally, the actual structure
    memset(allocator, 0, sizeof(page_allocator_t));
    allocator->allocate = page_allocator_allocate;
    allocator->retain = page_allocator_retain;
    allocator->release = page_allocator_release;
    allocator->private_data = data;
}

page_allocator_t *create_page_allocator(
    uint64_t highest_memory_address,  // what is the highest memory address? (exclusive)
    mem_t workspace,                  // inside kernel, predefined 2MB for counters, later identity mapped
    mem_list_t available_regions,     // from BIOS discovery
    mem_list_t reserved_regions       // kernel, etc
) {
    page_allocator_initialize(
        &static_page_allocator,
        &static_allocator_data, 
        highest_memory_address,
        workspace,
        available_regions,
        reserved_regions
    );
    return &static_page_allocator;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

#define UNIT_TESTS_PAGE_COUNT        16    // good enough for allocate, retain, release tests
#define UNIT_TESTS_WORKSPACE_SIZE    (UNIT_TESTS_PAGE_COUNT * sizeof(uint16_t))
#define UNIT_TESTS_HIGHEST_ADDRESS   (UNIT_TESTS_PAGE_COUNT * PAGE_SIZE)

#define MEM_LIST(mem_arr)            (mem_list_t){ .items = mem_arr, .count = array_len(mem_arr) }
#define MEM_LIST_EMPTY()             (mem_list_t){ .items = NULL, .count = 0 }

// one statically allocated page (in .bss) for counters for unit tests
static uint8_t unit_test_workspace[round_up_4k(UNIT_TESTS_WORKSPACE_SIZE)];

static void init_test_allocator(
    page_allocator_t *allocator,
    page_allocator_data_t *data,
    mem_list_t available_regions,
    mem_list_t reserved_regions
) {
    page_allocator_initialize(
        allocator,
        data,
        UNIT_TESTS_HIGHEST_ADDRESS,
        (mem_t){ .addr = (uintptr_t)unit_test_workspace, .size = sizeof(unit_test_workspace) },
        available_regions,
        reserved_regions
    );
}

// Test case 1: Initialization
static void test_initialization() {
    // Test with a simple setup
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x3000 }, // 3 pages
        { .addr = 0x8000, .size = 0x4000 }  // 4 pages
    };
    mem_t reserved[] = {
        { .addr = 0x2000, .size = 0x1000 }  // 1 page within available
    };
    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST(reserved));

    ASSERT(data.highest_memory_address == UNIT_TESTS_HIGHEST_ADDRESS);
    ASSERT(data.num_pages == UNIT_TESTS_PAGE_COUNT);
    ASSERT(data.next_allocation_hint == 1);

    // Verify page_refs status across all 16 pages
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x0000)] == COUNTER_KERNEL_RESERVED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == COUNTER_KERNEL_RESERVED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x3000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x4000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x5000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x6000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x7000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x8000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x9000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xA000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xB000)] == COUNTER_FREE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xC000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xD000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xE000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0xF000)] == COUNTER_SYSTEM_UNAVAILABLE);
}

// Test case 2: Allocate single page
static void test_allocate_single_page() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 }, // 1 page
        { .addr = 0x3000, .size = 0x2000 }  // 2 pages
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t mem1 = allocator.allocate(&allocator, 1);
    ASSERT(mem1.addr == 0x1000);
    ASSERT(mem1.size == PAGE_SIZE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x1000) + 1);

    mem_t mem2 = allocator.allocate(&allocator, 1);
    ASSERT(mem2.addr == 0x3000); // Should skip 0x2000 as it's not marked available
    ASSERT(mem2.size == PAGE_SIZE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x3000)] == 1);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x3000) + 1);
}

// Test case 3: Allocate multiple pages
static void test_allocate_multiple_pages() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x8000 } // 8 pages
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    // Allocate 3 contiguous pages
    mem_t mem = allocator.allocate(&allocator, 3);
    ASSERT(mem.addr == 0x1000);
    ASSERT(mem.size == 3 * PAGE_SIZE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x3000)] == 1);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x3000) + 1);

    // Allocate another 2 contiguous pages
    mem = allocator.allocate(&allocator, 2);
    ASSERT(mem.addr == 0x4000);
    ASSERT(mem.size == 2 * PAGE_SIZE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x4000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x5000)] == 1);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x5000) + 1);

    // Try to allocate 4 pages (should fail as only 1 contiguous page left)
    mem = allocator.allocate(&allocator, 4);
    ASSERT(mem.addr == 0);
    ASSERT(mem.size == 0);
}

// Test case 4: Retain and Release pages
static void test_retain_release_pages() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 } // 1 page
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t mem = allocator.allocate(&allocator, 1);
    ASSERT(mem.addr == 0x1000);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);

    // Retain page
    ASSERT(allocator.retain(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 2);

    // Retain again
    ASSERT(allocator.retain(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 3);

    // Release page
    ASSERT(allocator.release(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 2);

    // Release again (should still be allocated)
    ASSERT(allocator.release(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);

    // Release one more time (should become free)
    ASSERT(allocator.release(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_FREE);

    // Attempt to release an already free page
    ASSERT(allocator.release(&allocator, mem) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_FREE);

    // Attempt to retain a reserved page (page 0)
    mem = (mem_t){ .addr = 0, .size = 0x1000 };
    ASSERT(allocator.retain(&allocator, mem) == ERR_INVALID_ARG);

    // Attempt to release an invalid page address (out of bounds)
    mem = (mem_t){ .addr = PAGE_NO_TO_ADDR(data.num_pages + 1), .size = 0x1000 };
    ASSERT(allocator.release(&allocator, mem) == ERR_INVALID_ARG);
}

// Test case 5: Allocation Failure and Exhaustion
static void test_allocation_failure_exhaustion() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 }, // 1 page
        { .addr = 0x2000, .size = 0x1000 }  // 1 page
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    // Allocate first page
    mem_t mem1 = allocator.allocate(&allocator, 1);
    ASSERT(mem1.addr == 0x1000);

    // Allocate second page
    mem_t mem2 = allocator.allocate(&allocator, 1);
    ASSERT(mem2.addr == 0x2000);

    // Try to allocate one more page (should fail, no more free pages)
    mem_t mem3 = allocator.allocate(&allocator, 1);
    ASSERT(mem3.addr == 0);
    ASSERT(mem3.size == 0);

    // Release addr1, then try to allocate
    ASSERT(allocator.release(&allocator, mem1) == OK);
    mem3 = allocator.allocate(&allocator, 1);
    ASSERT(mem3.addr == mem1.addr); // Should re-allocate the freed page

    // Release addr2
    ASSERT(allocator.release(&allocator, mem2) == OK);

    // Allocate 2 contiguous pages (should fail as only 2 single pages are free, non-contiguous)
    mem3 = allocator.allocate(&allocator, 2);
    ASSERT(mem3.addr == 0);

    // Allocate 1 page (should succeed at 0x2000)
    mem3 = allocator.allocate(&allocator, 1);
    ASSERT(mem3.addr == 0x2000);
}

// Test case 6: Wraparound and Hint behavior
static void test_wraparound_hint() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x7000 } // 7 pages (0x1000 to 0x7000)
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    // Allocate some pages at the start
    mem_t mem1 = allocator.allocate(&allocator, 2); // 0x1000, 0x2000 allocated
    ASSERT(mem1.addr == 0x1000);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x2000) + 1);

    // Reserve pages in the middle
    data.page_counters[ADDR_TO_PAGE_NO(0x4000)] = COUNTER_KERNEL_RESERVED;
    data.page_counters[ADDR_TO_PAGE_NO(0x5000)] = COUNTER_KERNEL_RESERVED;

    // Allocate 1 page. Hint is at 0x3000 (page 3). Should find 0x3000.
    mem_t mem2 = allocator.allocate(&allocator, 1);
    ASSERT(mem2.addr == 0x3000);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x3000) + 1);

    // Now all pages from 0x1000 to 0x3000 are allocated.
    // 0x4000, 0x5000 are reserved.
    // Free pages are 0x6000, 0x7000.
    // Hint is after 0x3000. It should find 0x6000.
    mem2 = allocator.allocate(&allocator, 1);
    ASSERT(mem2.addr == 0x6000);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x6000) + 1);

    // Now release 0x1000. Hint is past it. Should find 0x7000 first from hint.
    ASSERT(allocator.release(&allocator, mem1) == OK);
    mem1 = allocator.allocate(&allocator, 1); // 0x7000 is next free from hint.
                            // The logic for find_next_free in page_allocator.c
                            // iterates from next_allocation_hint first, then wraps around.
                            // So it will find 0x7000 first, then 0x1000.
    ASSERT(mem1.addr == 0x7000);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x7000) + 1);

    // Now all pages from 0x1000 to 0x3000 are allocated (except 0x1000 just freed).
    // All other available pages are now allocated (0x2000, 0x3000, 0x6000, 0x7000)
    // Try to allocate 1 page, should find 0x1000 via wraparound.
    mem1 = allocator.allocate(&allocator, 1);
    ASSERT(mem1.addr == 0x1000);
    ASSERT(data.next_allocation_hint == ADDR_TO_PAGE_NO(0x1000) + 1);
}

// Test case 7: Zero-size and boundary requests
static void test_zero_size_and_boundary_requests() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 }
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    // Zero-page allocation should fail cleanly
    mem_t zero_alloc = allocator.allocate(&allocator, 0);
    ASSERT(zero_alloc.addr == 0);
    ASSERT(zero_alloc.size == 0);

    mem_t mem = allocator.allocate(&allocator, 1);
    ASSERT(mem.addr == 0x1000);

    // Zero-size retain/release should fail without modifying counter
    mem_t zero_size_mem = { .addr = mem.addr, .size = 0 };
    ASSERT(allocator.retain(&allocator, zero_size_mem) == ERR_INVALID_ARG);
    ASSERT(allocator.release(&allocator, zero_size_mem) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
}

// Test case 8: COUNTER_MAX_SHARED saturation
static void test_max_shared_saturation() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 }
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t mem = allocator.allocate(&allocator, 1);
    ASSERT(mem.addr == 0x1000);

    // Saturate counter at COUNTER_MAX_SHARED and verify retain rejects further increment
    data.page_counters[ADDR_TO_PAGE_NO(0x1000)] = COUNTER_MAX_SHARED;
    ASSERT(allocator.retain(&allocator, mem) == ERR_MEM_MAX_SHARED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_MAX_SHARED);

    ASSERT(allocator.release(&allocator, mem) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_MAX_SHARED - 1);
}

// Test case 9: Multi-page retain and release atomicity
static void test_multi_page_retain_release_atomicity() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x3000 } // 3 pages: 0x1000, 0x2000, 0x3000
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t range = allocator.allocate(&allocator, 3);
    ASSERT(range.addr == 0x1000);
    ASSERT(range.size == 3 * PAGE_SIZE);

    // Failing on the third page must not increment earlier pages
    data.page_counters[ADDR_TO_PAGE_NO(0x3000)] = COUNTER_MAX_SHARED;
    ASSERT(allocator.retain(&allocator, range) == ERR_MEM_MAX_SHARED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x3000)] == COUNTER_MAX_SHARED);

    // Failing release on the third page must not decrement earlier pages
    data.page_counters[ADDR_TO_PAGE_NO(0x3000)] = COUNTER_FREE;
    ASSERT(allocator.release(&allocator, range) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x3000)] == COUNTER_FREE);
}

// Test case 10: Top boundary allocation and hint wraparound
static void test_top_boundary_and_hint_wraparound() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    uint64_t last_page_addr = PAGE_NO_TO_ADDR(UNIT_TESTS_PAGE_COUNT - 1);
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x1000 },
        { .addr = last_page_addr, .size = PAGE_SIZE }
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t low_page = allocator.allocate(&allocator, 1);
    ASSERT(low_page.addr == 0x1000);

    // Allocating the final page should wrap next_allocation_hint back to 1
    mem_t top_page = allocator.allocate(&allocator, 1);
    ASSERT(top_page.addr == last_page_addr);
    ASSERT(top_page.size == PAGE_SIZE);
    ASSERT(data.page_counters[UNIT_TESTS_PAGE_COUNT - 1] == 1);
    ASSERT(data.next_allocation_hint == 1);

    ASSERT(allocator.release(&allocator, low_page) == OK);
    mem_t wrapped_page = allocator.allocate(&allocator, 1);
    ASSERT(wrapped_page.addr == 0x1000);
}

// Test case 11: Reinitialization resets allocator state
static void test_reinitialization_resets_state() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t avail1[] = {
        { .addr = 0x1000, .size = 0x2000 }
    };

    init_test_allocator(&allocator, &data, MEM_LIST(avail1), MEM_LIST_EMPTY());
    mem_t first = allocator.allocate(&allocator, 2);
    ASSERT(first.addr == 0x1000);

    // Re-initialize with a different region layout
    mem_t avail2[] = {
        { .addr = 0x4000, .size = 0x1000 }
    };
    init_test_allocator(&allocator, &data, MEM_LIST(avail2), MEM_LIST_EMPTY());

    ASSERT(data.next_allocation_hint == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == COUNTER_SYSTEM_UNAVAILABLE);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x4000)] == COUNTER_FREE);

    mem_t second = allocator.allocate(&allocator, 1);
    ASSERT(second.addr == 0x4000);
}

// Test case 12: Non-page-aligned addr and size in retain/release
static void test_unaligned_retain_release() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x2000 } // pages 1..2
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t range = allocator.allocate(&allocator, 2); // 0x1000..0x2FFF
    ASSERT(range.addr == 0x1000);

    // Unaligned addr within page 1 and non-multiple size spanning into page 2
    mem_t unaligned = { .addr = 0x1800, .size = 0x1001 };
    ASSERT(allocator.retain(&allocator, unaligned) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 2);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == 2);

    ASSERT(allocator.release(&allocator, unaligned) == OK);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == 1);
}

// Test case 13: Multi-page range crossing num_pages upper bound
static void test_range_crossing_upper_bound() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = PAGE_NO_TO_ADDR(UNIT_TESTS_PAGE_COUNT - 1), .size = PAGE_SIZE }
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t top = allocator.allocate(&allocator, 1);
    ASSERT(top.addr == PAGE_NO_TO_ADDR(UNIT_TESTS_PAGE_COUNT - 1));

    // Starts inside valid range, extends past num_pages
    mem_t overrun = { .addr = top.addr, .size = 2 * PAGE_SIZE };
    ASSERT(allocator.retain(&allocator, overrun) == ERR_INVALID_ARG);
    ASSERT(allocator.release(&allocator, overrun) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[UNIT_TESTS_PAGE_COUNT - 1] == 1);
}

// Test case 14: Reserved or unavailable page mid-range in retain/release
static void test_mid_range_reserved_or_unavailable() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x1000, .size = 0x2000 } // pages 1..2
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST_EMPTY());

    mem_t range = allocator.allocate(&allocator, 2); // 0x1000, 0x2000
    ASSERT(range.addr == 0x1000);

    // Page 2 marked kernel-reserved mid-range: must fail without touching page 1
    data.page_counters[ADDR_TO_PAGE_NO(0x2000)] = COUNTER_KERNEL_RESERVED;
    ASSERT(allocator.retain(&allocator, range) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(allocator.release(&allocator, range) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);

    // Page 2 marked system-unavailable mid-range: must also fail atomically
    data.page_counters[ADDR_TO_PAGE_NO(0x2000)] = COUNTER_SYSTEM_UNAVAILABLE;
    ASSERT(allocator.retain(&allocator, range) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
    ASSERT(allocator.release(&allocator, range) == ERR_INVALID_ARG);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == 1);
}

// Test case 15: Region precedence and page 0 reservation at initialization
static void test_init_region_precedence() {
    page_allocator_t allocator;
    page_allocator_data_t data;
    mem_t available[] = {
        { .addr = 0x0000, .size = 0x3000 } // includes page 0 plus pages 1..2
    };
    mem_t reserved[] = {
        { .addr = 0x1000, .size = 0x1000 } // overlaps available page 1
    };

    init_test_allocator(&allocator, &data, MEM_LIST(available), MEM_LIST(reserved));

    // Page 0 stays reserved; overlapping page 1 becomes reserved; page 2 remains free
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x0000)] == COUNTER_KERNEL_RESERVED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x1000)] == COUNTER_KERNEL_RESERVED);
    ASSERT(data.page_counters[ADDR_TO_PAGE_NO(0x2000)] == COUNTER_FREE);
}

// Test case 16: page_allocator_workspace_needed 4KB rounding
static void test_workspace_needed_rounding() {
    // 0 pages -> 0 bytes
    ASSERT(page_allocator_workspace_needed(0) == 0);

    // 1 byte -> 1 page -> 2 bytes counter -> rounded up to 1 page (4096 bytes)
    ASSERT(page_allocator_workspace_needed(1) == PAGE_SIZE);

    // 1 page -> 2 bytes counter -> rounded up to 1 page (4096 bytes)
    ASSERT(page_allocator_workspace_needed(PAGE_SIZE) == PAGE_SIZE);

    // PAGE_SIZE + 1 -> 2 pages -> 4 bytes counter -> rounded up to 1 page (4096 bytes)
    ASSERT(page_allocator_workspace_needed(PAGE_SIZE + 1) == PAGE_SIZE);

    // 2049 pages -> 4098 bytes counter -> rounded up to 2 pages (8192 bytes)
    ASSERT(page_allocator_workspace_needed(2049 * PAGE_SIZE) == 2 * PAGE_SIZE);
}

void page_allocator_unit_tests() {
    log_info("Running page_allocator unit tests...");

    RUN_TEST(test_initialization);
    RUN_TEST(test_allocate_single_page);
    RUN_TEST(test_allocate_multiple_pages);
    RUN_TEST(test_retain_release_pages);
    RUN_TEST(test_allocation_failure_exhaustion);
    RUN_TEST(test_wraparound_hint);
    RUN_TEST(test_zero_size_and_boundary_requests);
    RUN_TEST(test_max_shared_saturation);
    RUN_TEST(test_multi_page_retain_release_atomicity);
    RUN_TEST(test_top_boundary_and_hint_wraparound);
    RUN_TEST(test_reinitialization_resets_state);
    RUN_TEST(test_unaligned_retain_release);
    RUN_TEST(test_range_crossing_upper_bound);
    RUN_TEST(test_mid_range_reserved_or_unavailable);
    RUN_TEST(test_init_region_precedence);
    RUN_TEST(test_workspace_needed_rounding);
}

#endif // INCLUDE_UNIT_TESTS
