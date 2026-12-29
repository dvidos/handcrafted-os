#include <hcos/syslog.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gfx/gdrawing.h>
#include <gui/gui.h>
#include <hcos/svc_registry.h>
#include <hcos/ipc.h>
#include <hcos/shmem.h>
#include <gui/client.h>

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
        err = svc_lookup(SVC_GUI_SERVER, &gserver_pid);
        if (!err) return gserver_pid;

        sleep(1);
    }
    
    syslog_error("Error %d getting graphics server id...");
    exit(1);
    return -1;
}

void server_raw_ipc_demo() {

    uint32_t server_pid = get_gserver_pid();
    syslog_info("Gotten graphics server pid of %d, ipc_sending() IPC message", server_pid);

    ipc_message_t request;
    memset(&request, 0, sizeof(request));
    request.msg_no = 111;
    int err = ipc_send(server_pid, &request);
    chk(err, "sending message");

    syslog_info("gdemo waiting to ipc_receive()...");
    err = ipc_receive(&request);
    chk(err, "receiving message");
    syslog_info("Gotten answer from %d, it says %d!", request.header.sender, request.msg_no);

    syslog_info("gdemo trying ipc_send_receive()...");
    request.msg_no = 555;
    err = ipc_send_receive(server_pid, &request);
    chk(err, "send+receive message");
    syslog_info("Gotten reply from %d, it says %d!", request.header.sender, request.msg_no);


    syslog_info("gdemo getting shared memory...");
    size_t mem_size = 256 * 256 * 4;
    uint32_t mid;
    err = shm_create(mem_size, SHM_FLAGS_WRITABLE, &mid);
    chk(err, "creating shared memory");
    syslog_info("Gotten shmid of %d", mid);

    uint8_t *addr = shm_map(mid, SHM_FLAGS_WRITABLE);
    syslog_info("Sh mem mapped to address 0x%x", addr);

    unsigned i = 0;
    while (i < mem_size) {
        addr[i] = 0xFF;
        i++;
        addr[i] = (i & 0xFF);
        i++;
        addr[i] = (i & 0xFF) >> 1;
        i++;
        addr[i] = (i & 0xFF) >> 2;
        i++;
    }
    //syslog_hex_debug(addr, 64, addr);

    syslog_info("Sending to gserver");
    request.msg_no = 666; // assume this means "My buffer is ready"
    request.args.n1 = mid;
    err = ipc_send(server_pid, &request);
    chk(err, "sending buffer to server");
    sleep(1);


    // let's try another way
    GBuffer *gb = create_gbuffer_using_external_mem(256, 256, addr, mem_size);
    if (gb == NULL) syslog_error("Failed creating gbuffer object");
    GDrawing *gd = create_drawing_object(gb);
    gd->ops->fill(gd);
    
    request.msg_no = 666; // assume this means "My buffer is ready"
    request.args.n1 = mid;
    err = ipc_send(server_pid, &request);
    chk(err, "sending buffer to server");
    sleep(1);

    gd->ops->set_color(gd, color_palette_tango_dark_gray());
    gd->ops->fill(gd);
    gd->ops->set_color(gd, color_palette_tango_green());
    gd->ops->rect(gd, rect_of(10, 10, 50, 100));
    gd->ops->set_color(gd, color_palette_tango_bright_green());
    gd->ops->set_thickness(gd, 5);
    gd->ops->border(gd, rect_of(40, 30, 75, 100));
    request.msg_no = 666; // assume this means "My buffer is ready"
    request.args.n1 = mid;
    err = ipc_send(server_pid, &request);
    chk(err, "sending buffer to server");
    sleep(1);

    syslog_info("Unmapping");
    err = shm_unmap(addr);
    chk(err, "unmapping shared memory");
    err = shm_destroy(mid);
    chk(err, "destroying shared memory");
}

void create_our_drawing(GBuffer **buffer, GDrawing **drawing) {

    GBuffer *gb = create_gbuffer_for_sharing(256, 256);
    if (gb == NULL) syslog_error("Failed creating gbuffer object");
    GDrawing *gd = create_drawing_object(gb);
    gd->ops->fill(gd);
    
    gd->ops->set_color(gd, color_palette_tango_dark_gray());
    gd->ops->fill(gd);
    gd->ops->set_color(gd, color_palette_tango_green());
    gd->ops->rect(gd, rect_of(10, 10, 50, 100));
    gd->ops->set_color(gd, color_palette_tango_bright_green());
    gd->ops->set_thickness(gd, 5);
    gd->ops->border(gd, rect_of(40, 30, 75, 100));

    *buffer = gb;
    *drawing = gd;
}


void server_gui_lib_demo() {
    GuiConnection con;
    GuiResult res;

    con.debug_comms = true;
    res = gui_connect(&con);
    chk(res, "connecting");
    
    GBuffer *buff;
    GDrawing *draw;
    create_our_drawing(&buff, &draw);

    uint32_t surf_id;
    res = gui_create_surface(&con,
        buff->shm_id,
        size_of(buff->width, buff->height),
        buff->stride,
        SURF_LAYER_NORMAL,
        &surf_id);
    chk(res, "creating surface");

    res = gui_present_surface(&con, surf_id);
    chk(res, "presenting surface");

    res = gui_destroy_surface(&con, surf_id);
    chk(res, "destroying surface");

    res = gui_disconnect(&con);
    chk(res, "disconnecting");
}

int main(int argc, char *argv[]) {
    sleep(1); // give time to gui_server to prepare
    syslog_info("gdemo running...");

    // int gfv = gfx_version();
    // int guv = gui_version();
    // syslog_info("gfx version: %d, gui version: %d", gfv, guv);

    // server_raw_ipc_demo();

    server_gui_lib_demo();

    syslog_info("gdemo finished....");
    sleep(10);
    return 0;
}
