#pragma once

#include "geometry.h"
#include "color.h"


/**
 * @brief A structure holding a specific graphics buffer (pixels). Allows drawing operations.
 * 
 */
typedef struct gbuffer gbuffer_t;


gbuffer_t *create_gbuffer(int width, int height);
int gbuffer_destroy(gbuffer_t *t);

int gbuffer_fill(gbuffer_t *t, color_t color);
int gbuffer_rect(gbuffer_t *t, color_t color, Rect rect);
int gbuffer_rounded_rect(gbuffer_t *t, color_t color, Rect rect, int radius);
int gbuffer_border(gbuffer_t *t, color_t color, Rect rect, int thickness);
int gbuffer_rounded_border(gbuffer_t *t, color_t color, Rect rect, int thickness, int radius);


