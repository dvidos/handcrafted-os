#ifndef _PROCESS_H
#define _PROCESS_H

#include "../../include/ctypes.h"
#include "../../utils/mutex.h"
#include "../../klib/dyntable.h"
#include "../../filesys/vfs_api.h"
#include "../../filesys/fs_driver.h"
#include "../../arch/stack_frames.h"
#include "../../memory/virtual/memory_mapper.h"
#include "../../memory/shared/shared_memory.h"
#include "../../memory/mem_region.h"
#include "../../include/uapi/framebuffer.h"
#include "../../include/uapi/ipc.h"

/**
 * Intended virtual memory map of a user process
 */
//      ----------------------------                ---------
#define VIRT_ADDR_SPACE_KERNEL_BASE                    0         // start of kernel reserved space
#define VIRT_ADDR_SPACE_KERNEL_SIZE                   64 * MB    // should consult kernel map for further break down...
//      ----------------------------                ---------
#define VIRT_ADDR_SPACE_ELF_BASE                     128 * MB    // starts at 0x0800_0000
#define VIRT_ADDR_SPACE_ELF_SIZE                     128 * MB    // all elf segments, up to 256MB
//      ----------------------------                ---------
#define VIRT_ADDR_SPACE_HEAP_BASE                    256 * MB    // heap pointers appear as 0x1000_0000
#define VIRT_ADDR_SPACE_HEAP_MAX_SIZE                512 * MB    //      ... all the way to 0x2FFF_FFFF
#define VIRT_ADDR_SPACE_HEAP_INITIAL_SIZE              1 * MB    // don't allocate too much without reason
//      ----------------------------                ---------
#define VIRT_ADDR_SPACE_MEMMAP_BASE                  768 * MB    // shared pointers appear as 0x3000_0000
#define VIRT_ADDR_SPACE_MEMMAP_SIZE                  512 * MB    //        ... all the way to 0x4FFF_FFFF
//      ----------------------------                ---------
#define VIRT_ADDR_SPACE_STACK_TOP                   1536 * MB    // stack will be up to 0x5FFF_FFFF
#define VIRT_ADDR_SPACE_STACK_MAX_SIZE                 8 * MB    //  the lowest will be 0x5F80_0000
#define VIRT_ADDR_SPACE_STACK_INITIAL_SIZE             1 * MB    // don't allocate too much without reason
//      ----------------------------                ---------



// the process describing structure
typedef struct process process_t;

// a function to execute as the task code
typedef void (* func_ptr)();

typedef enum proc_priority {
    PRIORITY_KERNEL       = 0,
    PRIORITY_KERNEL_TASK  = 1,
    PRIORITY_DRIVERS      = 2,
    PRIORITY_USER_PROGRAM = 4,
    PRIORITY_IDLE_TASK    = 7
} proc_priority_t;


#define MAX_FILE_HANDLES     16
#define MAX_IPC_MESSAGES      8

// state of a process. corresponding lists exist
enum process_state { READY, RUNNING, BLOCKED, TERMINATED };

// reasons a process can be blocked
enum block_reasons { NONE, SLEEPING = 1, SEMAPHORE, WAIT_USER_INPUT, WAIT_ANY_CHILD, WAIT_SPEC_CHILD, IPC_RECEIVE, IPC_WAIT_SEND, IPC_WAIT_REPLY };

// flags of the process
#define MAX_PROCESS_ELF_SECTIONS 4 // good enough even for dynamic executable

const char *str_process_state(enum process_state state);
const char *str_block_reason(enum block_reasons reason);




typedef enum {
    PROC_MMAP_KIND_FRAMEBUFFER = 1,
    PROC_MMAP_KIND_SHARED_MEM,
} proc_mmap_kind_t;

typedef struct proc_mmap_info {
    mem_region_t region;       // virtual address, byte size, permissions, label
    proc_mmap_kind_t kind;     // determines teardown and refcount semantics
    shm_id_t shm_id;           // valid when kind == PROC_MMAP_KIND_SHM
} proc_mmap_info_t;



// the fundamental process information for multi tasking
struct process {
    struct process *list_next; // each process can only belong to one list
    lock_t process_lock;

    pid_t pid;
    process_t *parent;
    process_t *children_list; // list of children
    process_t *next_child;  // ptr to next sibling in the parent's list
    char *name;
    bool is_user;
    proc_priority_t priority;
    
    struct memory {
        page_dir_t page_dir;       // defines all the virtual memory mappings of the process

        // this is the ESP inside ring 0, when we are serving an interrupt (e.g. syscall or switching)
        // it is saved when switching out, and put on ESP when switching in.
        uint32_t ring0_esp;
        uint32_t ring0_stack_top;   // top of kernel stack, used in scheduler
        mem_region_t ring0_stack; // allocated from kernel heap

        mem_region_t elf_sections[MAX_PROCESS_ELF_SECTIONS]; // can be .text, .data, .rodata, .bss, etc.
        mem_region_t user_stack;   // could have a guard page, for stack underflow
        mem_region_t user_heap;    // could have a guard page, for heap overflow

        dyntable_t mmap_infos; // item type is `proc_mmap_info_t`
    } memory;

    // should mirror where the process is: running_proc variable, ready_list, block_list, terminated_list.
    enum process_state state;

    // see relevant enums, populated when a process is blocked
    enum block_reasons block_reason;
    void *block_channel;

    // the msetcs uptime in the future, that we are to be woken up
    uint64_t wake_up_time;

    // exit code, to be used for parent process
    uint8_t exit_code;

    // if parent calls the proc_wait() function, these two help populate the data
    pid_t terminated_child_pid;
    int   terminated_child_exit_code;

    vfs_context_t vfs_ctx;
    char *cwd_path;

    // could convert to dynamic table
    open_file_t *file_handles[MAX_FILE_HANDLES];

    // could convert to dynamic table
    ipc_message_t ipc_messages[MAX_IPC_MESSAGES];
    int ipc_messages_count;
    ipc_message_t ipc_reply;
};


// the dependencies of the process management subsystem
typedef struct process_dependencies {
    page_dir_t kernel_pd;
    page_allocator_t *allocator;
    memory_mapper_t *memory_mapper;
    physical_page_ops_t *phys_page;
    paging_control_t *paging;
    shared_memory_t *shared_mem;

    struct {
        phys_addr_t address;
        int width;
        int height;
        int pitch;
        int bpp;
    } framebuffer_info;
} process_dependencies_t;

void initialize_proc(process_dependencies_t pd);


static inline pid_t proc_get_pid(process_t *proc) { return proc == NULL ? 0 : proc->pid; }
static inline pid_t proc_get_ppid(process_t *proc) { return proc == NULL ? 0 : (proc->parent == NULL ? 0 : proc->parent->pid); }
static inline bool  proc_is_user_proc(process_t *proc) { return proc == NULL ? false : proc->is_user; }
static inline bool  proc_is_kernel_proc(process_t *proc) { return proc == NULL ? false : !proc->is_user; }
static inline int   proc_used_elf_sections(process_t *proc) { int count = 0; for (int i = 0; i < MAX_PROCESS_ELF_SECTIONS; i++) { if (!mem_region_is_empty(&proc->memory.elf_sections[i])) count++; }; return count; }
static inline interrupt_frame_t *proc_get_interrupt_frame(process_t *proc) { return (interrupt_frame_t *)(proc->memory.ring0_stack.address + proc->memory.ring0_stack.size - sizeof(interrupt_frame_t)); }
static inline c_frame_t *proc_get_c_frame(process_t *proc) { return (c_frame_t *)proc->memory.ring0_esp; }




// get the running process (converts volatile to steady pointer)
process_t *running_process();

void unblock_process_that(enum block_reasons block_reason, void *block_channel);

// actions that a running task can use
void proc_start(process_t *proc);
void proc_yield(process_t *proc);  // voluntarily give up the CPU to another task
bool proc_has_children(process_t *parent);
void proc_add_child(process_t *parent, process_t *child);
void proc_remove_child(process_t *parent, process_t *child);
process_t *proc_find_child_in_state(process_t *parent, enum process_state state);
process_t *proc_find_child(process_t *parent, pid_t child_pid);


// proc_create.c
error_t process_create_for_kernel(const char *name, uintptr_t function_to_call, proc_priority_t priority, process_t **proc_ptr);
error_t process_create_for_spawn(process_t *parent, const char *file_path, char **argv, char **envp, proc_priority_t priority, mount_table_t *mtab, process_t **proc_ptr);
error_t process_replace_for_exec(process_t *proc, const char *file_path, char **argv, char **envp);
error_t process_create_for_fork(process_t *parent, process_t **proc_ptr);


// proc_terminate.c
process_t *proc_get_reparenting_proc();
void       proc_set_reparenting_proc(process_t *proc);
void proc_exit(process_t *proc, int exit_code); 
int  proc_wait(process_t *proc, int *exit_code); // returns error or exited PID
int proc_waitpid(process_t *proc, pid_t child_pid, int *exit_code, int mode); // returns error or exited PID
void proc_destroy(process_t *proc);
error_t proc_sbrk(process_t *proc, int difference, virt_addr_t *orig_break);

// cwd.c
int proc_chroot(process_t *proc, const char *path);
int proc_getcwd(process_t *proc, char *buffer, int size);
int proc_chdir(process_t *proc, const char *path);


// fork.c
int proc_fork(process_t *proc); // clone, return child's PID on parent, zero on child

// exec.c
int proc_execve(process_t *proc, const char *path, char *argv[], char *envp[]);

// spawn.c
int proc_spawnve(process_t *parent, char *path, char *argv[], char *envp[]);
int proc_spawn(process_t *parent, char *path);



// blocking.c
void proc_sleep(process_t *proc, int milliseconds);  // sleep self for some milliseconds
void proc_block(process_t *proc, enum block_reasons reason, void *channel); // blocks task, someone else must unblock it
void proc_unblock(process_t *proc);

// file_ops.c
int proc_open(process_t *proc, char *name, int flags);
int proc_read(process_t *proc, int handle, char *buffer, int length);
int proc_write(process_t *proc, int handle, char *buffer, int length);
int proc_seek(process_t *proc, int handle, int offset, int origin);
int proc_close(process_t *proc, int handle);
int proc_opendir(process_t *proc, char *name);
int proc_rewinddir(process_t *proc, int handle);
int proc_readdir(process_t *proc, int handle, vfs_dirent_t *entry);
int proc_closedir(process_t *proc, int handle);

int proc_dup(process_t *proc, int fd);
int proc_dup2(process_t *source_proc, int source_fd, process_t *target_proc, int target_fd);
int proc_pipe(process_t *proc, int fds[]);
open_file_t *proc_get_open_file(process_t *proc, int handle);

// proc_ipc.c
error_t proc_send(process_t *sender, process_t *recipient, ipc_message_t *message);
error_t proc_receive(process_t *proc, ipc_message_t *msg);
error_t proc_send_receive(process_t *sender, process_t *recipient, ipc_message_t *message);
error_t proc_reply(process_t *sender, process_t *recipient, ipc_message_t *response);


// shared memory
error_t proc_shm_create(process_t *proc, size_t bytes, uint32_t flags, shm_id_t *out_id);
error_t proc_shm_map(process_t *proc, shm_id_t id, uint32_t flags, virt_addr_t *out_addr);
error_t proc_shm_unmap(process_t *proc, virt_addr_t addr);
error_t proc_shm_destroy(process_t *proc, shm_id_t id);
error_t proc_shm_info(process_t *proc, shm_id_t id, shm_seg_info_t *out);
error_t proc_map_framebuffer(process_t *proc, framebuffer_info_t *out_info, void **out_virt_addr);
void proc_mmap_on_proc_exit(process_t *proc);

// debug.c
void dump_process_table();
const char *proc_get_status_name(enum process_state state);
const char *proc_get_block_reason_name(enum block_reasons reason);
void proc_log_formatter(log_write_stream_t *stream, va_list args);
void proc_regions_log_formatter(log_write_stream_t *stream, va_list args);


#endif
