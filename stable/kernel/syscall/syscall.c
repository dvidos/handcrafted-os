#include "../arch/cpu.h"
#include "../include/uapi/errors.h"
#include "../logger/logger.h"
#include "../drivers/clock.h"
#include "../drivers/timer.h"
#include "../proc/process/process.h"
#include "../proc/procman/proclist.h"
#include "../klib/string.h"
#include "../services/svc_registry.h"

#include "../include/uapi/syscall.h"
#include "../include/uapi/time.h"
#include "../include/uapi/svc_reg.h"

MODULE("SYSCALL", LOG_LEVEL_WARN);


// in this file we freely convert from u32 to pointers and vice versa
_Static_assert(sizeof(uint32_t) == sizeof(void *));


static inline void sys_log_entry(process_t *proc, int level, const char *file, int line, uint8_t *buffer) {
    logger_append("SYSLOG", file, line, proc->name, proc->pid, level, "%s", buffer);
}
static inline void sys_log_hex(process_t *proc, int level, uint8_t *address, uint32_t length, uint32_t starting_num) {
    logger_append_hex("SYSLOG", NULL, 0, proc->name, proc->pid, level, address, length, starting_num);
}
static inline void sys_log_proc(process_t *proc, int level) {
    logger_append_using_formatter("SYSLOG", NULL, 0, proc->name, proc->pid, level, "|", proc_log_formatter, proc);
}
static inline virt_addr_t sys_sbrk(int difference) {
    virt_addr_t new_break = 0;
    error_t err = proc_sbrk(running_process(), difference, &new_break);
    return err ? 0 : new_break;
}
static inline int sys_exit(int exit_code) {
    proc_exit(running_process(), exit_code);
    return 0;
}
static inline int sys_sleep(uint32_t milliseconds) {
    proc_sleep(running_process(), milliseconds);
    return 0;
}
static inline int sys_yield() {
    proc_yield(running_process());
    return 0;
}
static inline int sys_get_cwd(char *buffer, int length) {
    return proc_getcwd(running_process(), buffer, length);
}
static inline int sys_chdir(char *path) {
    return proc_chdir(running_process(), path);
}
static inline int sys_open(char *path, int flags) {
    return proc_open(running_process(), path, flags);
}
static inline int sys_read(int handle, char *buffer, int length) {
    return proc_read(running_process(), handle, buffer, length);
}
static inline int sys_write(int handle, char *buffer, int length) {
    return proc_write(running_process(), handle, buffer, length);
}
static inline int sys_seek(int handle, int offset, int origin) {
    return proc_seek(running_process(), handle, offset, origin);
}
static inline int sys_close(int handle) {
    return proc_close(running_process(), handle);
}
static inline int sys_opendir(char *path) {
    return proc_opendir(running_process(), path);
}
static inline int sys_rewinddir(int handle) {
    return proc_rewinddir(running_process(), handle);
}
static inline int sys_readdir(int handle, vfs_dirent_t *dirent) {
    return proc_readdir(running_process(), handle, dirent);
}
static inline int sys_closedir(int handle) {
    return proc_closedir(running_process(), handle);
}
static inline int sys_stat(const char *path, vfs_stat_t *out) {
    return vfs_stat(&running_process()->vfs_ctx, path, out);
}
static inline int sys_fstat(int handle, vfs_stat_t *out) {
    open_file_t *f = proc_get_open_file(running_process(), handle);
    if (f == NULL) return ERR_BAD_FILE;
    return vfs_fstat(f, out);
}
static inline int sys_ioctl(int handle, uint32_t cmd, long arg) {
    open_file_t *f = proc_get_open_file(running_process(), handle);
    if (f == NULL) return ERR_BAD_FILE;
    return vfs_ioctl(f, cmd, arg);
}
static inline int sys_unlink(const char *path) {
    return vfs_unlink(&running_process()->vfs_ctx, path);
}
static inline int sys_mkdir(const char *path) {
    return vfs_mkdir(&running_process()->vfs_ctx, path);
}
static inline int sys_rmdir(const char *path) {
    return vfs_rmdir(&running_process()->vfs_ctx, path);
}
static inline int sys_access(const char *path, int mode) {
    return vfs_access(&running_process()->vfs_ctx, path, mode);
}
static inline int sys_dup(int fd) {
    return proc_dup(running_process(), fd);    
}
static inline int sys_dup2(int fd1, int fd2) { 
    return proc_dup2(running_process(), fd1, running_process(), fd2);
}
static inline int sys_pipe(int fds[]) {
    return proc_pipe(running_process(), fds);
}
static inline int sys_fork() {
    return proc_fork(running_process());
}
static inline int sys_exec(char *path, char **argv, char **envp) {
    return proc_execve(running_process(), path, argv, envp);
}
static inline int sys_spawn(char *path, char **argv, char **envp) {
    return proc_spawnve(running_process(), path, argv, envp);
}
static inline int sys_wait(int *exit_code) {
    return proc_wait(running_process(), exit_code);
}
static inline int sys_wait_pid(pid_t child_pid, int *exit_code, int mode) {
    return proc_waitpid(running_process(), child_pid, exit_code, mode);
}
static inline int sys_get_clocktime(clocktime_t *ct) {

    // translate RTC info structure into libc structure
    real_time_clock_info_t rtc;
    get_real_time_clock(&rtc);

    ct->years = rtc.years;
    ct->months = rtc.months;
    ct->days = rtc.days;
    ct->dow = rtc.dow;
    ct->hours = rtc.hours;
    ct->minutes = rtc.minutes;
    ct->seconds = rtc.seconds;

    return OK;
}
static inline int sys_uptime(uint64_t *msecs) {
    *msecs = timer_get_uptime_msecs();
    return OK;
}
static inline int sys_map_framebuffer(framebuffer_info_t *out_info, void **out_address) {
    error_t err = proc_map_framebuffer(running_process(), out_info, out_address);
    return err ? -1 : 0;
}
static inline int sys_svc_register_as(service_id_t id) {
    pid_t caller_pid = running_process() == NULL ? 0 : running_process()->pid;
    error_t err = svc_register(id, caller_pid, 0);
    return err ? -1 : 0;
}
static inline int sys_svc_unregister(service_id_t id) {
    pid_t caller_pid = running_process() == NULL ? 0 : running_process()->pid;
    error_t err = svc_unregister(id, caller_pid);
    return err ? -1 : 0;
}

static inline int sys_svc_lookup(service_id_t id, uint32_t *out_pid) {
    pid_t registered_pid = 0;
    uint32_t registered_gen = 0;
    error_t err = svc_lookup(id, &registered_pid, &registered_gen);
    if (err)
        return -1;
    *out_pid = registered_pid;
    return 0;
}
static inline int sys_svc_stat(service_id_t id, svc_info_t *out) {
    error_t err = svc_stat(id, out);
    return err ? -1 : 0;
}
static inline int sys_ipc_send(pid_t target_pid, ipc_message_t *message_ptr) {
    process_t *recipient = find_process_by_pid(target_pid);
    if (recipient == NULL)
        return -404;
    return (int)proc_send(running_process(), recipient, message_ptr);
}
static inline int sys_ipc_receive(ipc_message_t *message_ptr) {
    return (int)proc_receive(running_process(), message_ptr);
}
static inline int sys_ipc_send_rcv(pid_t target_pid, ipc_message_t *message_ptr) {
    process_t *recipient = find_process_by_pid(target_pid);
    if (recipient == NULL)
        return -404;
    return proc_send_receive(running_process(), recipient, message_ptr);
}
static inline int sys_ipc_reply(pid_t target_pid, ipc_message_t *response_ptr) {
    process_t *recipient = find_process_by_pid(target_pid);
    if (recipient == NULL)
        return -404;
    return proc_reply(running_process(), recipient, response_ptr);
}
static inline int sys_shm_create(size_t bytes, uint32_t flags, shm_id_t *id_ptr) {
    return proc_shm_create(running_process(), bytes, flags, id_ptr);
}
static inline int sys_shm_map(shm_id_t id, uint32_t flags, uintptr_t *out_addr) {
    return proc_shm_map(running_process(), id, flags, out_addr);
}
static inline int sys_shm_unmap(virt_addr_t addr) {
    return proc_shm_unmap(running_process(), addr);
}
static inline int sys_shm_destroy(shm_id_t id) {
    return proc_shm_destroy(running_process(), id);
}
static inline int sys_shm_info(shm_id_t id, shm_seg_info_t *info_ptr) {
    return proc_shm_info(running_process(), id, info_ptr);
}


void isr_syscall(interrupt_frame_t *frame) {
    
    /* before getting to this function, the assembly isr handler
       has pushed CS, DS and SS into the stack, and will subsequently
       pop the values from the stack. we had 
       cases where the SS value could be overwritten and this caused
       a General Protection Fault, as there was no such Segment Descriptor. 
       Therefore, we hope to catch any clobbed stack cases */
    #define STACK_GUARD_MAGIC_NUMBER   0x1BADCAFE
    volatile int stack_guard = STACK_GUARD_MAGIC_NUMBER;


    // it seems we are in the stack of the user process
    int return_value = 0;
    uint32_t arg0 = frame->eax; // usuallys the sysno
    uint32_t arg1 = frame->ebx;
    uint32_t arg2 = frame->ecx;
    uint32_t arg3 = frame->edx;
    uint32_t arg4 = frame->esi;
    uint32_t arg5 = frame->edi;

    switch (arg0) {
        case SYS_ECHO_TEST:
            return_value = arg1;
            break;
        case SYS_ADD_TEST:
            return_value = arg1 + arg2 + arg3 + arg4 + arg5;
            break;
        case SYS_LOG_ENTRY: // level, file, line, message
            sys_log_entry(running_process(), arg1, (uint8_t *)arg2, arg3, (uint8_t *)arg4);
            break;
        case SYS_LOG_HEX_DUMP: // arg1 = level
            sys_log_hex(running_process(), arg1, (uint8_t *)arg2, (uint32_t)arg3, (uint32_t)arg4);
            break;
        case SYS_LOG_PROC_DUMP: // arg1 = level
            sys_log_proc(running_process(), arg1);
            break;
        case SYS_GET_CWD: // arg1 = buffer, arg2 = buffer len
            return_value = sys_get_cwd((char *)arg1, arg2);
            break;
        case SYS_CHDIR: // arg1 = path
            return_value = sys_chdir((char *)arg1);
            break;
        case SYS_OPEN:   // arg1 = file path, arg2 = flags, returns handle or error<0
            return_value = sys_open((char *)arg1, arg2);
            break;
        case SYS_READ:   // arg1 = handle, arg2 = buffer, arg3 = len, returns len
            return_value = sys_read(arg1, (char *)arg2, arg3);
            break;
        case SYS_WRITE:   // arg1 = handle, arg2 = buffer, arg3 = len, returns len
            return_value = sys_write(arg1, (char *)arg2, arg3);
            break;
        case SYS_SEEK:   // arg1 = handle, arg2 = offset, arg3 = origin, returns new position
            return_value = sys_seek(arg1, arg2, arg3);
            break;
        case SYS_CLOSE:   // arg1 = handle
            return_value = sys_close(arg1);
            break;
        case SYS_OPEN_DIR:   // arg1 = dir path, return handle or error<0
            return_value = sys_opendir((char *)arg1);
            break;
        case SYS_READ_DIR:   // arg1 = handle, arg2 = dentry pointer
            return_value = sys_readdir(arg1, (vfs_dirent_t *)arg2);
            break;
        case SYS_CLOSE_DIR:   // arg1 = handle
            return_value = sys_closedir(arg1);
            break;
        case SYS_TOUCH:   // arg1 = path
            // return_value = vfs_touch((char *)arg1);
            break;
        case SYS_STAT:   // arg1 = path, arg2 = stat struct pointer
            return_value = sys_stat((const char *)arg1, (vfs_stat_t *)arg2);
            break;
        case SYS_FSTAT:   // arg1 = fd, arg2 = stat struct pointer
            // we need to find 
            return_value = sys_fstat(arg1, (vfs_stat_t *)arg2);
            break;
        case SYS_UNLINK:   // arg1 = path (dir or file)
            return_value = sys_unlink((char *)arg1);
            break;
        case SYS_IOCTL:  // arg1 = handle, arg2 = cmd, arg3 = arg
            return_value = sys_ioctl(arg1, arg2, arg3);
            break;
        case SYS_MKDIR:   // arg1 = path
            return_value = sys_mkdir((char *)arg1);
            break;
        case SYS_RMDIR:  // arg1 = path
            return_value = sys_rmdir((char *)arg1);
            break;
        case SYS_ACCESS:   // arg1 = path, arg2 = mode
            return_value = sys_access((const char *)arg1, arg2);
            break;
        case SYS_DUP:
            return_value = sys_dup(arg1);
            break;
        case SYS_DUP2:
            return_value = sys_dup2(arg1, arg2);
            break;
        case SYS_PIPE:
            // arg1 is an array of two integers ?!?
            return_value = sys_pipe((int*)arg1);
            break;
        case SYS_GET_PID:   // returns pid
            return_value = proc_get_pid(running_process());
            break;
        case SYS_GET_PPID:   // returns ppid
            return_value = proc_get_ppid(running_process());
            break;
        case SYS_FORK:   // returns 0 in child, child PID in parent, neg error in parent
            return_value = sys_fork();
            break;
        case SYS_EXEC:   // arg1 = path, arg2 = argv, arg3 = envp, returns... maybe?
            return_value = sys_exec((char *)arg1, (char **)arg2, (char **)arg3);
            break;
        case SYS_SPAWN:   // arg1 = path, arg2 = argv, arg3 = envp, returns... maybe?
            return_value = sys_spawn((char *)arg1, (char **)arg2, (char **)arg3);
            break;
        case SYS_WAIT_ANY_CHILD:
            return_value = sys_wait((int *)arg1);
            break;
        case SYS_WAIT_SPEC_CHILD:
            return_value = sys_wait_pid((pid_t)arg1, (int *)arg2, arg3);
            break;
        case SYS_YIELD:
            return_value = sys_yield();
            break;
        case SYS_SLEEP:   // arg1 = millisecs
            return_value = sys_sleep((uint32_t)arg1);
            break;
        case SYS_EXIT:   // arg1 = exit code
            return_value = sys_exit(arg1);
            break;
        case SYS_SBRK:   // arg1 = signed desired diff, returns pointer to new area
            return_value = (int)sys_sbrk(arg1);
            break;
        case SYS_GET_UPTIME:   // returns msecs since boot (32 bits = 49 days)
            sys_uptime((uint64_t *)arg1);
            break;
        case SYS_GET_CLOCK:   // arg1 = clocktime pointer
            sys_get_clocktime((clocktime_t *)arg1);
            break;
        case SYS_MAP_FRAMEBUFFER:
            return_value = sys_map_framebuffer((framebuffer_info_t *)arg1, (void **)arg2);
            break;
        case SYS_SVC_REGISTER:
            return_value = sys_svc_register_as(arg1);
            break;
        case SYS_SVC_UNREGISTER:
            return_value = sys_svc_unregister(arg1);
            break;
        case SYS_SVC_LOOKUP:
            return_value = sys_svc_lookup(arg1, (uint32_t *)arg2);
            break;
        case SYS_SVC_INFO:
            return_value = sys_svc_stat(arg1, (svc_info_t *)arg2);
            break;
        case SYS_IPC_SEND: 
            return_value = sys_ipc_send((pid_t)arg1, (ipc_message_t *)arg2);
            break;
        case SYS_IPC_RECEIVE: 
            return_value = sys_ipc_receive((ipc_message_t *)arg1);
            break;
        case SYS_IPC_SEND_RCV: 
            return_value = sys_ipc_send_rcv((pid_t)arg1, (ipc_message_t *)arg2);
            break;
        case SYS_IPC_REPLY: 
            return_value = sys_ipc_reply((pid_t)arg1, (ipc_message_t *)arg2);
            break;
        case SYS_SHM_CREATE:  // args: bytes, flags, ptr to accept shm_id
            return_value = sys_shm_create((size_t)arg1, (uint32_t)arg2, (shm_id_t *)arg3);
            break;
        case SYS_SHM_MAP:  // args: shm_id, flags (returns virt address)
            return_value = sys_shm_map((shm_id_t)arg1, (uint32_t)arg2, (uintptr_t *)arg3);
            break;
        case SYS_SHM_UNMAP:  // args: virt address
            return_value = sys_shm_unmap((virt_addr_t)arg1);
            break;
        case SYS_SHM_DESTROY:  // args: shm_id
            return_value = sys_shm_destroy((shm_id_t)arg1);
            break;
        case SYS_SHM_INFO:  // args: shm_id, ptr to accept shm_seg_info_t.
            return_value = sys_shm_info((shm_id_t)arg1, (shm_seg_info_t *)arg2);
            break;

        default:
            log_warn("Received syscall interrupt!");
            log_debug("  sysno = %d (eax)", arg0);
            log_debug("  arg1  = %d (0x%08x) (ebx)", arg1, arg1);
            log_debug("  arg2  = %d (0x%08x) (ecx)", arg2, arg2);
            log_debug("  arg3  = %d (0x%08x) (edx)", arg3, arg3);
            log_debug("  arg4  = %d (0x%08x) (esi)", arg4, arg4);
            log_debug("  arg5  = %d (0x%08x) (edi)", arg5, arg5);
            break;
    }
    
    if (stack_guard != STACK_GUARD_MAGIC_NUMBER) {
        log_critical("Syscall garbled stack detected! Stack dump follows, from guard downwards");
        log_debug_hex((void *)&stack_guard, 16 * 16, (uint32_t)&stack_guard);
    }
    // if (return_value < 0)
    //     log_warn("proc %s (pid %d) -> syscall(%d, %d, %d, %d, %d, %d) returning %d", 
    //         running_proc == NULL ? "" : running_proc->name,
    //         running_proc == NULL ? -1 : (int)running_proc->pid,
    //         arg0, arg1, arg2, arg3, arg4, arg5, return_value
    //     );

    // both positive and negative values tested and supported
    frame->eax = return_value;
}
