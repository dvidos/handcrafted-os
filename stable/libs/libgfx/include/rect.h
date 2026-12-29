#pragma once

#include <stdbool.h>
#include "point.h"
#include "size.h"


/// @brief Primitive rectangle / box / frame / bounds object.
typedef struct Rect {
    int x;
    int y;
    int width;
    int height;
} Rect;

/// @brief 2D Alignment: top/middle/bottom, left/center/right
typedef enum Alignment {
    ALIGN_TOP_LEFT      = 1,
    ALIGN_MIDDLE_LEFT,
    ALIGN_BOTTOM_LEFT,
    ALIGN_TOP_CENTER,
    ALIGN_MIDDLE_CENTER,
    ALIGN_BOTTOM_CENTER,
    ALIGN_TOP_RIGHT,
    ALIGN_MIDDLE_RIGHT,
    ALIGN_BOTTOM_RIGHT,
} Alignment;

static inline Rect  rect_of(int x, int y, int w, int h)        { return (Rect){ .x = x, .y = y, .width = w, .height = h }; }
static inline Rect  rect_from(Point origin, Size size)         { return (Rect){ .x = origin.x, .y = origin.y, .width = size.width, .height = size.height }; }
static inline Rect  rect_zero()                                { return (Rect){ .x = 0, .y = 0, .width = 0, .height = 0 }; }
static inline Rect  rect_with(Point p, Size s)                 { return (Rect){ .x = p.x, .y = p.y, .width = s.width, .height = s.height }; }
static inline Rect  rect_move(Rect r, int dx, int dy)          { return (Rect){ .x = r.x + dx, .y = r.y + dy, .width = r.width, .height = r.height }; }
static inline Rect  rect_reposition(Rect r, Point origin)      { return (Rect){ .x = r.x + origin.x, .y = r.y + origin.y, .width = r.width, .height = r.height }; }
static inline Rect  rect_grow(Rect r, int dx, int dy)          { return (Rect){ .x = r.x, .y = r.y, .width = r.width + dx, .height = r.height + dy }; }
static inline Rect  rect_to_local(Rect r, Rect container)      { return (Rect){ .x = r.x - container.x, .y = r.y - container.y, .width = r.width, .height = r.height }; }
static inline Rect  rect_to_global(Rect r, Rect container)     { return (Rect){ .x = r.x + container.x, .y = r.y + container.y, .width = r.width, .height = r.height }; }
static inline Point rect_origin(Rect r)                        { return (Point){ .x = r.x, .y = r.y }; }
static inline Point rect_distance(Rect a, Rect b)              { return (Point){ .x = a.x - b.x, .y = a.y - b.y }; }
static inline Size  rect_size(Rect r)                          { return (Size){ .width = r.width, .height = r.height }; }
              Rect  rect_intersection(Rect a, Rect b);
              Rect  rect_union(Rect a, Rect b);
              Rect  rect_crop(Rect a, Rect viewport);
              Rect  rect_align(Rect container, Rect floaty, Alignment align);
              void  rect_split(Rect r, int thickness, Rect *areas_arr9);
static inline bool  rect_is_empty(Rect a)                      { return a.width <= 0 || a.height <= 0; }
static inline bool  rect_contains(Rect a, Point p)             { return p.x >= a.x && p.x < a.x + a.width && p.y >= a.y && p.y < a.y + a.height; }
static inline bool  rects_are_equal(Rect a, Rect b)            { return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height; }
static inline bool  rect_is_completely_outside(Rect r, Rect container) { return (r.x >= container.x + container.width || r.y >= container.y + container.height || r.x + r.width  < container.x || r.y + r.height < container.y); }
static inline bool  rect_is_completely_inside(Rect r, Rect container)  { return (r.x >= container.x && r.y >= container.y && r.x + r.width  <= container.x + container.width && r.y + r.height <= container.y + container.height); }

static inline Point point_to_local(Point p, Rect container)    { return (Point){ .x = p.x - container.x, .y = p.y - container.y }; }
static inline Point point_to_global(Point p, Rect container)   { return (Point){ .x = p.x + container.x, .y = p.y + container.y }; }
