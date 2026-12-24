#pragma once
#include <stdint.h>


/// @brief Primitive ARGB color definition, with lots of helpers
typedef uint32_t Color;


static inline Color color_rgb(uint8_t r, uint8_t g, uint8_t b)             { return ((uint32_t)0xFF000000) | (((uint32_t)r) << 16) | (((uint32_t)g) << 8) | (((uint32_t)b) << 0); }
static inline Color color_argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) { return (((uint32_t)a)  << 24) | (((uint32_t)r) << 16) | (((uint32_t)g) << 8) | (((uint32_t)b) << 0); }
static inline Color color_black()               { return 0xFF000000; }
static inline Color color_white()               { return 0xFFFFFFFF; }
static inline Color color_gray(uint8_t value)   { return color_argb(0xFF, value, value, value); }
static inline Color color_gray_of(float factor) { return color_argb(0xFF, (uint8_t)(factor * 0xFF), (uint8_t)(factor * 0xFF), (uint8_t)(factor * 0xFF)); }
static inline Color color_transparent()         { return 0x00000000; }

static inline uint8_t color_a(Color c) { return (c >> 24); }
static inline uint8_t color_r(Color c) { return (c >> 16); }
static inline uint8_t color_g(Color c) { return (c >>  8); }
static inline uint8_t color_b(Color c) { return (c >>  0); }

static inline Color   color_with_alpha(uint8_t alpha, Color clr) { return (((uint32_t)alpha) << 24) | (clr & 0xFFFFFF); }
static inline Color   color_with_alpha_factor(float alpha_factor, Color clr) { return (((uint32_t)(alpha_factor * 0xFF)) << 24) | (clr & 0xFFFFFF); }
static inline uint8_t color_blend_channel(uint8_t bottom, uint8_t top, uint8_t alpha) { return (((uint32_t)bottom * (255 - alpha)) + ((uint32_t)top * (alpha))) / 255; }
static inline Color   color_alpha_to_heatmap(uint8_t a) { return (a < 128) ? color_rgb(0, a*2, 255 - a*2) : color_rgb((a-128)*2, 255 - (a-128)*2, 0); }

              Color   color_darken(Color c, float darkness_factor); // factor in [0,1], 0=same, 1=black
              Color   color_lighten(Color c, float lightness_factor); // factor in [0,1], 0=same, 1=white
              Color   color_transition(Color a, Color b, float transition_factor); // factor in [0,1], 0=a, 1=b
              Color   color_blend(Color bottom, Color top); // does not assume background color_t


// from settings of linux terminal, dark tango theme
static inline Color color_palette_tango_black()          { return 0xFF2e3436; }
static inline Color color_palette_tango_red()            { return 0xFFcc0000; }
static inline Color color_palette_tango_green()          { return 0xFF4e9a06; }
static inline Color color_palette_tango_yellow()         { return 0xFFc4a000; }
static inline Color color_palette_tango_blue()           { return 0xFF3465a4; }
static inline Color color_palette_tango_magenta()        { return 0xFF75507b; }
static inline Color color_palette_tango_cyan()           { return 0xFF06989a; }
static inline Color color_palette_tango_white()          { return 0xFFd3d7cf; }
static inline Color color_palette_tango_dark_gray()      { return 0xFF555753; }
static inline Color color_palette_tango_bright_red()     { return 0xFFef2929; }
static inline Color color_palette_tango_bright_green()   { return 0xFF8ae234; }
static inline Color color_palette_tango_bright_yellow()  { return 0xFFfce94f; }
static inline Color color_palette_tango_bright_blue()    { return 0xFF729fcf; }
static inline Color color_palette_tango_bright_magenta() { return 0xFFad7fa8; }
static inline Color color_palette_tango_bright_cyan()    { return 0xFF34e2e2; }
static inline Color color_palette_tango_bright_white()   { return 0xFFeeeeec; }

static inline Color color_palette_nextstep_bg() { return 0xFF555577; }
static inline Color color_palette_nextstep_win_face() { return 0xFFaaaaaa; }
static inline Color color_palette_nextstep_win_highlight() { return 0xFFffffff; }
static inline Color color_palette_nextstep_win_shadow() { return 0xFF555555; }
static inline Color color_palette_nextstep_gradient_hi() { return 0xFFaaaabb; }
static inline Color color_palette_nextstep_gradient_low() { return 0xFF555566; }

