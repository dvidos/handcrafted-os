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
            uint32_t a1;
            uint32_t a2;
            uint32_t a3;
            uint32_t a4;
        } args;
        uint8_t bytes[16];
        struct {
            uint32_t address;
            uint32_t size;
        } mem;
    } payload;
} ipc_message_t;
