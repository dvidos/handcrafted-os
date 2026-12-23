#ifndef _SYS_SVC_REGISTRY_H
#define _SYS_SVC_REGISTRY_H

#include "../include/ctypes.h"
#include "../include/uapi/errors.h"
#include "../include/uapi/svc_reg.h"


enum svc_flags {
    SVC_FLAG_REPLACE = 1u << 0,
    SVC_FLAG_LOCKED  = 1u << 1,
};

error_t svc_register(service_id_t id, pid_t pid, uint32_t flags);
error_t svc_unregister(service_id_t id, pid_t caller);
error_t svc_lookup(service_id_t id, pid_t *out_pid, uint32_t *out_gen);
error_t svc_stat(service_id_t id, svc_info_t *out);
void    svc_process_exited(pid_t pid);

#endif
