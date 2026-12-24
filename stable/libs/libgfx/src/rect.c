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
