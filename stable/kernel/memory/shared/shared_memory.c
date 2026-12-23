#include "shared_memory.h"
#include "../../include/macros.h"
#include "../../logger/logger.h"
#include "../../utils/panic.h"
#include "../../utils/assert.h"
#include "../../klib/string.h"
#include "../../klib/dyntable.h"
#include "../../memory/kheap/kheap.h"

MODULE("SHM_MEM", LOG_LEVEL_INFO);


typedef struct shm_segment {
    shm_id_t id;
    pid_t owner_pid;
    size_t page_count;
    phys_addr_t *phys_pages_array;  // array acquired via kheap
    uint32_t flags;
    uint32_t ref_count;            // how many processes have this claimed, creator sets to 1.
    bool owner_destroyed;     // owner has left the party. allow existing claims only, till they release.
} shm_segment_t;


typedef struct shared_memory_data {
    page_allocator_t *allocator;
    dyntable_t segments_table; // entries are of type shm_segment_t
    uint32_t last_shm_id;
} shared_memory_data_t;

// ------------------------------------------------------------------

static void release_segment_pages_and_heap(shared_memory_data_t *data, shm_segment_t *seg) {
    ASSERT(data != NULL && seg != NULL);

    if (seg->phys_pages_array == NULL)
        return;
    
    for (size_t i = 0; i < seg->page_count; i++) {
        if (seg->phys_pages_array[i] == 0)
            continue;
        
        data->allocator->release(data->allocator, seg->phys_pages_array[i], 1);
    }

    kfree(seg->phys_pages_array);
    seg->phys_pages_array = NULL;
}

static shm_segment_t *find_segment_by_id(shared_memory_data_t *data, shm_id_t id, size_t *index) {
    int count = dyntable_count(&data->segments_table);
    for (int i = 0; i < count; i++) {
        shm_segment_t *seg = (shm_segment_t *)dyntable_item_ptr(&data->segments_table, i);
        if (seg->id == id) {
            *index = i;
            return seg;
        }
    }

    return NULL;
}

// ------------------------------------------------------------------

static error_t shared_memory_create(shared_memory_t *shm, size_t page_count, uint32_t flags, pid_t owner_pid, shm_id_t *out_id) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;

    if (out_id == NULL || page_count == 0 || owner_pid == 0)
        return ERR_INVALID_ARG;
    
    shm_segment_t seg;
    memset(&seg, 0, sizeof(shm_segment_t));

    seg.id = data->last_shm_id + 1;
    data->last_shm_id += 1;

    seg.page_count = page_count;
    seg.phys_pages_array = kmalloc(page_count * sizeof(phys_addr_t));
    if (seg.phys_pages_array == NULL)
        return ERR_NO_MEMORY;
    memset(seg.phys_pages_array, 0, page_count * sizeof(phys_addr_t));
    
    for (size_t i = 0; i < page_count; i++) {
        phys_addr_t paddr = data->allocator->allocate(data->allocator, 1);
        if (paddr == 0) {
            release_segment_pages_and_heap(data, &seg);
            return ERR_NO_MEMORY;
        }
        seg.phys_pages_array[i] = paddr;
    }

    seg.owner_pid = owner_pid;
    seg.flags = flags;
    seg.ref_count = 0; // the owner will map and retain this
    seg.owner_destroyed = false;

    error_t err = dyntable_append(&data->segments_table, &seg);
    if (err) { 
        release_segment_pages_and_heap(data, &seg);
        return err;
    }

    *out_id = seg.id;
    return OK;
}

static error_t shared_memory_get_info(shared_memory_t *shm, shm_id_t id, shm_seg_info_t *out_info) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;
    
    if (out_info == NULL)
        return ERR_INVALID_ARG;
    
    size_t index = 0;
    shm_segment_t *seg = find_segment_by_id(data, id, &index);
    if (seg == NULL)
        return ERR_NOT_FOUND;

    out_info->id              = seg->id;
    out_info->flags           = seg->flags;
    out_info->owner_pid       = seg->owner_pid;
    out_info->page_count      = seg->page_count;
    out_info->ref_count            = seg->ref_count;
    out_info->owner_destroyed = seg->owner_destroyed;
    return OK;
}

static error_t shared_memory_get_phpages(shared_memory_t *shm, shm_id_t id, const phys_addr_t **out_addr, size_t *out_count) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;
    
    if (out_addr == NULL || out_count == NULL)
        return ERR_INVALID_ARG;
    
    size_t index = 0;
    shm_segment_t *seg = find_segment_by_id(data, id, &index);
    if (seg == NULL)
        return ERR_NOT_FOUND;

    *out_addr = seg->phys_pages_array;
    *out_count = seg->page_count;
    return OK;
}

static error_t shared_memory_retain(shared_memory_t *shm, shm_id_t id) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;
    
    size_t index = 0;
    shm_segment_t *seg = find_segment_by_id(data, id, &index);
    if (seg == NULL)
        return ERR_NOT_FOUND;

    // can we really retain it, or is it dying?
    if (seg->owner_destroyed)
        return ERR_TERMINATED;
    
    seg->ref_count++;
    return OK;
}

static error_t shared_memory_release(shared_memory_t *shm, shm_id_t id) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;
    
    size_t index = 0;
    shm_segment_t *seg = find_segment_by_id(data, id, &index);
    if (seg == NULL)
        return ERR_NOT_FOUND;

    if (seg->ref_count == 0) {
        log_warn("Releasing shm id %d, with ref count of zero", id);
        return OK;
    }

    seg->ref_count--;
    if (seg->ref_count == 0) {
        release_segment_pages_and_heap(data, seg);

        if (seg->owner_destroyed) {
            // we need to remove it as well
            dyntable_remove(&data->segments_table, index);
        }
    }

    return OK;
}

static error_t shared_memory_destroy(shared_memory_t *shm, shm_id_t id, pid_t caller) {
    ASSERT(shm != NULL && shm->private_data != NULL);
    shared_memory_data_t *data = (shared_memory_data_t *)shm->private_data;
    
    size_t index = 0;
    shm_segment_t *seg = find_segment_by_id(data, id, &index);
    if (seg == NULL)
        return ERR_NOT_FOUND;

    if (caller != seg->owner_pid)
        return ERR_NOT_PERMITTED;

    if (seg->owner_destroyed)
        return ERR_TERMINATED;

    seg->owner_destroyed = true;

    // owner is destroying this segment, but there may be others that use it.
    if (seg->ref_count == 0) {
        release_segment_pages_and_heap(data, seg);
        dyntable_remove(&data->segments_table, index);
    }

    return OK;
}

// -------------------------------------------------------------------

static shared_memory_t static_shared_memory;
static shared_memory_data_t static_shared_memory_data; // allocated in data segment to avoid needing a heap

static void shared_memory_initialize(
    shared_memory_t *shm,
    shared_memory_data_t *data,
    page_allocator_t *allocator
) { 
    ASSERT(shm != NULL && data != NULL && allocator != NULL);

    memset(data, 0, sizeof(shared_memory_data_t));
    data->allocator = allocator;
    dyntable_initialize(&data->segments_table, sizeof(shm_segment_t));

    // finally, the actual structure
    memset(shm, 0, sizeof(shared_memory_t));
    shm->create       = shared_memory_create;
    shm->get_info     = shared_memory_get_info;
    shm->get_phpages  = shared_memory_get_phpages;
    shm->retain       = shared_memory_retain;
    shm->release      = shared_memory_release;
    shm->destroy      = shared_memory_destroy;
    shm->private_data = data;
}

shared_memory_t *create_shared_memory(
    page_allocator_t *allocator
) {
    shared_memory_initialize(
        &static_shared_memory,
        &static_shared_memory_data, 
        allocator
    );
    return &static_shared_memory;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

static phys_addr_t mock_alloc_pages[64];
static size_t mock_alloc_index;
static size_t mock_release_count;

static phys_addr_t mock_page_allocate(page_allocator_t *alloc, size_t count) {
    (void)alloc;
    if (count != 1 || mock_alloc_index + 1 > 64) {
        return 0;
    }
    phys_addr_t addr = (phys_addr_t)(uintptr_t)(0x100000 + mock_alloc_index * 0x1000);
    mock_alloc_pages[mock_alloc_index++] = addr;
    return addr;
}

static error_t mock_page_release(page_allocator_t *alloc, phys_addr_t addr, size_t count) {
    (void)alloc;
    (void)addr;
    (void)count;
    mock_release_count++;
    return OK;
}

static void reset_mock_allocator(page_allocator_t *alloc) {
    memset(alloc, 0, sizeof(*alloc));
    memset(mock_alloc_pages, 0, sizeof(mock_alloc_pages));
    mock_alloc_index = 0;
    mock_release_count = 0;
    alloc->allocate = mock_page_allocate;
    alloc->release = mock_page_release;
}

static void test_initialization(void) {
    page_allocator_t alloc;
    shared_memory_t shm;
    shared_memory_data_t data;

    reset_mock_allocator(&alloc);
    shared_memory_initialize(&shm, &data, &alloc);

    ASSERT(shm.private_data == &data);
    ASSERT(data.allocator == &alloc);
    ASSERT(shm.create != NULL);
    ASSERT(shm.get_info != NULL);
    ASSERT(shm.retain != NULL);
    ASSERT(shm.release != NULL);
    ASSERT(shm.destroy != NULL);
}

static void test_create_get_info_and_destroy_unshared(void) {
    page_allocator_t alloc;
    shared_memory_t shm;
    shared_memory_data_t data;
    shm_id_t id = 0;
    shm_seg_info_t info;

    reset_mock_allocator(&alloc);
    shared_memory_initialize(&shm, &data, &alloc);

    ASSERT(shm.create(&shm, 4, 0, 10, &id) == OK);
    ASSERT(shm.get_info(&shm, id, &info) == OK);
    ASSERT(info.id == id);
    ASSERT(info.owner_pid == 10);
    ASSERT(info.page_count == 4);
    ASSERT(info.ref_count == 0);
    ASSERT(info.owner_destroyed == false);

    ASSERT(shm.destroy(&shm, id, 99) == ERR_NOT_PERMITTED);
    ASSERT(shm.destroy(&shm, id, 10) == OK);
    ASSERT(mock_release_count == 4);
    ASSERT(shm.get_info(&shm, id, &info) == ERR_NOT_FOUND);
}

static void test_retain_release_deferred_destroy_and_get_phpages(void) {
    page_allocator_t alloc;
    shared_memory_t shm;
    shared_memory_data_t data;
    shm_id_t id = 0;
    shm_seg_info_t info;
    const phys_addr_t *frames = NULL;
    size_t count = 0;

    reset_mock_allocator(&alloc);
    shared_memory_initialize(&shm, &data, &alloc);

    ASSERT(shm.create(&shm, 4, 0, 10, &id) == OK);
    ASSERT(shm.get_phpages(&shm, id, &frames, &count) == OK);
    ASSERT(frames != NULL && count == 4);

    ASSERT(shm.retain(&shm, id) == OK);
    ASSERT(shm.retain(&shm, id) == OK);
    ASSERT(shm.get_info(&shm, id, &info) == OK);
    ASSERT(info.ref_count == 2);

    ASSERT(shm.destroy(&shm, id, 10) == OK);
    ASSERT(mock_release_count == 0);
    ASSERT(shm.get_info(&shm, id, &info) == OK);
    ASSERT(info.owner_destroyed == true);

    ASSERT(shm.release(&shm, id) == OK);
    ASSERT(mock_release_count == 0);

    ASSERT(shm.release(&shm, id) == OK);
    ASSERT(mock_release_count == 4);
    ASSERT(shm.get_info(&shm, id, &info) == ERR_NOT_FOUND);
}

static void test_null_guards(void) {
    page_allocator_t alloc;
    shared_memory_t shm;
    shared_memory_data_t data;
    shm_seg_info_t info;

    reset_mock_allocator(&alloc);
    shared_memory_initialize(&shm, &data, &alloc);

    ASSERT(shm.create(&shm, 1, 0, 10, NULL) == ERR_INVALID_ARG);
    ASSERT(shm.get_info(&shm, 1, NULL) == ERR_INVALID_ARG);
    ASSERT(shm.get_info(&shm, 999, &info) == ERR_NOT_FOUND);
    ASSERT(shm.retain(&shm, 999) == ERR_NOT_FOUND);
    ASSERT(shm.release(&shm, 999) == ERR_NOT_FOUND);
    ASSERT(shm.destroy(&shm, 999, 10) == ERR_NOT_FOUND);
}

void shared_memory_unit_tests(void) {
    log_info("Running shared_memory unit tests...");

    RUN_TEST(test_initialization);
    RUN_TEST(test_create_get_info_and_destroy_unshared);
    RUN_TEST(test_retain_release_deferred_destroy_and_get_phpages);
    RUN_TEST(test_null_guards);
}

#endif // INCLUDE_UNIT_TESTS
