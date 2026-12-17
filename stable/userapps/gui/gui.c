#include <hcos/syslog.h>
#include <hcos/framebuffer.h>
#include <hcos/misc.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>


void fatal(char *msg) {
    syslog_critical(msg);
    for(;;);
}

struct fbinfo {
    void *addr;
    int width;
    int height;
    int bpp;
    int pitch;
} fb;


int main(int argc, char *argv[]) {
    syslog_info("gui running...");


    framebuffer_info_t fb_info = {};
    void *fb_address = 0;
    int err = map_framebuffer(&fb_info, &fb_address);
    syslog_info("map() --> %d, fb_addr=0x%08x, w=%d, h=%d, p=%d, bpp=%d", err, fb_address, fb_info.width, fb_info.height, fb_info.pitch, fb_info.bpp);
    fb.addr = fb_address;
    fb.width = fb_info.width;
    fb.height = fb_info.height;
    fb.pitch = fb_info.pitch;
    fb.bpp = fb_info.bpp;
    
    if (err) {
        syslog_error("Failed mapping the framebuffer to process memory. Stop.");
        for(;;) yield();
    }

    // Allocate buffer for RGBA pixels (4 bytes per pixel)
    size_t buffer_size = fb.width * fb.height * 4;
    unsigned char *prepared_buffer = (unsigned char *)malloc(buffer_size);
    if (prepared_buffer == NULL) {
        fatal("Failed to allocate memory for prepared buffer");
    }

    // Fill buffer with gradient: red to green from left to right, blue to green from top to bottom
    for (int y = 0; y < fb.height; ++y) {
        for (int x = 0; x < fb.width; ++x) {
            float x_normalized = (float)x / (fb.width - 1);
            float y_normalized = (float)y / (fb.height - 1);

            // Red: decreases from left to right
            unsigned char r = (unsigned char)(255 * (1.0f - x_normalized));
            // Blue: decreases from top to bottom
            unsigned char b = (unsigned char)(255 * (1.0f - y_normalized));
            // Green: increases with both x and y, averaged
            unsigned char g = (unsigned char)(255 * (x_normalized + y_normalized) / 2.0f);

            unsigned char a = 255; // Alpha: fully opaque

            // Assuming RGBA format in the buffer (R, G, B, A)
            unsigned char *pixel = prepared_buffer + (y * fb.width + x) * 4;
            pixel[0] = r;
            pixel[1] = g;
            pixel[2] = b;
            pixel[3] = a;
        }
    }

    // Memcpy prepared buffer to framebuffer
    memcpy(fb.addr, prepared_buffer, buffer_size);

    // Free the allocated buffer
    free(prepared_buffer);

    for (;;);
    return 0;
}
