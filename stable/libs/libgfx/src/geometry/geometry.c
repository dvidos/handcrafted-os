#include "../libgfx_internal.h"


void rect_split_rounded_fill_areas(Rect rect, int radius, Rect *top, Rect *middle, Rect *bottom, Rect *top_left, Rect *top_right, Rect *bottom_left, Rect *bottom_right) {
    *top          = rect_of(rect.x + radius, rect.y,  rect.width - (radius * 2), radius ); 
    *middle       = rect_of(rect.x, rect.y + radius, rect.width, rect.height - (radius * 2)); // includes left and right, for performance
    *bottom       = rect_of(rect.x + radius, rect.y + rect.height - radius, rect.width - (radius * 2), radius );
    *top_left     = rect_of(rect.x,                       rect.y,                        radius, radius);
    *top_right    = rect_of(rect.x + rect.width - radius, rect.y,                        radius, radius);
    *bottom_left  = rect_of(rect.x,                       rect.y + rect.height - radius, radius, radius);
    *bottom_right = rect_of(rect.x + rect.width - radius, rect.y + rect.height - radius, radius, radius);
}

void rect_split_rounded_border_areas(Rect rect, int radius, int thickness, Rect *top, Rect *bottom, Rect *left, Rect *right, Rect *top_left, Rect *top_right, Rect *bottom_left, Rect *bottom_right) {
    *top          = rect_of(rect.x + radius, rect.y, rect.width - (radius * 2), thickness); 
    *bottom       = rect_of(rect.x + radius, rect.y + rect.height - thickness, rect.width - (radius * 2), thickness);
    *left         = rect_of(rect.x, rect.y + radius, thickness, rect.height - (radius * 2));
    *right        = rect_of(rect.x + rect.width - thickness, rect.y + radius, thickness, rect.height - (radius * 2));

    *top_left     = rect_of(rect.x,                       rect.y,                        radius, radius);
    *top_right    = rect_of(rect.x + rect.width - radius, rect.y,                        radius, radius);
    *bottom_left  = rect_of(rect.x,                       rect.y + rect.height - radius, radius, radius);
    *bottom_right = rect_of(rect.x + rect.width - radius, rect.y + rect.height - radius, radius, radius);
}

Rect rect_intersection(Rect a, Rect b) {
    int x1 = max(a.x, b.x);
    int y1 = max(a.y, b.y);
    int x2 = min(a.x + a.width,  b.x + b.width);
    int y2 = min(a.y + a.height, b.y + b.height);

    // returns empty Rect if there is no intersection
    return (x2 <= x1 || y2 <= y1) ? rect_zero() : rect_of(x1, y1, x2 - x1, y2 - y1);
}

Rect rect_union(Rect a, Rect b) {
    if (a.width == 0 || a.height == 0) return b;
    if (b.width == 0 || b.height == 0) return a;
    int x1 = min(a.x, b.x);
    int y1 = min(a.y, b.y);
    int x2 = max(a.x + a.width,  b.x + b.width);
    int y2 = max(a.y + a.height, b.y + b.height);

    // the smallest rectangle that contains both areas
    return (Rect){ x1, y1, x2 - x1, y2 - y1 };
}

bool rect_is_completely_outside(Rect a, Rect container) { 
    return (
        a.x >= container.x + container.width ||
        a.y >= container.y + container.height ||
        a.x + a.width  < container.x ||
        a.y + a.height < container.y 
    );
}

bool rect_is_completely_inside(Rect a, Rect container) { 
    return (
        a.x >= container.x &&
        a.y >= container.y &&
        a.x + a.width  <= container.x + container.width &&
        a.y + a.height <= container.y + container.height 
    );
}

Rect rect_crop(Rect a, Rect viewport) {
    if (a.x < viewport.x) {
        a.width -= (viewport.x - a.x);
        a.x = viewport.x;
    }
    if (a.y < viewport.y) {
        a.height -= (viewport.y - a.y);
        a.y = viewport.y;
    }
    if (a.x + a.width > viewport.x + viewport.width) {
        a.width -= (a.x + a.width - (viewport.x + viewport.width));
    }
    if (a.y + a.height > viewport.y + viewport.height) {
        a.height -= (a.y + a.height - (viewport.y + viewport.height));
    }

    if (a.width  < 0) a.width  = 0;
    if (a.height < 0) a.height = 0;

    return a;
}

Rect rect_align(Rect container, Size floaty, Alignment align) {
    int x = 0;
    int y = 0;

    // horizontal
    if (align == ALIGN_TOP_LEFT || align == ALIGN_MIDDLE_LEFT || align == ALIGN_BOTTOM_LEFT)
        x = container.x;
    else if (align == ALIGN_TOP_CENTER || align == ALIGN_MIDDLE_CENTER || align == ALIGN_BOTTOM_CENTER)
        x = container.x + (container.width - floaty.width) / 2;
    else if (align == ALIGN_TOP_RIGHT || align == ALIGN_MIDDLE_RIGHT || align == ALIGN_BOTTOM_RIGHT)
        x = container.x + container.width - floaty.width;

    // vertical
    if (align == ALIGN_TOP_LEFT || align == ALIGN_TOP_CENTER || align == ALIGN_TOP_RIGHT)
        y = container.y;
    else if (align == ALIGN_MIDDLE_LEFT || align == ALIGN_MIDDLE_CENTER || align == ALIGN_MIDDLE_RIGHT)
        y = container.y + (container.height - floaty.height) / 2;
    else if (align == ALIGN_BOTTOM_LEFT || align == ALIGN_BOTTOM_CENTER || align == ALIGN_BOTTOM_RIGHT)
        y = container.y + container.height - floaty.height;

    return rect_of(x, y, floaty.width, floaty.height);
}

