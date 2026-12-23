#include "process.h"
#include "../../utils/assert.h"
#include "../../klib/string.h"
#include "../../memory/kheap/kheap.h"
#include "../../filesys/vfs_api.h"
#include "../../filesys/vfs_objects/mount_table.h"

MODULE("PROC_IPC", LOG_LEVEL_WARN);

static inline bool message_queue_is_empty(process_t *proc) {
    return proc->ipc_messages_count == 0;
}

static inline bool message_queue_is_full(process_t *proc) {
    return proc->ipc_messages_count >= MAX_IPC_MESSAGES;
}

static inline void append_message_to_queue(process_t *proc, ipc_message_t *msg) {
    ASSERT(!message_queue_is_full(proc));
    memcpy(&proc->ipc_messages[proc->ipc_messages_count], msg, sizeof(ipc_message_t));
    proc->ipc_messages_count++;
}

static inline void extract_message_from_queue(process_t *proc, ipc_message_t *msg) {
    ASSERT(!message_queue_is_empty(proc));

    memcpy(msg, &proc->ipc_messages[0], sizeof(ipc_message_t));
    proc->ipc_messages_count--;

    // shift the rest up
    memmove(&proc->ipc_messages[0], &proc->ipc_messages[1], proc->ipc_messages_count * sizeof(ipc_message_t));
}

// ---------------------------------------------

error_t proc_send(process_t *sender, process_t *recipient, ipc_message_t *message) {
    // enqueue into target's message queue, block until they have space
    ASSERT(sender != NULL);
    ASSERT(recipient != NULL);
    ASSERT(message != NULL);

    if (recipient->state == TERMINATED)
        return ERR_TERMINATED;
    message->header.sender = sender->pid;
    message->header.flags = IHF_NONE;
    
    while (true) {
        if (!message_queue_is_full(recipient)) {
            append_message_to_queue(recipient, message);

            if (recipient->state == BLOCKED && recipient->block_reason == IPC_RECEIVE)
                proc_unblock(recipient);

            return OK;
        }
        
        // sleep on the queue having space
        proc_block(sender, IPC_WAIT_SEND, recipient);
    }
}

error_t proc_receive(process_t *proc, ipc_message_t *message) {
    // return message from queue, block until there is a message
    ASSERT(proc != NULL);
    ASSERT(message != NULL);

    while (true) {
        if (!message_queue_is_empty(proc)) {
            extract_message_from_queue(proc, message);

            // wake any possible senders waiting to send to us
            unblock_process_that(IPC_WAIT_SEND, proc);
            return OK;
        }

        // sleep on anybody sending something
        proc_block(proc, IPC_RECEIVE, NULL);
    }
}

error_t proc_send_receive(process_t *sender, process_t *recipient, ipc_message_t *message) {
    // in one syscall, send a message, sleep on reply, extract reply
    // callee assumed to use reply()
    // wake up from reply, return to caller

    ASSERT(sender != NULL);
    ASSERT(recipient != NULL);
    ASSERT(message != NULL);

    if (recipient->state == TERMINATED)
        return ERR_TERMINATED;
    
    message->header.sender = sender->pid;
    message->header.flags = IHF_NEEDS_REPLY;

    // first send the message
    while (true) {
        if (!message_queue_is_full(recipient)) {
            append_message_to_queue(recipient, message);

            if (recipient->state == BLOCKED && recipient->block_reason == IPC_RECEIVE)
                proc_unblock(recipient);

            break;
        }

        // sleep on the queue having space
        proc_block(sender, IPC_WAIT_SEND, recipient);
    }

    // wait for reply, then copy to the passed message structure
    proc_block(sender, IPC_WAIT_REPLY, recipient);
    memcpy(message, &sender->ipc_reply, sizeof(ipc_message_t));

    return OK;
}

error_t proc_reply(process_t *sender, process_t *recipient, ipc_message_t *response) {
    // works on send_receive() calls, allows server to immediately answer to sender, without send()
    // if the sender is not ready, an error is returned to the server

    ASSERT(sender != NULL);
    ASSERT(recipient != NULL);
    ASSERT(response != NULL);

    bool waiting_reply_from_us = 
        recipient->state == BLOCKED && 
        recipient->block_reason == IPC_WAIT_REPLY && 
        recipient->block_channel == sender;
    if (!waiting_reply_from_us)
        return ERR_RECIPIENT_NOT_READY;

    response->header.sender = sender->pid;
    response->header.flags = 0;
    memcpy(&recipient->ipc_reply, response, sizeof(ipc_message_t));
    unblock_process_that(IPC_WAIT_REPLY, sender);
    proc_yield(sender); // reply does not block, but at least yields for faster processing.

    return OK;
}
