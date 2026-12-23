#include "../libc_internal.h"

int ipc_send(uint32_t target_pid, ipc_message_t *message) {
    return syscall(SYS_IPC_SEND, target_pid, (int)message, 0, 0, 0);
}

int ipc_receive(uint32_t *out_sender_pid, ipc_message_t *out_msg) {
    return syscall(SYS_IPC_RECEIVE, (int)out_sender_pid, (int)out_msg, 0, 0, 0);
}

int ipc_send_receive(uint32_t target_pid, ipc_message_t *message) {
    return syscall(SYS_IPC_SEND_RCV, target_pid, (int)message, 0, 0, 0);
}

int ipc_reply(uint32_t target_pid, ipc_message_t *response) {
    return syscall(SYS_IPC_REPLY, target_pid, (int)response, 0, 0, 0);
}
