#pragma once
#include "base.h"


typedef struct ipc_message {
    pid_t sender;
    uint32_t type; // application dependent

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
