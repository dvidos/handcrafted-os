#ifndef _UAPI_FRAMEBUFFER_H
#define _UAPI_FRAMEBUFFER_H

// should be synced with libc/include/hcos/framebuffer.h
typedef struct framebuffer_info {
    int width;
    int height;
    int pitch;
    int bpp;
} framebuffer_info_t;

#endif // _UAPI_FRAMEBUFFER_H