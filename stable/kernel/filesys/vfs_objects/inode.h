#pragma once
#include "../../include/ctypes.h"
#include "../../include/uapi/vfs_file_flags.h"
#include "superblock.h"


typedef struct inode inode_t;


// value object, copiable, cacheable, can test for equality
struct inode {  
    superblock_t *sb;    // which mounted FS
    u64 inode_num;  // inode / file id / synthetic file identifier for FAT
    u32 mode;       // file type & permissions, see S_Ixxxx defines
    u64 size;       // file size in bytes
    u64 blocks;     // allocated blocks
    u64 atime;
    u64 mtime;
    u64 ctime;
    u16 perms;
    uid_t    user_id;
    gid_t    group_id;
};


struct inode_ops {
    inode_t (*empty)();
    inode_t (*create)(superblock_t *sb, u64 inode, bool is_dir, bool is_file, u32 file_size);
    bool (*equals)(const inode_t *a, const inode_t *b);
    bool (*is_empty)(inode_t *n);
    bool (*is_dir)(inode_t *n);
    bool (*is_file)(inode_t *n);
    // hashcode? log_debug? get full path? mutex_acquire()/release()?
    // maybe iget/iput, to track references and destroy when down to zero.`
    void (*log)(const char *var_name, inode_t *n);
};

extern struct inode_ops inodes;
