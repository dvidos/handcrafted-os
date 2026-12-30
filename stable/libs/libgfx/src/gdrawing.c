#include "libgfx_internal.h"
#include "../include/gdrawing.h"
#include "../include/bitmap_font.h"
#include <stdlib.h>
#include <string.h>
#include <hcos/syslog.h>

typedef struct GDrawingData GDrawingData;

struct GDrawingData {
    GBuffer *buffer;

    Rect buffer_bounds; // for convenience
    Point origin;
    Rect clip;
    Color color;
    uint32_t thickness;
    const GBitmapFont *font;
};

static void gd_set_color(GDrawing *d, Color color) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->color = color;
}
static void gd_set_clip(GDrawing *d, Rect clip) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->clip = rect_intersection(clip, data->buffer_bounds);
}
static void gd_set_origin(GDrawing *d, Point origin) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->origin = origin;
}
static void gd_move_origin(GDrawing *d, Point delta) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->origin = point_reposition(data->origin, delta);
}
static void gd_set_thickness(GDrawing *d, uint32_t thickness) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->thickness = thickness;
}
static void gd_set_font(GDrawing *d, const GBitmapFont *font) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));
    data->font = font;
}

static void gd_fill(GDrawing *d) {
    if (d == NULL) return;
    GDrawingData *data = (GDrawingData *)(((char*)d) + sizeof(GDrawing));

    // actually we should fill the intersection of buffer and clip, hence the clip
    for (uint32_t y = data->clip.y; y < (uint32_t)(data->clip.y + data->clip.height); y++) {
        uint32_t *span = (uint32_t *)gbuffer_pixel_at(data->buffer, data->clip.x, y);
        span_fill32(span, data->color, data->clip.width);
    }
}

static void gd_rect(GDrawing *d, Rect area) {
    if (d == NULL) return;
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
    if (d == NULL) return;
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

// -----------------------------------------------------------------------------

typedef struct {
    Point src_start;
    Point dst_start;
    Size size;
    bool valid;
} BlitPlan;

static BlitPlan _prepare_blit_plan(const GBuffer *src, Rect src_rect, const GDrawingData *data, Point dst_pos) {
    BlitPlan plan = { .valid = false };
    if (src == NULL || data == NULL)
        return plan;

    Rect src_bounds = rect_of(0, 0, src->width, src->height);
    Rect src_valid = rect_intersection(src_rect, src_bounds);
    if (rect_is_empty(src_valid))
        return plan;

    Point src_delta = rect_distance(src_valid, src_rect);
    Point dst_origin = point_reposition(point_reposition(dst_pos, data->origin), src_delta);
    Rect dst_candidate = rect_from(dst_origin, rect_size(src_valid));

    Rect dst_valid = rect_intersection(rect_intersection(dst_candidate, data->buffer_bounds), data->clip);
    if (rect_is_empty(dst_valid))
        return plan;

    Point dst_delta = rect_distance(dst_valid, dst_candidate);
    plan.src_start = point_reposition(rect_origin(src_valid), dst_delta);
    plan.dst_start = rect_origin(dst_valid);
    plan.size = rect_size(dst_valid);
    plan.valid = true;
    return plan;
}

static void _do_blit_operation(GDrawing *d, const GBuffer *src, Rect src_rect, Point dst_pos, span_copier_func span_copier) {
    if (d == NULL || src == NULL || span_copier == NULL)
        return;

    const GDrawingData *data = (const GDrawingData *)(((const char *)d) + sizeof(GDrawing));
    BlitPlan plan = _prepare_blit_plan(src, src_rect, data, dst_pos);
    if (!plan.valid)
        return;

    for (uint32_t dy = 0; dy < (uint32_t)plan.size.height; dy++) {
        void *src_span = gbuffer_pixel_at(src, plan.src_start.x, plan.src_start.y + (int)dy);
        void *dst_span = gbuffer_pixel_at(data->buffer, plan.dst_start.x, plan.dst_start.y + (int)dy);
        span_copier(dst_span, src_span, (uint32_t)plan.size.width);
    }
}

static void gd_blit_copy(GDrawing *d, const GBuffer *src, Rect src_rect, Point dst_pos) {
    _do_blit_operation(d, src, src_rect, dst_pos, span_copy32);
}

static void gd_blit_blend(GDrawing *d, const GBuffer *src, Rect src_rect, Point dst_pos) {
    _do_blit_operation(d, src, src_rect, dst_pos, span_blend32);
}

// ------------------------------------------------------------------------

typedef void glyph_drawing_func(const GDrawingData *data, const GBitmapGlyph *glyph, Point origin, Rect clip);

static void draw_glyph_1bpp_clipped(const GDrawingData *data, const GBitmapGlyph *glyph, Point origin, Rect clip) {
    int clip_x_end = clip.x + clip.width, clip_y_end = clip.y + clip.height;
    Color buffer[256]; // Guard or heap-allocate if clip.width > 256.

    size_t row_bytes = ((size_t)glyph->width + 7u) / 8u;

    for (int y = clip.y; y < clip_y_end; y++) {
        uint16_t row = (uint16_t)(y - origin.y);
        const uint8_t *row_ptr = data->font->pixels + glyph->offset + ((size_t)row * row_bytes);

        for (int x = clip.x; x < clip_x_end; x++) {
            uint16_t col = (uint16_t)(x - origin.x);
            uint8_t byte = row_ptr[col / 8u];
            uint8_t mask = (uint8_t)(0x80u >> (col & 7u));
            buffer[x - clip.x] = (byte & mask) ? data->color : 0;
        }

        uint32_t *dst = gbuffer_pixel_at(data->buffer, clip.x, y);
        span_blend32(dst, buffer, (uint32_t)clip.width);
    }
}

static void draw_glyph_8bpp_clipped(const GDrawingData *data, const GBitmapGlyph *glyph, Point origin, Rect clip) {
    int clip_x_end = clip.x + clip.width, clip_y_end = clip.y + clip.height;
    Color buffer[256]; // Guard or heap-allocate if clip.width > 256.
    uint8_t base_alpha = color_a(data->color);

    for (int y = clip.y; y < clip_y_end; y++) {
        uint16_t row = (uint16_t)(y - origin.y);
        const uint8_t *glyph_data = data->font->pixels + glyph->offset + (size_t)row * glyph->width;

        for (int x = clip.x; x < clip_x_end; x++) {
            uint8_t pixel_coverage = glyph_data[x - origin.x]; // 0=trans, 255=color
            uint8_t pixel_alpha = (uint8_t)(((uint16_t)pixel_coverage * base_alpha + 127u) / 255u);
            buffer[x - clip.x] = pixel_coverage ? color_with_alpha(pixel_alpha, data->color) : 0;
        }

        uint32_t *dst = gbuffer_pixel_at(data->buffer, clip.x, y);
        span_blend32(dst, buffer, clip.width);
    }
}

static void gd_draw_text(GDrawing *d, const char *text) {
    // use origin, clip, font, color.
    if (d == NULL || text == NULL)
        return;
    const GDrawingData *data = (const GDrawingData *)(((const char *)d) + sizeof(GDrawing));
    if (data->font == NULL)
        return;

    // find drawing function
    glyph_drawing_func *draw_glyph_clipped = NULL;
    if      (data->font->bpp == 1) draw_glyph_clipped = draw_glyph_1bpp_clipped;
    else if (data->font->bpp == 8) draw_glyph_clipped = draw_glyph_8bpp_clipped;
    else return; // not supported

    // see if completely out of clip
    Size text_size = size_zero();
    gfx_bitmap_font_measure_string(data->font, text, &text_size);
    Rect text_rect = rect_from(data->origin, text_size);
    Rect text_clipped = rect_intersection(text_rect, data->buffer_bounds);
    text_clipped = rect_intersection(text_clipped, data->clip);
    if (rect_is_empty(text_clipped))
        return;

    // - tracking curr_point.x and baseline_y in the loop
    // - glyph_origin will be the tracking, after adding bearings
    // - glyph_clipped will be from the glyph dimensions

    Point curr_point = data->origin;
    int baseline_y = curr_point.y + data->font->ascent;
    for (const char *p = (const char *)text; *p; p++) {
        char c = *p;
        if (c == '\n') {
            curr_point.x = data->origin.x;
            baseline_y += data->font->line_height;
            continue;
        }
        if (c == '\r')
            continue;
        
        const GBitmapGlyph *glyph = gfx_bitmap_font_find_glyph(data->font, c);
        if (glyph == NULL)
            continue;

        Point glyph_origin = point_of(curr_point.x + glyph->bearing_x, baseline_y - glyph->bearing_y);
        Rect glyph_rect = rect_from(glyph_origin, size_of(glyph->width, glyph->height));
        Rect glyph_clipped = rect_intersection(glyph_rect, text_clipped);
        if (!rect_is_empty(glyph_clipped))
            draw_glyph_clipped(data, glyph, glyph_origin, glyph_clipped);

        // should advance even if clipped (think text left of clip area)
        curr_point.x += glyph->advance; 
    }
}


// ------------------------------------------------------------------------

static void gd_destroy(GDrawing *d) {
    if (d != NULL)
        free(d);
}

// ---------------------------------------------------------------------------------

static GDrawingOps static_ops = {
    .set_color = gd_set_color,
    .set_origin = gd_set_origin,
    .set_clip = gd_set_clip,
    .set_thickness = gd_set_thickness,
    .set_font = gd_set_font,
    .move_origin = gd_move_origin,

    .fill = gd_fill,
    .rect = gd_rect,
    .border = gd_border,
    .blit_copy = gd_blit_copy,
    .blit_blend = gd_blit_blend,
    .draw_text = gd_draw_text,

    .destroy = gd_destroy,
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
