#include "process.h"
#include "../procman/proclist.h"
#include "../procman/scheduler.h"
#include "../multitask.h"
#include "../../drivers/timer.h"
#include "../../utils/assert.h"
#include "../../logger/logger.h"


MODULE("PROC_BLCK", LOG_LEVEL_INFO);
// MODULE("PROC_BLCK", LOG_LEVEL_TRACE);


// a task can ask to sleep for some time
void proc_sleep(process_t *proc, int milliseconds) {
    ASSERT(proc != NULL);
    log_debug("process %s[%d] sleeping for %d msecs", proc->name, proc->pid, milliseconds);
    if (milliseconds <= 0)
        return;

    // log_trace("process %s going to sleep for %d msecs", running_process()->name, milliseconds);
    proc->wake_up_time = timer_get_uptime_msecs() + milliseconds;
    proc->state = BLOCKED;
    proc->block_reason = SLEEPING;
    proc->block_channel = NULL;

    // keep the earliest wake up time, useful for fast comparison
    advice_on_next_wake_up_time(proc->wake_up_time);
    
    proclist_append(&blocked_list, proc);
    schedule_another_process(); // allow someone else to run
}

// this is how the running task can block itself
void proc_block(process_t *proc, enum block_reasons reason, void *channel) {
    // we assume the process is in no runlist
    ASSERT(proc == running_proc);

    proc->state = BLOCKED;
    proc->block_reason = reason;
    proc->block_channel = channel;
    proclist_append(&blocked_list, proc);
    log_trace("process %s[%d] got blocked, reason %s, channel %p", proc->name, proc->pid, str_block_reason(reason), channel);
    schedule_another_process(); // allow someone else to run
}


// this is how someone can unblock a different process
void proc_unblock(process_t *proc) {
    if (proc->state != BLOCKED)
        return;

    proclist_remove(&blocked_list, proc);
    proc->state = READY;
    proc->block_reason = 0;
    proc->block_channel = NULL;
    proclist_prepend(&ready_lists[proc->priority], proc);

    log_trace("process %s[%d] unblocked and added to ready list", proc->name, proc->pid);

    // if the running process has a lower priority than the new task,
    // let's preempt it, as we are higher priority, 
    // otherwise, wait till timeshare expiration
    if (running_process()->priority > proc->priority)
        schedule_another_process();
}

// this is how someone can unblock a process by reason
void unblock_process_that(enum block_reasons block_reason, void *block_channel) {
    log_trace("unblock_process_that(block_reason=%d (%s), channel=%p)", block_reason, str_block_reason(block_reason), block_channel);

    if (blocked_list.head == NULL)
        return;

    process_t *proc = blocked_list.head;
    while (proc != NULL) {
        if (proc->block_reason == block_reason && proc->block_channel == block_channel) {
            log_trace("process %s getting unblocked", proc->name);
            proclist_remove(&blocked_list, proc);
            proc->state = READY;
            proc->block_reason = 0;
            proc->block_channel = NULL;
            proclist_prepend(&ready_lists[proc->priority], proc);
            break;
        }
        proc = proc->list_next;
    }

    // if the running process has a lower priority than the new task,
    // let's preempt it, as we are higher priority, 
    // otherwise, wait till timeshare expiration
    if (proc != NULL && running_process()->priority > proc->priority)
        schedule_another_process();
}
