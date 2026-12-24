#include "../include/rect.h"

#define min(a,b)  ((a)<(b)?(a):(b))
#define max(a,b)  ((a)>(b)?(a):(b))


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

Rect rect_align(Rect container, Rect floaty, Alignment align) {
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

void rect_split(Rect r, int thickness, Rect *areas_arr9) {
    int x1 = r.x;
    int x2 = r.x + thickness;
    int x3 = r.x + r.width - thickness;
    int y1 = r.y;
    int y2 = r.y + thickness;
    int y3 = r.y + r.height - thickness;
    int w2 = r.width - thickness - thickness;
    int h2 = r.height - thickness - thickness;

    // TOP: L/C/R
    areas_arr9[0] = rect_of(x1, y1, thickness, thickness);
    areas_arr9[1] = rect_of(x2, y1, w2,        thickness);
    areas_arr9[2] = rect_of(x3, y1, thickness, thickness);
    // MID: L/C/R
    areas_arr9[3] = rect_of(x1, y2, thickness, h2);
    areas_arr9[4] = rect_of(x2, y2, w2,        h2);
    areas_arr9[5] = rect_of(x3, y2, thickness, h2);
    // BOTTOM: L/C/R
    areas_arr9[6] = rect_of(x1, y3, thickness, thickness);
    areas_arr9[7] = rect_of(x2, y3, w2,        thickness);
    areas_arr9[8] = rect_of(x3, y3, thickness, thickness);
}