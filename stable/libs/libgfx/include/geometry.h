#pragma once
#include <stdint.h>
#include <stdbool.h>


typedef struct Point {
    int x;
    int y;
} Point;

typedef struct Size {
    int width;
    int height;
} Size;

typedef struct Vector {
    int dx;
    int dy;
} Vector;

typedef struct VectorF {
    float dx;
    float dy;
} VectorF;

typedef struct Rect {
    int x;
    int y;
    int width;
    int height;
} Rect;

typedef float Factor; // in range [0..1], inclusively. Represents 0%..100% etc.

typedef enum Alignment {
    ALIGN_TOP_LEFT,
    ALIGN_MIDDLE_LEFT,
    ALIGN_BOTTOM_LEFT,
    ALIGN_TOP_CENTER,
    ALIGN_MIDDLE_CENTER,
    ALIGN_BOTTOM_CENTER,
    ALIGN_TOP_RIGHT,
    ALIGN_MIDDLE_RIGHT,
    ALIGN_BOTTOM_RIGHT,
} Alignment;

static inline int min(int a, int b) { return a < b ? a : b; }
static inline int max(int a, int b) { return a > b ? a : b; }

static inline Point point_of(int x, int y)                      { return (Point){.x = x, .y = y}; }
static inline Point point_zero()                                { return (Point){.x = 0, .y = 0}; }
static inline Point point_move(Point p, int dx, int dy)         { return (Point){.x = p.x + dx, .y = p.y + dy}; }
static inline Point point_translate(Point p, Point delta)       { return (Point){.x = p.x + delta.x, .y = p.y + delta.y}; }
static inline bool  point_is_inside(Point p, Rect a)            { return p.x >= a.x && p.x < a.x + a.width && p.y >= a.y && p.y < a.y + a.height; }
static inline Point point_to_local(Point p, Rect container)     { return point_of(p.x - container.x, p.y - container.y); }
static inline Point point_to_global(Point p, Rect container)    { return point_of(p.x + container.x, p.y + container.y); }

static inline Size  size_of(int w, int h)                       { return (Size){.width = w, .height = h}; }
static inline Size  size_zero()                                 { return (Size){.width = 0, .height = 0}; }
static inline bool  size_is_empty(Size s)                       { return s.width <= 0 || s.height <= 0; }
static inline Size  size_grow(Size s, int dx, int dy)           { return (Size){.width = s.width + dx, .height = s.height + dy}; }
static inline Size  size_grow_by(Size s, int delta)             { return (Size){.width = s.width + delta, .height = s.height + delta}; }

static inline Rect  rect_of(int x, int y, int w, int h)        { return (Rect){.x = x, .y = y, .width = w, .height = h}; }
static inline Rect  rect_zero()                                { return (Rect){.x = 0, .y = 0, .width = 0, .height = 0}; }
static inline Rect  rect_with(Point p, Size s)                 { return (Rect){.x = p.x, .y = p.y, .width = s.width, .height = s.height}; }
static inline bool  rect_is_empty(Rect a)                      { return a.width <= 0 || a.height <= 0; }
static inline bool  rect_contains(Rect a, Point p)             { return p.x >= a.x && p.x < a.x + a.width && p.y >= a.y && p.y < a.y + a.height; }
static inline Rect  rect_between(Point p1, Point p2)           { return (Rect){.x = min(p1.x,p2.x), .y = min(p1.y,p2.y), .width = max(p1.x,p2.x) - min(p1.x,p2.x), .height = max(p1.y,p2.y) - min(p1.y,p2.y)}; }
static inline Rect  rect_grow(Rect a, int dx, int dy)          { return (Rect){.x = a.x - dx, .y = a.y - dy, .width = a.width + 2*dx, .height = a.height + 2*dy}; }
static inline Rect  rect_move(Rect a, int dx, int dy)          { return (Rect){.x = a.x + dx, .y = a.y + dy, .width = a.width, .height = a.height}; }
static inline Rect  rect_translate(Rect a, Point delta)        { return (Rect){.x = a.x + delta.x, .y = a.y + delta.y, .width = a.width, .height = a.height}; }
static inline Rect  rect_to_local(Rect a, Rect container)      { return (Rect){.x = a.x - container.x, .y = a.y - container.y, .width = a.width, .height = a.height}; }
static inline Rect  rect_to_global(Rect a, Rect container)     { return (Rect){.x = a.x + container.x, .y = a.y + container.y, .width = a.width, .height = a.height}; }
static inline Point rect_location(Rect a)                      { return (Point){.x = a.x, .y = a.y}; }
static inline Size  rect_size(Rect a)                          { return (Size){.width = a.width, .height = a.height}; }
static inline Point rect_top_right(Rect a)                     { return point_of(a.x + a.width - 1, a.y); }
static inline Point rect_bottom_left(Rect a)                   { return point_of(a.x, a.y + a.height - 1); }
static inline Point rect_bottom_right(Rect a)                  { return point_of(a.x + a.width - 1, a.y + a.height - 1); }
static inline Point rect_bottom_right_exclusive(Rect a)        { return point_of(a.x + a.width, a.y + a.height); }
              void  rect_split_rounded_fill_areas(Rect rect, int radius, Rect *top, Rect *middle, Rect *bottom, Rect *top_left, Rect *top_right, Rect *bottom_left, Rect *bottom_right);
              void  rect_split_rounded_border_areas(Rect rect, int radius, int thickness, Rect *top, Rect *bottom, Rect *left, Rect *right, Rect *top_left, Rect *top_right, Rect *bottom_left, Rect *bottom_right);
              Rect  rect_intersection(Rect a, Rect b);
              Rect  rect_union(Rect a, Rect b);
              bool  rect_is_completely_outside(Rect a, Rect container);
              bool  rect_is_completely_inside(Rect a, Rect container);
              Rect  rect_crop(Rect a, Rect viewport);
              Rect  rect_align(Rect container, Size floaty, Alignment align);


static inline Vector  vector_of(int dx, int dy)                 { return (Vector){.dx = dx, .dy = dy}; }
static inline Vector  vector_zero()                             { return (Vector){.dx = 0, .dy = 0}; }
static inline bool    vector_is_zero(Vector v)                  { return (v.dx == 0 && v.dy == 0); }
static inline Vector  vector_from_to(Point a, Point b)          { return (Vector){.dx = b.x - a.x, .dy = b.y - a.y}; }
static inline int     vector_squared_distance(Vector v)         { return (v.dx * v.dx) + (v.dy * v.dy); }

static inline VectorF vectorf_of(float dx, float dy)            { return (VectorF){.dx = dx, .dy = dy}; }
static inline VectorF vectorf_zero()                            { return (VectorF){.dx = 0, .dy = 0}; }
static inline bool    vectorf_is_zero(VectorF v)                { return (v.dx == 0 && v.dy == 0); }
static inline VectorF vectorf_from_to(Point a, Point b)         { return (VectorF){.dx = b.x - a.x, .dy = b.y - a.y}; }
static inline float   vectorf_dot_product(VectorF a, VectorF b) { return a.dx * b.dx + a.dy * b.dy; }


static inline Factor   factor_clamp(Factor n)           { return (n < 0.0f) ? 0.0f : (n > 1.0f ? 1.0f : n); }
static inline Factor   factor_from_u8(uint8_t v)        { return (Factor)v / 255.0f; }
static inline Factor   factor_from_u16(uint16_t v)      { return (Factor)v / 65535.0f; }
static inline Factor   factor_from_u32(uint32_t v)      { return (Factor)v / 4294967295.0f; }
static inline Factor   factor_from_percent(int percent) { return factor_clamp(percent / 100.0f); }
static inline uint8_t  factor_to_u8(Factor n)           { return (uint8_t)(factor_clamp(n) * 255.0f + 0.5f); }
static inline uint16_t factor_to_u16(Factor n)          { return (uint16_t)(factor_clamp(n) * 65535.0f + 0.5f); }
static inline uint32_t factor_to_u32(Factor n)          { return (uint32_t)(factor_clamp(n) * 4294967295.0f + 0.5f); }
static inline Factor   factor_invert(Factor n)          { return 1.0f - factor_clamp(n); }
static inline Factor   factor_mul(Factor a, Factor b)   { return factor_clamp(a * b); }
static inline int      factor_scale_into_range(Factor n, int min, int max)       { return min + (int)(factor_clamp(n) * (max - min) + 0.5f); }
static inline float    factor_scale_into_rangef(Factor n, float min, float max)  { return min + factor_clamp(n) * (max - min); }
static inline float    factor_interpolate(float a, float b, Factor t)            { return a + factor_clamp(t) * (b - a); }


