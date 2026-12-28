#include "../../include/client.h"
#include "../protocol_internal.h"
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>
#include <hcos/syslog.h>
#include <unistd.h>
#include <string.h>




// ---------------------------------------------------------------------------

static GuiResult _server_call_with_response(GuiConnection *con, GuiOp op, const void *req, size_t req_size, void *resp, size_t resp_size) {

    if (con == NULL) return GUI_RSLT_INVALID_ARG;
    if (con->server_pid == 0) return GUI_RSLT_NO_SERVER;

    if (req_size > IPC_BYTES_SIZE) {
        syslog_error("Request size of op code %s (%d) is %d, larger than allowed size of %d", gui_op_name(op), op, req_size, IPC_BYTES_SIZE);
        return GUI_RSLT_INVALID_ARG;
    }
    if (resp_size > IPC_BYTES_SIZE) {
        syslog_error("Response size of op code %s (%d) is %d, larger than allowed size of %d", gui_op_name(op), op, resp_size, IPC_BYTES_SIZE);
        return GUI_RSLT_INVALID_ARG;
    }
    if (req_size  > 0 && req  == NULL) return GUI_RSLT_INVALID_ARG;
    if (resp_size > 0 && resp == NULL) return GUI_RSLT_INVALID_ARG;

    ipc_message_t msg;
    memset(&msg, 0, sizeof(ipc_message_t));
    msg.msg_no = op;

    if (req != NULL)
        memcpy(msg.bytes, req, req_size);
    
    int ipc_err = ipc_send_receive(con->server_pid, &msg);
    GuiResult result = ipc_err ? GUI_RSLT_IPC_ERROR : msg.reply_status;
    
    if (con->debug_comms)
        syslog_info("gui client -> %s (%d) -> server -> %s (%d)", gui_op_name(op), op, gui_result_name(result), result);

    if (resp != NULL && result == GUI_RSLT_OK)
        memcpy(resp, msg.bytes, resp_size);
    
    return result;
}

static GuiResult _server_call(GuiConnection *con, GuiOp op, void *req, size_t req_size) {
    return _server_call_with_response(con, op, req, req_size, NULL, 0);
}

// ---------------------------------------------------------------------------

GuiResult gui_connect(GuiConnection *out_con) {
    if (out_con == NULL)
        return GUI_RSLT_INVALID_ARG;

    int err = 0;

    syslog_info("looking up GUI_SERVER pid...");
    uint32_t server_pid;
    for (int tries = 0; tries < 1000; tries++) {
        err = svc_lookup(SVC_GUI_SERVER, &server_pid);
        if (!err) break;
        sleep_ms(100);
    }
    if (err)
        return GUI_RSLT_NO_SERVER;
    out_con->server_pid = server_pid;
    syslog_info("GUI_SERVER pid is %d", server_pid);


    // we can now send+receive
    syslog_info("Connecting attempt...");

    struct gui_connect_request req = { };
    struct gui_connect_response resp = { };
    err = _server_call_with_response(out_con, GUI_OP_CONNECT, &req, sizeof(req), &resp, sizeof(resp));
    if (err) return err;

    // grab data
    out_con->client_id = resp.client_id;
    out_con->screen.width = resp.screen_width;
    out_con->screen.height = resp.screen_height;

    // we should be good for requests
    syslog_info("Successfully connected as client #%d, screen=%dx%dpx", out_con->client_id, out_con->screen.width, out_con->screen.height);
    return GUI_RSLT_OK;
}

GuiResult gui_disconnect(GuiConnection *con) {
    struct gui_disconnect_request req = { .client_id = con->client_id };
    return _server_call(con, GUI_OP_DISCONNECT, &req, sizeof(req));
}

GuiResult gui_create_surface(GuiConnection *con, uint32_t buffer_shm_id, Size size, uint32_t flags, uint32_t *out_surface_id) {
    struct gui_create_surface_request req = {
        .shm_id = buffer_shm_id,
        .width = size.width,
        .height = size.height,
        .flags = flags,
    };
    struct gui_create_surface_response resp = { };

    GuiResult result = _server_call_with_response(con, GUI_OP_CREATE_SURFACE, &req, sizeof(req), &resp, sizeof(resp));
    if (result != GUI_RSLT_OK) return result;

    *out_surface_id = resp.surface_id;
    return GUI_RSLT_OK;
}

GuiResult gui_present_surface(GuiConnection *con, uint32_t surface_id) {
    struct gui_present_surface_request req = {.surface_id = surface_id };
    return _server_call(con, GUI_OP_PRESENT_SURFACE, &req, sizeof(req));
}

GuiResult gui_destroy_surface(GuiConnection *con, uint32_t surface_id) {
    struct gui_destroy_surface_request req = { .surface_id = surface_id };
    return _server_call(con, GUI_OP_DESTROY_SURFACE, &req, sizeof(req));
}

