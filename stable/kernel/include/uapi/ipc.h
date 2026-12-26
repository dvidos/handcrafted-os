#pragma once
#include "base.h"

typedef enum ipc_header_flags {
    IHF_NONE        = 0,
    IHF_NEEDS_REPLY = 1,
} ipc_header_flags_t;


typedef struct ipc_message {
    struct {
        pid_t sender;
        ipc_header_flags_t flags;
    } header;

    uint32_t msg_no; // application dependent
    union {
        struct {
            short s1;
            short s2;
            short s3;
            short s4;
            short s5;
            short s6;
        } args;
    };
} ipc_message_t;
