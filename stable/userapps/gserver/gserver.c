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
#include <gui/server.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>
#include <hcos/shmem.h>
#include <assert.h>

// ----------------------------------------------------------------

struct fb {
    void *hardware_address;
    int width;
    int height;
    int bpp;
    int pitch;
    uint8_t *buffer;
    size_t buffer_size;
};
struct fb fb;


void initialize_framebuffer_values() {

    framebuffer_info_t fb_info = {};
    void *fb_address = 0;
    int err = map_framebuffer(&fb_info, &fb_address);
    if (err) {
        syslog_error("Failed mapping the framebuffer to process memory. Stop.");
        exit(1);
    }

    syslog_info("map_fb() returned: fb_addr=0x%08x, w=%d, h=%d, p=%d, bpp=%d", fb_address, fb_info.width, fb_info.height, fb_info.pitch, fb_info.bpp);
    // 0.181 SYSLOG    /bin/gui[3]          INFO   map() --> 0, fb_addr=0x40000000, w=1024, h=768, p=4096, bpp=32

    fb.hardware_address = fb_address;
    fb.width = fb_info.width;
    fb.height = fb_info.height;
    fb.pitch = fb_info.pitch;
    fb.bpp = fb_info.bpp;

    // 1024 x 768 x 32bpp = 3MB. Pitch was reported as 4096 (same as 1024 x (32bpp / 8)).
    fb.buffer_size = fb.pitch * fb.height;
    fb.buffer = malloc(fb.buffer_size);
    if (fb.buffer == NULL) {
        syslog_error("Failed acquiring work buffer for framebuffer");
        exit(1);
    }
}

void present_buffer_on_screen() {
    memcpy(fb.hardware_address, fb.buffer, fb.buffer_size);
}

// ---------------------------------------------------------

void draw_colorful_background() {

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
    int err = svc_register_as(SVC_GUI_SERVER);
    if (err) {
        syslog_error("Error %d registering as graphics server", err);
        sleep(10);
    }
}

void show_shared_buffer(uint32_t mid) {
    syslog_info("Mapping shm %d to see what will happen!", mid);
    uint8_t *addr = shm_map(mid, SHM_FLAGS_READ);
    syslog_info("Mapped at address 0x%x", addr);
    //syslog_hex_debug(addr, 64, addr);
    const int src_w = 256, src_h = 256;
    const int dst_x = 200, dst_y = 100;
    const int bytes_per_pixel = fb.bpp / 8;
    const size_t row_bytes = (size_t)src_w * (size_t)bytes_per_pixel;

    for (int y = 0; y < src_h; y++) {
        size_t dst_off = (size_t)(dst_y + y) * (size_t)fb.pitch + (size_t)dst_x * (size_t)bytes_per_pixel;
        if (dst_off + row_bytes > fb.buffer_size) break;
        const uint8_t *src = addr + (size_t)y * row_bytes;
        memcpy(fb.buffer + dst_off, src, row_bytes);
    }
    present_buffer_on_screen();
    shm_unmap(addr);
}

void handle_request(const ipc_message_t *request, ipc_message_t *response) {
    assert(request != NULL);
    assert(response != NULL);
    assert(request != response);
    memset(response, 0, sizeof(ipc_message_t));

    if (request->msg_no == 666) {
        // this is to draw the buffer from the shared memory
        show_shared_buffer(request->args.s1);
    } else {
        // all others, echo test
        response->msg_no = request->msg_no + 1;
    }
}

void consume_and_serve_manual_requests() {
    ipc_message_t request;
    ipc_message_t response;
    int err;

    while (true) {
        syslog_info("Waiting for IPC message");
        err = ipc_receive(&request);
        if (err) {
            syslog_warn("Error %d waiting for IPC message, retrying", err);
            continue;
        }

        bool wants_reply = request.header.flags & IHF_NEEDS_REPLY;
        syslog_info("Got message: sender=%u, reply=%u, msg=%u", request.header.sender, wants_reply ? 1 : 0, request.msg_no);
        handle_request(&request, &response);

        if (wants_reply) {
            syslog_warn("Sending reply to message");
            err = ipc_reply(request.header.sender, &response);
            if (err)
                syslog_warn("Error %d replying to IPC message", err);
        } else {
            // maybe they don't want reply at all, maybe it's fire and forget...
            syslog_warn("Sending message to pid=%d", request.header.sender);
            err = ipc_send(request.header.sender, &response);
            if (err)
                syslog_warn("Error %d sending IPC message", err);
        }
    }
}

// -----------------------------------------------------------------------

GuiResult srv_on_connect(GuiServer *config, uint32_t client_pid, uint32_t *out_client_id) {
    // assume we created slot and client id and stuff
    *out_client_id = 1234;
    return GUI_RSLT_OK;
}

GuiResult srv_get_screen_size(GuiServer *config, uint32_t *width, uint32_t *height) {
    *width = fb.width;
    *height = fb.height;
    return GUI_RSLT_OK;
}

GuiResult srv_on_echo(GuiServer *config, uint32_t client_id) {
    return GUI_RSLT_NOT_SUPPORTED;
}

GuiResult srv_on_disconnect(GuiServer *config, uint32_t client_id) {
    // assume we stopped
    if (client_id != 1234)
        return GUI_RSLT_NOT_FOUND;
    return GUI_RSLT_OK;
}


static GuiServerOps static_server_ops = {
    .on_connect = srv_on_connect,
    .get_screen_size = srv_get_screen_size,
    .on_disconnect = srv_on_disconnect,
};

// -----------------------------------------------------------------------

void run_gserver_through_libgui() {
    GuiServer config;
    config.ops = &static_server_ops;

    int err = gui_server_start(&config);
    if (err) { syslog_error("failed starting server - %d", err); exit(1); }

    err = gui_server_dispatch_loop(&config);
    if (err) { syslog_error("failed running server - %d", err); exit(1); }

    err = gui_server_stop(&config);
    if (err) { syslog_error("failed stopping server - %d", err); exit(1); }
}

// -----------------------------------------------------------------------


int main(int argc, char *argv[]) {
    syslog_info("gserver running...");

    initialize_framebuffer_values(&fb);
    draw_colorful_background(&fb);

    // register_as_graphics_server();
    // consume_and_serve_manual_requests();

    run_gserver_through_libgui();
    
    return 0;
}
