#pragma once
#include "base.h"

// POSIX structure, returned by VFS, exposed to libc and apps
typedef struct vfs_stat vfs_stat_t;

struct vfs_stat {
    u64 st_dev;     // filesystem id (sb.fs_id)
    u64 st_ino;     // inode number
    u32 st_mode;    // file type + permissions
    u32 st_nlink;
    u32 st_uid;
    u32 st_gid;
    u64 st_size;    // file size in bytes
    u64 st_blocks;  // number of blocks
    u32 st_blksize; // block size
    u64 st_atime1;  // there are "st_atime" and other macros in sys/stat.h
    u64 st_mtime1;   // 
    u64 st_ctime1;
};
