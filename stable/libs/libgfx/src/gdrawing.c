#include "libgfx_internal.h"
#include "../include/gdrawing.h"
#include <stdlib.h>
#include <string.h>

typedef struct GDrawingData GDrawingData;

struct GDrawingData {
    GBuffer *buffer;

    Rect buffer_bounds; // for convenience
    Point origin;
    Rect clip;
    Color color;
    uint32_t thickness;
};

static void gd_set_color(GDrawing *d, Color color) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->color = color;
}
static void gd_set_clip(GDrawing *d, Rect clip) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->clip = rect_intersection(clip, data->buffer_bounds);
}
static void gd_set_origin(GDrawing *d, Point origin) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->origin = origin;
}
static void gd_set_thickness(GDrawing *d, uint32_t thickness) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->thickness = thickness;
}

static void gd_fill(GDrawing *d) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));

    // actually we should fill the intersection of buffer and clip, hence the clip
    for (uint32_t y = data->clip.y; y < (uint32_t)(data->clip.y + data->clip.height); y++) {
        uint32_t *span = (uint32_t *)gbuffer_pixel_at(data->buffer, data->clip.x, y);
        span_fill32(span, data->color, data->clip.width);
    }
}

static void gd_rect(GDrawing *d, Rect area) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));

    Rect paintable = rect_intersection(rect_reposition(area, data->origin), data->clip);
    if (rect_is_empty(paintable))
        return;

    for (uint32_t y = paintable.y; y < (uint32_t)(paintable.y + paintable.height); y++) {
        uint32_t *span = (uint32_t *)gbuffer_pixel_at(data->buffer, paintable.x, y);
        span_fill32(span, data->color, paintable.width);
    }
}

static void gd_border(GDrawing *d, Rect area) {
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));

    // reposition
    area = rect_reposition(area, data->origin);
    if (rect_is_empty(area) || rect_is_completely_outside(area, data->buffer_bounds))
        return;
    
    Rect border_areas[9];
    rect_split(area, data->thickness, border_areas);

    // each area may have different color in 3d,
    // and it may have different tile in rounded corners
    for (int i = 0; i < 9; i++) {
        if (i == 4) continue; // skip the mid-center

        Rect fillable = rect_intersection(border_areas[i], data->clip);
        if (rect_is_empty(fillable)) continue;

        for (uint32_t y = fillable.y; y < (uint32_t)(fillable.y + fillable.height); y++) {
            uint32_t *span = (uint32_t *)gbuffer_pixel_at(data->buffer, fillable.x, y);
            span_fill32(span, data->color, fillable.width);
        }
    }
}

static GDrawingOps static_ops = {
    .set_color = gd_set_color,
    .set_origin = gd_set_origin,
    .set_clip = gd_set_clip,
    .set_thickness = gd_set_thickness,

    .fill = gd_fill,
    .rect = gd_rect,
    .border = gd_border,
};

GDrawing *create_drawing_object(GBuffer *buffer) {
    if (buffer == NULL)
        return NULL;

    void *ptr = malloc(sizeof(GDrawing) + sizeof(GDrawingData));
    if (ptr == NULL)
        return NULL;
    
    GDrawing *draw = (GDrawing *)(ptr + 0);
    GDrawingData *data = (GDrawingData *)(ptr + sizeof(GDrawing));
    memset(draw, 0, sizeof(GDrawing));
    memset(data, 0, sizeof(GDrawingData));

    data->buffer = buffer;
    data->buffer_bounds = rect_of(0, 0, data->buffer->width, data->buffer->height);
    data->origin = point_of(0, 0);
    data->clip = data->buffer_bounds;
    data->color = color_black();

    // we don't need to set data
    draw->ops = &static_ops;
    return draw;
}
