#include "../../include/server.h"
#include "../protocol_internal.h"
#include <hcos/syslog.h>
#include <unistd.h>
#include <string.h>
#include <hcos/ipc.h>
#include <hcos/svc_registry.h>



static GuiResult _handle_op_connect(GuiServer *config, ipc_message_t *msg) {
    if (config->ops->on_connect == NULL)
        return GUI_RSLT_NOT_SUPPORTED;

    GuiResult result = config->ops->on_connect(config, msg->header.sender);
    if (result != GUI_RSLT_OK) return result;

    uint32_t width = 0, height = 0;
    if (config->ops->get_screen_size != NULL)
        config->ops->get_screen_size(config, &width, &height);
    
    struct gui_connect_response resp = {
        .client_id = msg->header.sender,
        .screen_width = width,
        .screen_height = height,
    };
    memcpy(msg->bytes, &resp, sizeof(resp));
    return GUI_RSLT_OK;
}

static GuiResult _handle_op_disconnect(GuiServer *config, ipc_message_t *msg) {
    if (config->ops->on_disconnect == NULL)
        return GUI_RSLT_NOT_SUPPORTED;

    return config->ops->on_disconnect(config, msg->header.sender);
}

static GuiResult _handle_op_create_surface(GuiServer *config, ipc_message_t *msg) {
    if (config->ops->on_create_surface == NULL)
        return GUI_RSLT_NOT_SUPPORTED;

    struct gui_create_surface_request req;
    memcpy(&req, msg->bytes, sizeof(struct gui_create_surface_request));
    uint32_t surface_id = 0;
    GuiResult result = config->ops->on_create_surface(config, msg->header.sender, req.shm_id, size_of(req.width, req.height), req.pitch, &surface_id);
    if (result != GUI_RSLT_OK) return result;

    struct gui_create_surface_response resp = {
        .surface_id = surface_id
    };
    memcpy(msg->bytes, &resp, sizeof(resp));
    return GUI_RSLT_OK;
}

static GuiResult _handle_op_present_surface(GuiServer *config, ipc_message_t *msg) {
    if (config->ops->on_present_surface == NULL)
        return GUI_RSLT_NOT_SUPPORTED;

    struct gui_present_surface_request req;
    memcpy(&req, msg->bytes, sizeof(struct gui_present_surface_request));
    return config->ops->on_present_surface(config, msg->header.sender, req.surface_id);
}

static GuiResult _handle_op_destroy_surface(GuiServer *config, ipc_message_t *msg) {
    if (config->ops->on_destroy_surface == NULL)
        return GUI_RSLT_NOT_SUPPORTED;

    struct gui_destroy_surface_request req;
    memcpy(&req, msg->bytes, sizeof(struct gui_destroy_surface_request));
    return config->ops->on_destroy_surface(config, msg->header.sender, req.surface_id);
}

// ------------------------------------------------------------------------------------------

GuiResult gui_server_start(GuiServer *config) {
    if (config == NULL || config->ops == NULL)
        return GUI_RSLT_INVALID_ARG;
    
    int err = svc_register_as(SVC_GUI_SERVER);
    if (err) return GUI_RSLT_CONFLICT;

    config->shutting_down = false;
    config->registered = true;

    return GUI_RSLT_OK;
}

GuiResult gui_server_dispatch_loop(GuiServer *config) {
    if (config == NULL || config->ops == NULL)
        return GUI_RSLT_INVALID_ARG;
    
    ipc_message_t ipc;
    GuiResult result;
    int err;

    while (!config->shutting_down) {
        // wait for request
        memset(&ipc, 0, sizeof(ipc_message_t));
        err = ipc_receive(&ipc);
        if (err) return GUI_RSLT_IPC_ERROR;
        syslog_debug("%d=%s requested from pid %d, args [%d, %d, %d, %d, %d, %d]", ipc.msg_no, gui_op_name(ipc.msg_no), ipc.header.sender, ipc.args.n1, ipc.args.n2, ipc.args.n3, ipc.args.n4, ipc.args.n5, ipc.args.n6);

        // handle request
        result = GUI_RSLT_NOT_SUPPORTED;
        switch (ipc.msg_no) {
            case GUI_OP_CONNECT:         result = _handle_op_connect(config, &ipc); break;
            case GUI_OP_DISCONNECT:      result = _handle_op_disconnect(config, &ipc); break;
            case GUI_OP_CREATE_SURFACE:  result = _handle_op_create_surface(config, &ipc); break;
            case GUI_OP_PRESENT_SURFACE: result = _handle_op_present_surface(config, &ipc); break;
            case GUI_OP_DESTROY_SURFACE: result = _handle_op_destroy_surface(config, &ipc); break;
        }

        // provide reply
        syslog_debug("Responding %d=%s to pid %d, args [ %d, %d, %d, %d, %d, %d ]", result, gui_result_name(result), ipc.header.sender, ipc.args.n1, ipc.args.n2, ipc.args.n3, ipc.args.n4, ipc.args.n5, ipc.args.n6);
        ipc.reply_status = result;
        err = ipc_reply(ipc.header.sender, &ipc);
        if (err) return GUI_RSLT_IPC_ERROR;
    }

    return GUI_RSLT_OK;
}

GuiResult gui_server_stop(GuiServer *config) {
    if (config == NULL || config->ops == NULL)
        return GUI_RSLT_INVALID_ARG;
    
    if (!config->registered)
        return GUI_RSLT_OK;
    
    int err = svc_unregister(SVC_GUI_SERVER);
    if (err) return GUI_RSLT_CONFLICT;
    config->registered = false;

    return GUI_RSLT_OK;
}
