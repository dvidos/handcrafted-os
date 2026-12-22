#ifndef _SYS_SVC_H
#define _SYS_SVC_H

#include "../include/ctypes.h"
#include "../include/uapi/errors.h"


typedef uint32_t svc_id_t;

enum {
    SVC_GSERVER = 1u, // compositor, graphics server
    SVC_NETD    = 2u,
    SVC_PRINTD  = 3u
};

enum svc_flags {
    SVC_FLAG_REPLACE = 1u << 0, /* allow takeover only if prior owner is dead */
    SVC_FLAG_LOCKED  = 1u << 1  /* prevent unregister until owner exits */
};

typedef struct svc_info {
    svc_id_t sid;
    pid_t    pid;
    uint32_t generation;
    uint32_t flags;
} svc_info_t;

error_t svc_register(svc_id_t id, pid_t pid, uint32_t flags);
error_t svc_unregister(svc_id_t id);
error_t svc_lookup(svc_id_t id, pid_t *out_pid, uint32_t *out_gen);
error_t svc_stat(svc_id_t id, struct svc_info *out);
void    svc_process_exited(pid_t pid);

#endif
