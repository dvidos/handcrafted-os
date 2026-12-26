#pragma once
#include "base.h"


typedef enum {
    SVC_GUI_SERVER = 1u, // compositor, graphics server
    SVC_NETD    = 2u, // network server (?)
    SVC_PRINTD  = 3u  // print server etc
} service_id_t;

typedef struct svc_info {
    service_id_t sid;
    uint32_t     pid;
    uint32_t     generation;
    uint32_t     flags;
} svc_info_t;
