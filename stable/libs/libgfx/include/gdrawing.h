#pragma once
#include "gbuffer.h"
#include "rect.h"
#include "color.h"


/// @brief Drawing object, using a GBuffer, holding clipping and other info
typedef struct GDrawing GDrawing;
typedef struct GDrawingOps GDrawingOps;

struct GDrawing {
    GDrawingOps *ops;
};

struct GDrawingOps {
    void (*set_color)(GDrawing *d, Color color);
    void (*set_origin)(GDrawing *d, Point origin);
    void (*set_clip)(GDrawing *d, Rect clip);

    // void (*push_state)(GDrawing *d);
    // void (*pop_state)(GDrawing *d);

    void (*fill)(GDrawing *d);
    void (*filled_rect)(GDrawing *d, Rect area);
    // void (*hline)(GDrawing *d, Point origin, int width);
    // void (*vline)(GDrawing *d, Point origin, int height);
    // void (*border)(GDrawing *d, Rect area);

    // void (*blit_copy)(GDrawing *d);
    // void (*blit_blend)(GDrawing *d);
    // void (*blit_scaled)(GDrawing *d);

    // // uses primitive internal font for now
    // void (*measure_basic_text)(GDrawing *d, const char *text, int *width);
    // void (*draw_basic_text)(GDrawing *d, const char *text);
};


GDrawing *create_drawing_object(GBuffer *buffer);
