#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <gfx/size.h>
#include "protocol.h"

typedef struct GuiConnection GuiConnection;
struct GuiConnection {
    uint32_t server_pid;
    uint32_t client_id;
    uint32_t seq_num;
    bool debug_comms;

    struct {
        uint32_t width;
        uint32_t height;
    } screen;
};

GuiResult gui_connect(GuiConnection *out_con);
GuiResult gui_disconnect(GuiConnection *con);

GuiResult gui_create_surface(GuiConnection *con, uint32_t buffer_shm_id, Size size, uint32_t pitch, uint32_t flags, uint32_t *out_surface_id);
GuiResult gui_present_surface(GuiConnection *con, uint32_t surface_id);
GuiResult gui_destroy_surface(GuiConnection *con, uint32_t surface_id);


// later extension with ring buffer on shared memory.
// later polling for events
