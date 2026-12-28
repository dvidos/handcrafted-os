#pragma once
#include "base.h"


// this for binary messages (structs memcopied)
#define IPC_BYTES_SIZE     (6*sizeof(uint32_t))


typedef enum ipc_header_flags {
    IHF_NONE        = 0,
    IHF_NEEDS_REPLY = 1,
} ipc_header_flags_t;


typedef struct ipc_message {
    struct {
        uint32_t sender;
        uint32_t flags;
    } header;

    int16_t msg_no;         // application dependent
    int16_t reply_status;   // used in reply, as in RPC

    union {
        struct {
            int32_t n1;
            int32_t n2;
            int32_t n3;
            int32_t n4;
            int32_t n5;
            int32_t n6;
        } args;
        uint8_t bytes[IPC_BYTES_SIZE];
    };
} ipc_message_t;

_Static_assert(sizeof(ipc_message_t) == 36, "size of IPC message must be fixed");
