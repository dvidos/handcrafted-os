#include "dyntable.h"
#include "../utils/assert.h"
#include "../memory/kheap/kheap.h"
#include "../klib/string.h"
#include "../logger/logger.h"


MODULE("DYNTBL", LOG_LEVEL_INFO);


error_t dyntable_initialize(dyntable_t *dt, size_t item_size) {
    ASSERT(dt != NULL);
    ASSERT(item_size > 0);

    if (dt->slab != NULL)
        return ERR_INVALID_ARG;
    
    memset(dt, 0, sizeof(dyntable_t));
    dt->item_size = item_size;
    dt->count = 0;
    dt->capacity = 8;
    dt->slab = kmalloc(dt->capacity * dt->item_size);
    if (dt->slab == NULL)
        return ERR_NO_MEMORY;
    
    return OK;
}

size_t dyntable_count(dyntable_t *dt) {
    ASSERT(dt != NULL);
    return dt->count;
}

void *dyntable_item_ptr(dyntable_t *dt, size_t index) {
    ASSERT(dt != NULL);
    return dt->slab + (dt->item_size * index);
}

static error_t expand_capacity(dyntable_t *dt) {

    size_t new_cap = dt->capacity * 2;
    void *new_slab = krealloc(dt->slab, new_cap * dt->item_size);
    if (new_slab == NULL)
        return ERR_NO_MEMORY;
    
    dt->slab = new_slab;
    dt->capacity = new_cap;
    return OK;
}

error_t dyntable_append(dyntable_t *dt, const void *item) {
    ASSERT(dt != NULL);
    
    if (dt->count >= dt->capacity) {
        error_t err = expand_capacity(dt);
        if (err) return err;
    }

    memcpy(dt->slab + (dt->count * dt->item_size), item, dt->item_size);
    dt->count++;
    return OK;
}

error_t dyntable_write(dyntable_t *dt, size_t index, const void *item) {
    ASSERT(dt != NULL);

    // edge case
    if (index == dt->count)
        return dyntable_append(dt, item);

    if (index > dt->count)
        return ERR_INVALID_ARG;


    memcpy(dt->slab + (index * dt->item_size), item, dt->item_size);
    return OK;
}

error_t dyntable_read(dyntable_t *dt, size_t index, void *buffer) {
    ASSERT(dt != NULL);

    if (index >= dt->count)
        return ERR_INVALID_ARG;

    memcpy(buffer, dt->slab + (index * dt->item_size), dt->item_size);
    return OK;
}

error_t dyntable_remove(dyntable_t *dt, size_t index) {
    ASSERT(dt != NULL);
    
    if (index >= dt->count)
        return ERR_INVALID_ARG;

    // if not the last item, we'll need to shift things up
    // e.g. delete 2nd (index==1) of 3 items
    if (index < dt->count - 1) {
        memmove(
            dt->slab + ((index + 0) * dt->item_size),
            dt->slab + ((index + 1) * dt->item_size),
            (dt->count - index - 1) * dt->item_size
        );
    }

    dt->count--;
    return OK;
}

void *dyntable_find(dyntable_t *dt, dyntable_finder_t finder, void *find_target) {
    ASSERT(dt != NULL);
    ASSERT(finder != NULL);

    for (size_t i = 0; i < dt->count; i++) {
        void *item = dt->slab + (i * dt->item_size);
        if (finder(item, find_target))
            return item;
    }

    return NULL;
}

error_t dyntable_cleanup(dyntable_t *dt) {
    ASSERT(dt != NULL);

    if (dt->slab != NULL)
        kfree(dt->slab);
    memset(dt, 0, sizeof(dyntable_t));
    return OK;
}


#ifdef INCLUDE_UNIT_TESTS

typedef struct {
    uint32_t id;
    uint8_t  payload[12];
} test_rec_t;

static bool find_by_id(void *item, void *target) {
    test_rec_t *rec = (test_rec_t *)item;
    uint32_t wanted = *(uint32_t *)target;
    return rec->id == wanted;
}

static void test_dyntable_initializes_correctly(void) {
    dyntable_t tbl;
    memset(&tbl, 0, sizeof(tbl));

    error_t err = dyntable_initialize(&tbl, sizeof(test_rec_t));
    ASSERT(err == OK);
    ASSERT(tbl.capacity == 8);
    ASSERT(tbl.count == 0);
    ASSERT(tbl.item_size == sizeof(test_rec_t));
    ASSERT(tbl.slab != NULL);

    ASSERT(dyntable_cleanup(&tbl) == OK);
    ASSERT(tbl.slab == NULL);
    ASSERT(tbl.capacity == 0);
    ASSERT(tbl.count == 0);
}

static void test_dyntable_initialize_rejects_non_null_slab(void) {
    dyntable_t tbl;
    uint8_t dummy = 1;
    tbl.slab = &dummy;

    error_t err = dyntable_initialize(&tbl, 16);
    ASSERT(err == ERR_INVALID_ARG);
}

static void test_dyntable_append_read_write_and_growth(void) {
    dyntable_t tbl;
    memset(&tbl, 0, sizeof(tbl));
    ASSERT(dyntable_initialize(&tbl, sizeof(test_rec_t)) == OK);

    /* Trigger expand_capacity() past initial capacity of 8 */
    for (uint32_t i = 0; i < 20; i++) {
        test_rec_t rec = { .id = i * 10 };
        rec.payload[0] = (uint8_t)(i & 0xFF);
        ASSERT(dyntable_append(&tbl, &rec) == OK);
    }

    ASSERT(dyntable_count(&tbl) == 20);
    ASSERT(tbl.capacity >= 24);

    test_rec_t out;
    ASSERT(dyntable_read(&tbl, 0, &out) == OK);
    ASSERT(out.id == 0);
    ASSERT(dyntable_read(&tbl, 19, &out) == OK);
    ASSERT(out.id == 190);
    ASSERT(dyntable_read(&tbl, 20, &out) == ERR_INVALID_ARG);

    /* Overwrite in-place */
    test_rec_t replacement = { .id = 9999 };
    ASSERT(dyntable_write(&tbl, 5, &replacement) == OK);
    ASSERT(dyntable_read(&tbl, 5, &out) == OK);
    ASSERT(out.id == 9999);

    /* Write at index == count appends */
    test_rec_t appended = { .id = 7777 };
    ASSERT(dyntable_write(&tbl, dyntable_count(&tbl), &appended) == OK);
    ASSERT(dyntable_count(&tbl) == 21);

    /* Out-of-bounds write */
    ASSERT(dyntable_write(&tbl, 99, &appended) == ERR_INVALID_ARG);

    ASSERT(dyntable_cleanup(&tbl) == OK);
}

static void test_dyntable_remove_middle_and_last(void) {
    dyntable_t tbl;
    memset(&tbl, 0, sizeof(tbl));
    ASSERT(dyntable_initialize(&tbl, sizeof(uint32_t)) == OK);

    for (uint32_t i = 0; i < 4; i++) {
        ASSERT(dyntable_append(&tbl, &i) == OK);
    }

    /* Remove middle element (index 1 -> shifts 2, 3 down) */
    ASSERT(dyntable_remove(&tbl, 1) == OK);
    ASSERT(dyntable_count(&tbl) == 3);

    uint32_t v = 0;
    ASSERT(dyntable_read(&tbl, 0, &v) == OK && v == 0);
    ASSERT(dyntable_read(&tbl, 1, &v) == OK && v == 2);
    ASSERT(dyntable_read(&tbl, 2, &v) == OK && v == 3);

    /* Remove last element */
    ASSERT(dyntable_remove(&tbl, 2) == OK);
    ASSERT(dyntable_count(&tbl) == 2);

    /* Out-of-bounds remove */
    ASSERT(dyntable_remove(&tbl, 2) == ERR_INVALID_ARG);

    ASSERT(dyntable_cleanup(&tbl) == OK);
}

static void test_dyntable_find_and_foreach(void) {
    dyntable_t tbl;
    memset(&tbl, 0, sizeof(tbl));
    ASSERT(dyntable_initialize(&tbl, sizeof(test_rec_t)) == OK);

    for (uint32_t i = 1; i <= 5; i++) {
        test_rec_t rec = { .id = i * 100 };
        ASSERT(dyntable_append(&tbl, &rec) == OK);
    }

    uint32_t target = 300;
    test_rec_t *found = (test_rec_t *)dyntable_find(&tbl, find_by_id, &target);
    ASSERT(found != NULL);
    ASSERT(found->id == 300);

    uint32_t missing = 999;
    ASSERT(dyntable_find(&tbl, find_by_id, &missing) == NULL);

    uint32_t sum = 0;
    dyntable_foreach(&tbl, test_rec_t, entry) {
        sum += entry->id;
    }
    ASSERT(sum == 1500);

    ASSERT(dyntable_cleanup(&tbl) == OK);
}

void dyntable_unit_tests(void) {
    RUN_TEST(test_dyntable_initializes_correctly);
    RUN_TEST(test_dyntable_initialize_rejects_non_null_slab);
    RUN_TEST(test_dyntable_append_read_write_and_growth);
    RUN_TEST(test_dyntable_remove_middle_and_last);
    RUN_TEST(test_dyntable_find_and_foreach);
}

#endif
