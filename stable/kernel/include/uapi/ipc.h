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

    uint32_t msg; // application dependent
    union {
        struct {
            uint32_t n1;
            uint32_t n2;
            uint32_t n3;
            uint32_t n4;
        } nums;
        uint8_t bytes[16];
        struct {
            uint32_t addr;
            uint32_t size;
        } mem;
    } args;
} ipc_message_t;
