#pragma once
#include "../include/protocol.h"

typedef enum GuiOp GuiOp;

enum GuiOp {
    GUI_OP_CONNECT = 1,
    GUI_OP_ECHO = 2,
    GUI_OP_DISCONNECT = 3,
    GUI_OP_CREATE_SURFACE = 4,
    GUI_OP_DESTROY_SURFACE = 5,
    GUI_OP_PRESENT_SURFACE = 6,
};

const char *gui_op_name(GuiOp op);

// --------------------------------------------------

struct gui_connect_request {
};
struct gui_connect_response {
    int client_id;
    int screen_width;
    int screen_height;
};


// --------------------------------------------------


struct gui_disconnect_request {
    int client_id;
};
struct gui_disconnect_response {
};

// --------------------------------------------------

struct gui_create_surface_request {
    int shm_id;
    int width;
    int height;
    int flags;
};
struct gui_create_surface_response {
    int surface_id;
};

// --------------------------------------------------

struct gui_present_surface_request {
    int surface_id;
};

// --------------------------------------------------

struct gui_destroy_surface_request {
    int surface_id;
};

// --------------------------------------------------


