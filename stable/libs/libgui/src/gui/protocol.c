#include "../../include/protocol.h"
#include "../protocol_internal.h"


const char *gui_op_name(GuiOp op) {
    switch (op) {
        case GUI_OP_CONNECT: return "OP_CONNECT";
        case GUI_OP_ECHO: return "OP_ECHO";
        case GUI_OP_DISCONNECT: return "OP_DISCONNECT";
        case GUI_OP_CREATE_SURFACE: return "OP_CREATE_SURFACE";
        case GUI_OP_DESTROY_SURFACE: return "OP_DESTROY_SURFACE";
        case GUI_OP_PRESENT_SURFACE: return "OP_PRESENT_SURFACE";
        default: return "(unknown)";
    }
}

const char *gui_result_name(GuiResult result) {
    switch (result) {
        case GUI_RSLT_OK: return "RSLT_OK";
        case GUI_RSLT_NO_SERVER: return "RSLT_NO_SERVER";
        case GUI_RSLT_IPC_ERROR: return "RSLT_IPC_ERROR";
        case GUI_RSLT_NOT_FOUND: return "RSLT_NOT_FOUND";
        case GUI_RSLT_NOT_SUPPORTED: return "RSLT_NOT_SUPPORTED";
        case GUI_RSLT_NOT_PERMITTED: return "RSLT_NOT_PERMITTED";
        case GUI_RSLT_INVALID_ARG: return "RSLT_INVALID_ARG";
        case GUI_RSLT_CONFLICT: return "RSLT_CONFLICT";
        default: return "(unknown)";
    }
}

