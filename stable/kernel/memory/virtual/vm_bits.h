#ifndef _VM_BITS_H
#define _VM_BITS_H

#include "../../include/ctypes.h"


#define VM_PAGE_SIZE                4096u
#define VM_NUM_ENTRIES              1024u
#define VM_4K_MASK            0x00000FFFu
#define VM_ADDR_MASK          0xFFFFF000u
#define VM_1024_INDEX_MASK    0x000003FFu


#define VM_BIT_PRESENT            (1u << 0)   // Page or page table is currently resident in physical memory (P)
#define VM_BIT_RW                 (1u << 1)   // Write permission; clear restricts access to read-only (R/W)
#define VM_BIT_USER               (1u << 2)   // User-mode (CPL 3) access allowed; clear restricts to supervisor mode (U/S)
#define VM_BIT_PWT                (1u << 3)   // Page-level write-through caching policy enabled (PWT)
#define VM_BIT_CACHE_DISABLE      (1u << 4)   // Page-level cache disable enabled for uncached/device memory (PCD)
#define VM_BIT_ACCESSED           (1u << 5)   // Set by CPU when entry is read or written during translation (A)
#define VM_BIT_DIRTY              (1u << 6)   // Set by CPU on write to the mapped page; PTEs only (D)
#define VM_BIT_PAT                (1u << 7)   // Page Attribute Table index bit for 4 KB pages (PAT)
#define VM_BIT_GLOBAL             (1u << 8)   // Prevents TLB flush on CR3 reload when CR4.PGE is set (G)
#define VM_BIT_ALLOCATOR_MANAGED  (1u << 9)   // Kernel software flag indicating frame is owned by page allocator

#define VM_DYNAMIC_STATUS_BITS      (VM_BIT_ACCESSED | VM_BIT_DIRTY)
#define VM_MAP_ANON_ALLOWED_BITS    (VM_BIT_RW | VM_BIT_USER | VM_BIT_CACHE_DISABLE)
#define VM_MAP_FIXED_ALLOWED_BITS   (VM_BIT_RW | VM_BIT_USER | VM_BIT_CACHE_DISABLE | VM_BIT_PWT | VM_BIT_GLOBAL)
#define VM_MAP_PAGES_ALLOWED_BITS   (VM_BIT_RW | VM_BIT_USER | VM_BIT_CACHE_DISABLE | VM_BIT_PWT | VM_BIT_GLOBAL)
#define VM_USER_SETTABLE_FLAGS      (VM_BIT_RW | VM_BIT_USER | VM_BIT_PWT | VM_BIT_CACHE_DISABLE | VM_BIT_GLOBAL | VM_BIT_ALLOCATOR_MANAGED)


static inline bool vm_is_page_aligned(u32 addr) {
    return (addr & VM_4K_MASK) == 0u;
}

static inline u32 vm_create_page_dir_entry(uintptr_t address, bool user_access, bool write_enabled, bool page_present) {
    u32 entry = ((u32)address) & VM_ADDR_MASK;

    if (page_present)  entry |= VM_BIT_PRESENT;
    if (write_enabled) entry |= VM_BIT_RW;
    if (user_access)   entry |= VM_BIT_USER;

    return entry;
}

static inline u32 vm_create_page_table_entry(uintptr_t address, u32 vm_bits) {
    return
        (((u32)address) & VM_ADDR_MASK) |
        (((u32)vm_bits) & ~VM_ADDR_MASK);
}

static inline bool vm_is_entry_present(u32 entry_value) {
    return (entry_value & VM_BIT_PRESENT) != 0u;
}

static inline bool vm_is_entry_writable(u32 entry_value) {
    return (entry_value & VM_BIT_RW) != 0u;
}

static inline bool vm_is_entry_user_accessible(u32 entry_value) {
    return (entry_value & VM_BIT_USER) != 0u;
}

static inline bool vm_is_entry_sw_managed_frame(u32 entry_value) {
    return (entry_value & VM_BIT_ALLOCATOR_MANAGED) != 0u;
}

static inline phys_addr_t vm_get_entry_address(u32 entry_value) {
    return (phys_addr_t)(entry_value & VM_ADDR_MASK);
}

static inline u32 vm_get_entry(virt_addr_t page_address, u32 index) {
    const u32 *table = (const u32 *)page_address;
    return table[index];
}

static inline void vm_set_entry(virt_addr_t page_address, u32 index, u32 value) {
    ((u32 *)page_address)[index] = value;
}

static inline u32 vm_page_dir_index(virt_addr_t address) {
    return (((u32)address) >> 22) & VM_1024_INDEX_MASK;
}

static inline u32 vm_page_table_index(virt_addr_t address) {
    return (((u32)address) >> 12) & VM_1024_INDEX_MASK;
}

static inline virt_addr_t vm_make_virtual_address(u32 pd_index, u32 pt_index) {
    return (virt_addr_t)(
        ((pd_index & VM_1024_INDEX_MASK) << 22) |
        ((pt_index & VM_1024_INDEX_MASK) << 12)
    );
}



#endif // _VM_BITS_H
