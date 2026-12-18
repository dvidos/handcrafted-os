#include <hcos/syslog.h>
#include <gfx/gfx.h>
#include <gui/gui.h>

// ----------------------------------------------------------------


int main(int argc, char *argv[]) {
    syslog_info("gdemo running...");

    int gfv = gfx_version();
    int guv = gui_version();
    syslog_info("gfx version: %d, gui version: %d", gfv, guv);

    for (;;) sleep(3);
    return 0;
}
