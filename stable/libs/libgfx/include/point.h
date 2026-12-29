#pragma once

#include <stdbool.h>

/// @brief Primitive coordinates object. Allows negative coordinates for flexibility.
typedef struct Point {
    int x;
    int y;
} Point;

static inline Point point_zero() { return (Point){ .x = 0, .y = 0 }; }
static inline Point point_of(int x, int y) { return (Point){ .x = x, .y = y }; }
static inline Point point_move(Point p, int dx, int dy) { return (Point){ .x = p.x + dx, .y = p.y + dy }; }
static inline Point point_reposition(Point p, Point origin) { return (Point){ .x = p.x + origin.x, .y = p.y + origin.y }; }
static inline Point point_distance(Point a, Point b) { return (Point){ .x = a.x - b.x, .y = a.y - b.y }; }

static inline bool point_is_zero(Point p) { return p.x == 0 && p.y == 0; }
static inline bool points_are_equal(Point a, Point b) { return a.x == b.x && a.y == b.y; }


