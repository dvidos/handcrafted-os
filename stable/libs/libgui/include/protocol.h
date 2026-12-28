#pragma once

typedef enum GuiResult GuiResult;

enum GuiResult {
    GUI_RSLT_OK = 0,
    GUI_RSLT_NO_SERVER = -1,
    GUI_RSLT_IPC_ERROR = -2,
    GUI_RSLT_NOT_FOUND = -3,
    GUI_RSLT_NOT_SUPPORTED = -4,
    GUI_RSLT_NOT_PERMITTED = -5,
    GUI_RSLT_INVALID_ARG = -6,
    GUI_RSLT_CONFLICT = -7,
};

enum GuiSurfaceFlags {
    SURF_NONE = 0,

    // layering
    SURF_LAYER_BG,          // background, decorational
    SURF_LAYER_NORMAL,      // app windows
    SURF_LAYER_DOCK,        // for docks, panels, etc
    SURF_LAYER_POPUP,       // for tooltip, menus, etc

    // window decoration
    SURF_WIN_DECORATED,     // title, borders etc, else nothing.

    // surface transparency
    SURF_OPAQUE,            // no transparency, use simple & fast copy
    SURF_TRANSPARENT,       // has transparency, use precomputed premultiplied alpha

    // visibility
    SURF_HIDDEN,            // keep allocated and mapped, but omit from blit.

    // input filtering
    SURF_PASSTHROUGH,       // skip from pointer hit-test
    SURF_NO_KBD_FOCUS,      // do not assign keyboard focus

    // movability
    SURF_FIXED_POS,         // suppress drag/move and skip auto placement
};

const char *gui_result_name(GuiResult result);

