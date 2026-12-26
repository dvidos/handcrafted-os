#pragma once
#include "protocol.h"
#include <stdint.h>
#include <stdlib.h>
#include <gfx/size.h>


typedef struct GuiServer GuiServer;
typedef struct GuiServerOps GuiServerOps;

struct GuiServer {
    bool registered;
    bool shutting_down;
    GuiServerOps *ops;
};

struct GuiServerOps {
    GuiResult (*on_connect)(GuiServer *config, uint32_t client_pid, uint32_t *out_client_id);
    GuiResult (*get_screen_size)(GuiServer *config, uint32_t *width, uint32_t *height);
    GuiResult (*on_echo)(GuiServer *config, uint32_t client_id);
    GuiResult (*on_disconnect)(GuiServer *config, uint32_t client_id);
    // GuiResult (*on_create_surface)(GuiServer *config, uint32_t client_id, uint32_t shm_id, Size size, uint32_t pitch, uint32_t *out_surface_id);
    // GuiResult (*on_destroy_surface)(GuiServer *config, uint32_t client_id, uint32_t surface_id);
    // GuiResult (*on_present_surface)(GuiServer *config, uint32_t client_id, uint32_t surface_id);
};

GuiResult gui_server_start(GuiServer *config);
GuiResult gui_server_stop(GuiServer *config);
GuiResult gui_server_dispatch_loop(GuiServer *config);
