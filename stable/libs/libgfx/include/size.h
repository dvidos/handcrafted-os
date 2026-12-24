#pragma once

#include <stdbool.h>

/// @brief Primitive dimensions object. Allows negative dimensions for flexibility.
typedef struct Size {
    int width;
    int height;
} Size;

static inline Size size_zero() { return (Size){ .width = 0, .height = 0 }; }
static inline Size size_of(int width, int height) { return (Size){ .width = width, .height = height }; }
static inline Size size_resize(Size s, int dw, int dh) { return (Size){ .width = s.width + dw, .height = s.height + dh }; }

static inline bool size_is_empty(Size s) { return s.width <= 0 && s.height <= 0; }
static inline bool sizes_are_equal(Size a, Size b) { return a.width == b.width && a.height == b.height; }



