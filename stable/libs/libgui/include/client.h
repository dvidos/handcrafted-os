#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "protocol.h"

typedef struct GuiConnection GuiConnection;
struct GuiConnection {
    uint32_t server_pid;
    uint32_t client_id;
    uint32_t seq_num;

    struct {
        uint32_t width;
        uint32_t height;
    } screen;
};

GuiResult gui_connect(GuiConnection *out_conn);
GuiResult gui_echo(GuiConnection *con, int ping, int *pong);
GuiResult gui_disconnect(GuiConnection *con);

// int gui_create_surface(GuiClient *c, uint32_t shm_id, Size size, uint32_t pitch, uint32_t *out_surface_id);
// int gui_destroy_surface(GuiClient *c, uint32_t surface_id);
// int gui_present_surface(GuiClient *c, uint32_t surface_id);

// later extension with ring buffer on shared memory.
// later polling for events
