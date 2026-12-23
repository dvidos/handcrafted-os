#pragma once

#include <kernel/svc_reg.h>


int svc_register_as(service_id_t id);
int svc_unregister(service_id_t id);
int svc_lookup(service_id_t id, uint32_t *out_pid);
int svc_stat(service_id_t id, struct svc_info *out);

