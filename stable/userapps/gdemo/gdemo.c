#include <hcos/syslog.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gfx/gfx.h>
#include <gui/gui.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>
#include <hcos/shmem.h>

// ----------------------------------------------------------------

static void chk(int err, const char *process) {
    if (err) {
        syslog_error("Error %d when %d...", err, process);
        exit(1);
    }
}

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
    chk(err, "sending message");

    syslog_info("gdemo waiting to ipc_receive()...");
    err = ipc_receive(&request);
    chk(err, "receiving message");
    syslog_info("Gotten answer from %d, it says %d!", request.header.sender, request.msg);

    syslog_info("gdemo trying ipc_send_receive()...");
    request.msg = 555;
    err = ipc_send_receive(gserver_pid, &request);
    chk(err, "send+receive message");
    syslog_info("Gotten reply from %d, it says %d!", request.header.sender, request.msg);


    syslog_info("gdemo getting shared memory...");
    size_t mem_size = 256 * 256 * 4;
    uint32_t mid;
    err = shm_create(mem_size, SHM_FLAGS_WRITABLE, &mid);
    chk(err, "creating shared memory");
    syslog_info("Gotten shmid of %d", mid);

    uint8_t *addr = shm_map(mid, SHM_FLAGS_WRITABLE);
    syslog_info("Sh mem mapped to address 0x%x", addr);

    for (unsigned i = 0; i < mem_size;) {
        addr[i++] = 0xFF;
        addr[i++] = (i & 0xFF);
        addr[i++] = (i & 0xFF) >> 1;
        addr[i++] = (i & 0xFF) >> 2;
    }
    //syslog_hex_debug(addr, 64, addr);

    syslog_info("Sending to gserver");
    request.msg = 666; // assume this means "My buffer is ready"
    request.args.nums.n1 = mid;
    err = ipc_send(gserver_pid, &request);
    chk(err, "sending buffer to server");

    sleep(2);
    syslog_info("Unmapping");
    err = shm_unmap(addr);
    chk(err, "unmapping shared memory");
    err = shm_destroy(mid);
    chk(err, "destroying shared memory");


    syslog_info("gdemo finished....");
    return 0;
}
