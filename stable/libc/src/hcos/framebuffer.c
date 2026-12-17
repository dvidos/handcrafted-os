#include "../libc_internal.h"
#include "../../include/hcos/framebuffer.h"


/**
 * @brief Maps the framebuffer to the process' virtual space and returns info
 * 
 * @param out_info       size and pitch/bpp of the framebuffer
 * @param out_virt_addr  virtual address of start of top left pixel
 * @return int           0 on success, -1 on error
 */
int map_framebuffer(framebuffer_info_t *out_info, void **out_virt_addr) {
    return syscall(SYS_MAP_FRAMEBUFFER, (int)out_info, (int)out_virt_addr, 0, 0, 0);
}

