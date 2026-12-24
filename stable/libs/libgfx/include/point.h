#pragma once


/// @brief Primitive coordinates object. Allows negative coordinates for flexibility.
typedef struct Point {
    int x;
    int y;
} Point;

static inline Point point_zero() { return (Point){ .x = 0, .y = 0 }; }
static inline Point point_of(int x, int y) { return (Point){ .x = x, .y = y }; }
static inline Point point_offset(Point p, int dx, int dy) { return (Point){ .x = p.x + dx, .y = p.y + dy }; }



