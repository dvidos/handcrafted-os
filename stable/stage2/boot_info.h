#pragma once
// this file shared between stage2 (access to BIOS) and kernel (protected mode). 
// the address of a boot_info_t instance is passed to kernel


typedef struct boot_info_fb {
    u64 fb_addr;  // physical address
    u32 width;
    u32 height;
    u32 pitch;    // bytes per row
    u32 bpp;      // bits per pixel
} boot_info_fb_t;


#define MEMORY_TYPE_AVAILABLE              1
#define MEMORY_TYPE_RESERVED               2
#define MEMORY_TYPE_ACPI_RECLAIMABLE       3
#define MEMORY_TYPE_NVS                    4
#define MEMORY_TYPE_BADRAM                 5

typedef struct __attribute__((packed)) e820_memory_entry {
    u64 base;
    u64 length;
    u32 type;     // see MEMORY_TYPE defines
    u32 acpi_ext; // optional, if ECX >= 24
} e820_memory_entry;

typedef struct memory_info {
    e820_memory_entry entries[32];
    u32 count;
} memory_info_t;

typedef struct boot_info {
    boot_info_fb_t fb;
    memory_info_t mem;

    char cmdline[128];

} boot_info_t;

