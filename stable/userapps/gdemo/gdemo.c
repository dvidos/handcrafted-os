#include <hcos/syslog.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gfx/gfx.h>
#include <gui/gui.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>

// ----------------------------------------------------------------

uint32_t get_gserver_pid() {
    uint32_t gserver_pid;
    int err;

    syslog_info("Querying graphics server pid...");
    for (int tries = 0; tries < 5; tries++) {
        err = svc_lookup(SVC_GSERVER, &gserver_pid);
        if (!err) return gserver_pid;

        sleep(1);
    }
    
    syslog_error("Error %d getting graphics server id...");
    exit(1);
    return -1;
}

int main(int argc, char *argv[]) {
    syslog_info("gdemo running...");

    // int gfv = gfx_version();
    // int guv = gui_version();
    // syslog_info("gfx version: %d, gui version: %d", gfv, guv);

    uint32_t gserver_pid = get_gserver_pid();

    syslog_info("Gotten graphics server pid of %d, ipc_sending() IPC message", gserver_pid);
    ipc_message_t request;
    memset(&request, 0, sizeof(request));
    request.msg = 111;
    int err = ipc_send(gserver_pid, &request);
    if (err) {
        syslog_error("Error %d sending message...", err);
        exit(1);
    }

    syslog_info("gdemo waiting to ipc_receive()...");
    err = ipc_receive(&request);
    if (err) {
        syslog_error("Error %d receiving message...", err);
        exit(1);
    }
    syslog_info("Gotten answer from %d, it says %d!", request.header.sender, request.msg);

    syslog_info("gdemo trying ipc_send_receive()...");
    request.msg = 555;
    err = ipc_send_receive(gserver_pid, &request);
    if (err) {
        syslog_error("Error %d in send_receive...", err);
        exit(1);
    }
    syslog_info("Gotten reply from %d, it says %d!", request.header.sender, request.msg);



    syslog_info("gdemo finished....");
    return 0;
}
