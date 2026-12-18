#ifndef _LIBC_FRAMEBUFFER_H
#define _LIBC_FRAMEBUFFER_H

typedef struct framebuffer_info {
    int width;
    int height;
    int pitch;
    int bpp;
} framebuffer_info_t;

int map_framebuffer(framebuffer_info_t *out_info, void **out_virt_addr);


#endif // _LIBC_FRAMEBUFFER_H
