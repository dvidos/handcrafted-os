#include "svc_registry.h"
#include "../utils/mutex.h"
#include "../klib/string.h"


static lock_t services_lock;

// static array for now. one day, all these will be expandable
#define MAX_SERVICES   16
static struct svc_info registry[MAX_SERVICES];

// --------------------------------------

static int find_svc(service_id_t sid) {
    for (int i = 0; i < MAX_SERVICES; i++) {
        if (registry[i].sid == sid)
            return i;
    }
    return -1;
}

static int find_empty_service_slot() {
    for (int i = 0; i < MAX_SERVICES; i++) {
        if (registry[i].sid == 0)
            return i;
    }
    return -1;
}

static void set_service_slot(int slot_id, service_id_t sid, pid_t pid, uint32_t flags) {
    registry[slot_id].sid = sid;
    registry[slot_id].pid = pid;
    registry[slot_id].generation = 1;
    registry[slot_id].flags = flags;
}

static void clear_service_slot(int slot_id) {
    memset(&registry[slot_id], 0, sizeof(struct svc_info));
}

// --------------------------------------

error_t svc_register(service_id_t sid, pid_t pid, uint32_t flags) {
    error_t err = OK;
    mutex_acquire(&services_lock);

    int slot = find_svc(sid);
    if (slot == -1) {

        // not found, find a slot to register
        slot = find_empty_service_slot();
        if (slot == -1) {
            err = ERR_HANDLES_EXHAUSTED;
            goto exit;
        }

        // new slot found
        set_service_slot(slot, sid, pid, flags);

    } else {

        // conflict, let's see if it's the same
        if (registry[slot].pid == pid)
            goto exit;

        // not the same, this is a failure
        err = ERR_ALREADY_EXISTS;
        goto exit;
    }

exit:
    mutex_release(&services_lock);
    return err;
}

error_t svc_unregister(service_id_t sid, pid_t caller) {
    error_t err = OK;
    mutex_acquire(&services_lock);

    int slot = find_svc(sid);
    if (slot == -1) {
        err = ERR_NOT_FOUND;
        goto exit;
    }

    // allow only caller to unregister
    if (registry[slot].pid != caller) {
        err = ERR_NOT_PERMITTED;
        goto exit;
    }

    clear_service_slot(slot);

exit:
    mutex_release(&services_lock);
    return err;
}

error_t svc_lookup(service_id_t sid, pid_t *out_pid, uint32_t *out_gen) {
    int slot = find_svc(sid);
    if (slot == -1)
        return ERR_NOT_FOUND;

    *out_pid = registry[slot].pid;
    *out_gen = registry[slot].generation;

    return OK;
}

error_t svc_stat(service_id_t sid, svc_info_t *out) {
    int slot = find_svc(sid);
    if (slot == -1)
        return ERR_NOT_FOUND;

    memcpy(out, &registry[slot], sizeof(svc_info_t));

    return OK;
}

void svc_process_exited(pid_t pid) {
    // find using pid
    for (int i = 0; i < MAX_SERVICES; i++) {
        if (registry[i].pid == pid) {
            mutex_acquire(&services_lock);
            clear_service_slot(i);
            mutex_release(&services_lock);
            return;
        }
    }
}