#include "paging_control.h"
#include "../../utils/assert.h"
#include "../../logger/logger.h"

MODULE("PG_CTRL", LOG_LEVEL_ERROR);


#define CR0_PAGING_BIT 0x80000000u

typedef struct paging_ctrl_private_data {
    int unused;
} paging_ctrl_private_data_t;


static paging_ctrl_private_data_t paging_ctrl_data;
static paging_control_t paging_ctrl;


static inline uint32_t read_cr0(void) {
    uint32_t val;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(val));
    return val;
}

static inline void write_cr0(uint32_t val) {
    __asm__ volatile ("mov %0, %%cr0" : : "r"(val) : "memory");
}

static inline uint32_t read_cr3(void) {
    uint32_t val;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(val));
    return val;
}

static inline void write_cr3(uint32_t val) {
    __asm__ volatile ("mov %0, %%cr3" : : "r"(val) : "memory");
}

static inline void invlpg_addr(virt_addr_t vaddr) {
    __asm__ volatile ("invlpg (%0)" : : "r"(vaddr) : "memory");
}

static page_dir_t pctrl_get_page_directory(paging_control_t *ctrl) {
    return (page_dir_t)(read_cr3() & 0xFFFFF000u);
}

static void pctrl_set_page_directory(paging_control_t *ctrl, page_dir_t pd_addr) {
    ASSERT((pd_addr & 0x00000FFFu) == 0);
    uint32_t current_cr3 = read_cr3();
    uint32_t flags = current_cr3 & 0x00000FFFu;
    write_cr3(((uint32_t)pd_addr & 0xFFFFF000u) | flags);
}

static void pctrl_enable_paging(paging_control_t *ctrl) {
    uint32_t cr0 = read_cr0();
    write_cr0(cr0 | CR0_PAGING_BIT);
}

static void pctrl_disable_paging(paging_control_t *ctrl) {
    uint32_t cr0 = read_cr0();
    write_cr0(cr0 & ~CR0_PAGING_BIT);
}

static bool pctrl_is_paging_enabled(paging_control_t *ctrl) {
    return (read_cr0() & CR0_PAGING_BIT) != 0;
}

static void pctrl_invalidate_page(paging_control_t *ctrl, virt_addr_t vaddr) {
    invlpg_addr(vaddr);
}

paging_control_t *create_paging_control(void) {
    paging_ctrl.get_page_directory = pctrl_get_page_directory;
    paging_ctrl.set_page_directory = pctrl_set_page_directory;
    paging_ctrl.enable_paging = pctrl_enable_paging;
    paging_ctrl.disable_paging = pctrl_disable_paging;
    paging_ctrl.is_paging_enabled = pctrl_is_paging_enabled;
    paging_ctrl.invalidate_page = pctrl_invalidate_page;
    paging_ctrl.private_data = &paging_ctrl_data;

    return &paging_ctrl;
}

// -----------------------------------------------------------------------------------

#ifdef INCLUDE_UNIT_TESTS

void paging_control_unit_tests() {
    log_info("Running paging_control unit tests...");

}

#endif // INCLUDE_UNIT_TESTS
