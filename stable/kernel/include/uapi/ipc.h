#pragma once
#include "base.h"


// this for binary messages (structs memcopied)
#define IPC_BYTES_SIZE     (6*sizeof(u32))


typedef enum ipc_header_flags {
    IHF_NONE        = 0,
    IHF_NEEDS_REPLY = 1,
} ipc_header_flags_t;


typedef struct ipc_message {
    struct {
        u32 sender;
        u32 flags;
    } header;

    i16 msg_no;         // application dependent
    i16 reply_status;   // used in reply, as in RPC

    union {
        struct {
            i32 n1;
            i32 n2;
            i32 n3;
            i32 n4;
            i32 n5;
            i32 n6;
        } args;
        u8 bytes[IPC_BYTES_SIZE];
    };
} ipc_message_t;

_Static_assert(sizeof(ipc_message_t) == 36, "size of IPC message must be fixed");
