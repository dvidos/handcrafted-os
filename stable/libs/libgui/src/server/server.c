#include "../../include/server.h"
#include "../protocol_internal.h"
#include <hcos/syslog.h>
#include <unistd.h>
#include <string.h>
#include <hcos/ipc.h>
#include <hcos/svc_registry.h>


struct gui_srv_ops {
    int      (*on_connect)(uint32_t sender_pid, const char *name);
    size_t   (*on_echo)(uint32_t client_id, const void *in, size_t in_len, void *out, size_t out_cap);
    int      (*on_disconnect)(uint32_t client_id);
    int      (*on_create_surface)(uint32_t client_id, uint32_t shm_id, Size size, uint32_t pitch, uint32_t *out_surface_id);
    int      (*on_destroy_surface)(uint32_t client_id, uint32_t surface_id);
    int      (*on_present_surface)(uint32_t client_id, uint32_t surface_id);
};

GuiResult gui_server_start(GuiServer *config) {
    if (config == NULL || config->ops == NULL)
        return GUI_RSLT_INVALID_ARG;
    
    int err = svc_register_as(SVC_GUI_SERVER);
    if (err) return GUI_RSLT_CONFLICT;

    config->shutting_down = false;
    config->registered = true;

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

static GuiResult handle_server_request(GuiServer *config, ipc_message_t *request, ipc_message_t *response) {
    GuiResult result = GUI_RSLT_NOT_SUPPORTED;
    uint32_t client_id = 0, width = 0, height = 0;
    if (request == NULL || response == NULL || request == response)
        return GUI_RSLT_INVALID_ARG;
    memset(response, 0, sizeof(ipc_message_t));

    syslog_debug("Got %d=%s(%d, %d, %d, %d, %d, %d)", request->msg_no, gui_op_name(request->msg_no),
        request->args.n1, request->args.n2, request->args.n3, request->args.n4, request->args.n5, request->args.n6);

    switch (request->msg_no) {
        case GUI_OP_CONNECT:
            if (config->ops->on_connect == NULL)
                return GUI_RSLT_NOT_SUPPORTED;
            // response: 1=status, 2=client id, 3=width, 4=height
            result = config->ops->on_connect(config, request->header.sender, &client_id);
            if (config->ops->get_screen_size != NULL)
                config->ops->get_screen_size(config, &width, &height);
            response->args.n1 = result;
            response->args.n2 = client_id;
            response->args.n3 = width;
            response->args.n4 = height;
            break;

        case GUI_OP_ECHO:
            break;

        case GUI_OP_DISCONNECT:
            if (config->ops->on_disconnect == NULL)
                return GUI_RSLT_NOT_SUPPORTED;
            // request shorts: 1=client_id
            client_id = request->args.n1;
            result = config->ops->on_disconnect(config, client_id);
            break;
    }

    syslog_debug("Reply (%d=%s, %d, %d, %d, %d, %d)", 
        response->args.n1, gui_result_name(response->args.n1), 
        response->args.n2, response->args.n3, response->args.n4, response->args.n5, response->args.n6);

    return result;
}

GuiResult gui_server_dispatch_loop(GuiServer *config) {
    if (config == NULL || config->ops == NULL)
        return GUI_RSLT_INVALID_ARG;
    
    ipc_message_t request, response;
    GuiResult result;
    int err;

    while (!config->shutting_down) {
        // wait for request
        memset(&request, 0, sizeof(ipc_message_t));
        err = ipc_receive(&request);
        if (err) return GUI_RSLT_IPC_ERROR;

        // handle request
        result = handle_server_request(config, &request, &response);

        // provide reply
        response.args.n1 = result;
        err = ipc_reply(request.header.sender, &response);
        if (err) return GUI_RSLT_IPC_ERROR;
    }

    return GUI_RSLT_OK;
}
