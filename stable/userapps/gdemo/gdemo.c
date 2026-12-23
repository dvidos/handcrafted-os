#include <hcos/syslog.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gfx/gfx.h>
#include <gui/gui.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>

// ----------------------------------------------------------------


int main(int argc, char *argv[]) {
    syslog_info("gdemo running...");

    int gfv = gfx_version();
    int guv = gui_version();
    syslog_info("gfx version: %d, gui version: %d", gfv, guv);

    syslog_info("gdemo pausing a bit for the graphics server to start...");
    sleep(2);

    syslog_info("Querying graphics server pid...");
    uint32_t gserver_pid;
    int err = svc_lookup(SVC_GSERVER, &gserver_pid);
    if (err) {
        syslog_error("Error %d getting server id...");
        exit(1);
    }

    syslog_info("Gotten graphics server pid of %d, sending IPC message", gserver_pid);
    ipc_message_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = 111;
    err = ipc_send(gserver_pid, &msg);
    if (err) {
        syslog_error("Error %d sending message...", err);
        exit(1);
    }

    syslog_info("gdemo waiting for some IPC answer...");
    pid_t sender;
    err = ipc_receive(&sender, &msg);
    syslog_info("Gotten answer from %d, it says %d!", sender, msg.type);


    syslog_info("gdemo finished....");
    return 0;
}
