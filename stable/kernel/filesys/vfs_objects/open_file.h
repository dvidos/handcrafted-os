#pragma once
#include "../../utils/mutex.h"
#include "superblock.h"
#include "inode.h"
#include "../../logger/logger.h"


// runtime mode operations for kernel
#define FMODE_STREAM   0x0001  // file is a stream, don't track offset/size


typedef struct open_file open_file_t;



// vfs-owned, one per open handle, created/destroyed in vfs_open()/vfs_close()
struct open_file {           
    superblock_t *sb;
    inode_t  inode;         // immutable identity
    u32 flags;         // RDONLY, WRONLY, APPEND, etc
    u32 fmode;         // VFS-private file mode flags
    u64 offset;        // VFS-maintained file position
    u64 size;          // VFS-maintained size copy
    u32 refcount;      // track file descriptors using this
    void *driver_priv_data; // driver-specific open context
    lock_t lock;            // protects offset & state
};

struct open_file_ops {
    open_file_t *(*create)(superblock_t *sb, inode_t *n, int flags);
    void (*hold)(open_file_t *f);
    void (*release)(open_file_t *f);
    log_formatter_t *formatter;
};

extern struct open_file_ops open_files;
