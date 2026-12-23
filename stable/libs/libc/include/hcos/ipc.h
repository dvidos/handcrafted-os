#include <kernel/ipc.h>  // structure of ipc_message


int ipc_send(uint32_t target_pid, ipc_message_t *message);
int ipc_receive(uint32_t *out_sender_pid, ipc_message_t *out_msg);
int ipc_send_receive(uint32_t target_pid, ipc_message_t *message);
int ipc_reply(uint32_t target_pid, ipc_message_t *response);
