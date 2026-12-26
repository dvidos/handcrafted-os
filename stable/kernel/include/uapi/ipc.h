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
            uint32_t u1;
            uint32_t u2;
            uint32_t u3;
            uint32_t u4;
        } nums;
        struct {
            uint16_t n1;
            uint16_t n2;
            uint16_t n3;
            uint16_t n4;
            uint16_t n5;
            uint16_t n6;
            uint16_t n7;
            uint16_t n8;
        } shorts;
        uint8_t bytes[16];
        struct {
            uint32_t addr;
            uint32_t size;
        } mem;
    } args;
} ipc_message_t;
