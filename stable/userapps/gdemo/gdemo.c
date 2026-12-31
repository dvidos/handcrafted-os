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
#include <gfx/available_fonts.h>

// ----------------------------------------------------------------

static void chk(int err, const char *process) {
    if (err) {
        syslog_error("Error %d when %d...", err, process);
        exit(1);
    }
}

// ----------------------------------------------------------------

#define FONT_SAMPLE(gd, name)       add_font_sample(gd, #name, &(name))



void add_font_sample(GDrawing *gd, const char *name, const GBitmapFont *font) {
    //const char *text = "1234: Lorem Ipsum dolot sit amet";
    const char *text = name;

    Size text_size;
    gfx_bitmap_font_measure_string(font, text, &text_size);

    gd->ops->set_color(gd, color_gray_of(0.66));
    gd->ops->border(gd, rect_from(point_zero(), text_size));

    gd->ops->set_font(gd, font);
    gd->ops->set_color(gd, color_black());
    gd->ops->draw_text(gd, text);

    gd->ops->move_origin(gd, point_of(0, text_size.height + 5));
}

void create_our_drawing(GBuffer **buffer, GDrawing **drawing) {

    GBuffer *gb = create_gbuffer_for_sharing(256, 512);
    if (gb == NULL) syslog_error("Failed creating gbuffer object");
    GDrawing *gd = create_drawing_object(gb);
    gd->ops->fill(gd);
    
    gd->ops->set_color(gd, color_gray_of(0.75));
    gd->ops->fill(gd);

    // gd->ops->set_color(gd, color_palette_tango_green());
    // gd->ops->rect(gd, rect_of(10, 10, 50, 100));
    // gd->ops->set_color(gd, color_palette_tango_bright_green());
    gd->ops->set_thickness(gd, 1);
    // gd->ops->border(gd, rect_of(40, 30, 75, 100));

    gd->ops->set_color(gd, color_black());
    gd->ops->set_origin(gd, point_of(10, 10));

    FONT_SAMPLE(gd, x_window_fixed_8);
    FONT_SAMPLE(gd, x_window_fixed_10);
    FONT_SAMPLE(gd, x_window_fixed_12);
    FONT_SAMPLE(gd, x_window_fixed_14);
    FONT_SAMPLE(gd, x_window_fixed_18);

    // FONT_SAMPLE(gd, adobe_helvetica_8);
    // FONT_SAMPLE(gd, adobe_helvetica_bold_8);
    // FONT_SAMPLE(gd, adobe_helvetica_oblique_8);

    FONT_SAMPLE(gd, adobe_helvetica_10);
    FONT_SAMPLE(gd, adobe_helvetica_bold_10);
    FONT_SAMPLE(gd, adobe_helvetica_oblique_10);
    
    FONT_SAMPLE(gd, adobe_helvetica_12);
    FONT_SAMPLE(gd, adobe_helvetica_bold_12);
    FONT_SAMPLE(gd, adobe_helvetica_oblique_12);
    
    FONT_SAMPLE(gd, adobe_helvetica_14);
    FONT_SAMPLE(gd, adobe_helvetica_bold_14);
    FONT_SAMPLE(gd, adobe_helvetica_oblique_14);
    
    FONT_SAMPLE(gd, adobe_helvetica_18);
    FONT_SAMPLE(gd, adobe_helvetica_bold_18);
    FONT_SAMPLE(gd, adobe_helvetica_oblique_18);
    
    // FONT_SAMPLE(gd, adobe_helvetica_24);
    // FONT_SAMPLE(gd, adobe_helvetica_bold_24);
    // FONT_SAMPLE(gd, adobe_helvetica_oblique_24);

    // FONT_SAMPLE(gd, adobe_courier_8);
    FONT_SAMPLE(gd, adobe_courier_10);
    FONT_SAMPLE(gd, adobe_courier_12);
    FONT_SAMPLE(gd, adobe_courier_14);
    FONT_SAMPLE(gd, adobe_courier_18);
    // FONT_SAMPLE(gd, adobe_courier_24);

    // FONT_SAMPLE(gd, source_sans_reg_8bpp_8_8);
    // FONT_SAMPLE(gd, source_sans_reg_8bpp_9_9);
    FONT_SAMPLE(gd, source_sans_12);
    FONT_SAMPLE(gd, source_sans_16);
    FONT_SAMPLE(gd, source_sans_24);
    // FONT_SAMPLE(gd, source_sans_reg_8bpp_24_24);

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
