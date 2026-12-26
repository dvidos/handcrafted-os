#include "../../include/client.h"
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>
#include <hcos/syslog.h>
#include <unistd.h>
#include <string.h>





GuiResult gui_connect(GuiConnection *out_conn) {
    int err = 0;

    syslog_info("looking up GSERVER pid...");
    uint32_t server_pid;
    for (int tries = 0; tries < 3; tries++) {
        err = svc_lookup(SVC_GSERVER, &server_pid);
        if (!err) break;
        sleep(1);
    }
    if (err)
        return GUI_RSLT_NO_SERVER;
    out_conn->server_pid = server_pid;
    syslog_info("GSERVER pid is %d", server_pid);


    // we can now send+receive
    syslog_info("Connecting attempt...");
    ipc_message_t msg;
    memset(&msg, 0, sizeof(ipc_message_t));
    msg.msg_no = GUI_OP_CONNECT;
    err = ipc_send_receive(server_pid, &msg);
    if (err) return GUI_RSLT_IPC_ERROR;
    err = msg.args.shorts.n1; // we got response, status in first number
    if (err) return err;

    // housekeeping
    out_conn->client_id = msg.args.shorts.n2;
    out_conn->screen.width = msg.args.shorts.n3;
    out_conn->screen.height = msg.args.shorts.n4;

    // we should be good for requests
    syslog_info("Successfully connected as client #%d, screen=%dx%dpx", out_conn->client_id, out_conn->screen.width, out_conn->screen.height);
    return GUI_RSLT_OK;
}

GuiResult gui_echo(GuiConnection *con, int ping, int *pong) {
    return GUI_RSLT_IPC_ERROR;
}

GuiResult gui_disconnect(GuiConnection *con) {
    int err = 0;

    if (con == NULL || con->server_pid == 0)
        return GUI_RSLT_NO_SERVER;
    
    syslog_info("Disconnection attempt...");
    ipc_message_t msg;
    memset(&msg, 0, sizeof(ipc_message_t));
    msg.msg_no = GUI_OP_DISCONNECT;
    msg.args.shorts.n1 = con->client_id;
    err = ipc_send_receive(con->server_pid, &msg);
    if (err) return GUI_RSLT_IPC_ERROR;
    err = msg.args.shorts.n1; // we got response, status in first number
    if (err) return err;
    
    con->client_id = 0;
    con->server_pid = 0;
    syslog_info("Disconnected successfully");
    return GUI_RSLT_OK;
}

