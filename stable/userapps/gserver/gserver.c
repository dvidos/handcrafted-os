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
#include <gfx/gfx.h>
#include <gui/gui.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>

// ----------------------------------------------------------------

struct fb {
    void *addr;
    int width;
    int height;
    int bpp;
    int pitch;
    uint8_t *buffer;
    size_t buffer_size;
};

void initialize_framebuffer_values(struct fb *fb) {

    framebuffer_info_t fb_info = {};
    void *fb_address = 0;
    int err = map_framebuffer(&fb_info, &fb_address);
    if (err) {
        syslog_error("Failed mapping the framebuffer to process memory. Stop.");
        exit(1);
    }

    syslog_info("map_fb() returned: fb_addr=0x%08x, w=%d, h=%d, p=%d, bpp=%d", fb_address, fb_info.width, fb_info.height, fb_info.pitch, fb_info.bpp);
    // 0.181 SYSLOG    /bin/gui[3]          INFO   map() --> 0, fb_addr=0x40000000, w=1024, h=768, p=4096, bpp=32

    fb->addr = fb_address;
    fb->width = fb_info.width;
    fb->height = fb_info.height;
    fb->pitch = fb_info.pitch;
    fb->bpp = fb_info.bpp;

    // 1024 x 768 x 32bpp = 3MB. Pitch was reported as 4096 (same as 1024 x (32bpp / 8)).
    fb->buffer_size = fb->pitch * fb->height;
    fb->buffer = malloc(fb->buffer_size);
    if (fb->buffer == NULL) {
        syslog_error("Failed acquiring work buffer for framebuffer");
        exit(1);
    }
}

void present_buffer_on_screen(struct fb *fb) {
    memcpy(fb->addr, fb->buffer, fb->buffer_size);
}

// ---------------------------------------------------------

int draw_colorful_background() {
    struct fb fb;
    initialize_framebuffer_values(&fb);

    // Fill buffer with gradient: red to green from left to right, blue to green from top to bottom
    for (int y = 0; y < fb.height; ++y) {
        for (int x = 0; x < fb.width; ++x) {

            float x_normalized = (float)x / (fb.width - 1);
            float y_normalized = (float)y / (fb.height - 1);

            unsigned char r = (unsigned char)(255 * (1.0f - x_normalized));
            unsigned char b = (unsigned char)(255 * (1.0f - y_normalized));
            unsigned char g = (unsigned char)(255 * (x_normalized + y_normalized) / 2.0f);
            unsigned char a = 255; // Alpha: fully opaque

            unsigned char *pixel = fb.buffer + (y * fb.width + x) * 4;
            pixel[0] = r;
            pixel[1] = g;
            pixel[2] = b;
            pixel[3] = a;
        }
    }

    present_buffer_on_screen(&fb);
}

void register_as_graphics_server() {
    syslog_info("Registering as graphics server, my pid is %d", getpid());
    int err = svc_register_as(SVC_GSERVER);
    if (err) {
        syslog_error("Error %d registering as graphics server", err);
        sleep(10);
    }
}

void consume_and_serve_requests() {
    int err;
    uint32_t sender_pid;
    ipc_message_t msg;

    syslog_info("Starting to consume IPC requests");
    while (true) {
        err = ipc_receive(&sender_pid, &msg);
        if (err) {
            syslog_warn("Error %d waiting for IPC message, retrying", err);
            continue;
        }
        syslog_info("Got message from pid %u: sender=%u, type=%u", sender_pid, msg.sender, msg.type);
        // should reply...
        if (msg.type == 222) {
            msg.type = 333;
            err = ipc_reply(sender_pid, &msg);
            if (err)
                syslog_warn("Error %d replying to IPC message", err);
        }
    }
}

int main(int argc, char *argv[]) {
    syslog_info("gserver running...");

    int gfv = gfx_version();
    int guv = gui_version();
    syslog_info("gfx version: %d, gui version: %d", gfv, guv);

    draw_colorful_background();
    register_as_graphics_server();
    consume_and_serve_requests();

    return 0;
}
