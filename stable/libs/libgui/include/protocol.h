#pragma once

typedef enum GuiOp GuiOp;
typedef enum GuiResult GuiResult;

enum GuiOp {
    GUI_OP_CONNECT = 1,
    GUI_OP_ECHO = 2,
    GUI_OP_DISCONNECT = 3,
    GUI_OP_CREATE_SURFACE = 4,
    GUI_OP_DESTROY_SURFACE = 5,
    GUI_OP_PRESENT_SURFACE = 6,
};

enum GuiResult {
    GUI_RSLT_OK = 0,
    GUI_RSLT_NO_SERVER = -1,
    GUI_RSLT_IPC_ERROR = -2,
    GUI_RSLT_NOT_FOUND = -3,
    GUI_RSLT_NOT_SUPPORTED = -4,
    GUI_RSLT_NOT_PERMITTED = -5,
    GUI_RSLT_INVALID_ARG = -6,
    GUI_RSLT_CONFLICT = -7,
};

const char *gui_op_name(GuiOp op);
const char *gui_result_name(GuiResult result);
