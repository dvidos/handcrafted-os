#pragma once
#include "gbuffer.h"
#include "rect.h"
#include "color.h"
#include "bitmap_font.h"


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
    void (*set_thickness)(GDrawing *d, uint32_t thickness);
    void (*set_font)(GDrawing *d, const GBitmapFont *font);
    void (*move_origin)(GDrawing *d, Point delta);

    // void (*push_state)(GDrawing *d);
    // void (*pop_state)(GDrawing *d);

    void (*fill)(GDrawing *d);
    void (*rect)(GDrawing *d, Rect area);
    void (*border)(GDrawing *d, Rect area);

    void (*blit_copy)(GDrawing *d, const GBuffer *src, Rect src_rect, Point dst_pos);
    void (*blit_blend)(GDrawing *d, const GBuffer *src, Rect src_rect, Point dst_pos);
    // void (*blit_scaled)(GDrawing *d, const GBuffer *src, Rect src_rect, Rect dst_rect);

    void (*draw_text)(GDrawing *d, const char *text);

    void(*destroy)(GDrawing *d);
};


GDrawing *create_drawing_object(GBuffer *buffer);
