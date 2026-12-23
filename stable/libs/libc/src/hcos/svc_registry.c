#include "../libc_internal.h"


int svc_register_as(service_id_t id) {
    return syscall(SYS_SVC_REGISTER, id, 0, 0, 0, 0);
}

int svc_unregister(service_id_t id) {
    return syscall(SYS_SVC_UNREGISTER, id, 0, 0, 0, 0);
}

int svc_lookup(service_id_t id, uint32_t *out_pid) {
    return syscall(SYS_SVC_LOOKUP, id, (int)out_pid, 0, 0, 0);
}

int svc_stat(service_id_t id, svc_info_t *out) {
    return syscall(SYS_SVC_INFO, id, (int)out, 0, 0, 0);
}

