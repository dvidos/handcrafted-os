#pragma once
#include <stdint.h>


typedef uint32_t color_t; // first byte is opacity, 0xFF=solid, 0x00=transparect
typedef uint32_t Color; // first byte is opacity, 0xFF=solid, 0x00=transparect


static inline uint8_t color_a(color_t c) { return (c >> 24); }
static inline uint8_t color_r(color_t c) { return (c >> 16); }
static inline uint8_t color_g(color_t c) { return (c >>  8); }
static inline uint8_t color_b(color_t c) { return (c >>  0); }
static inline color_t color_argb(uint8_t alpha, uint8_t red, uint8_t green, uint8_t blue) { return (((uint32_t)alpha) << 24) | (((uint32_t)red) << 16) | (((uint32_t)green) << 8) | (((uint32_t)blue) << 0); }
static inline color_t color_rgb(uint8_t red, uint8_t green, uint8_t blue) { return color_argb(0xFF, red, green, blue); }
static inline color_t color_with_alpha(uint8_t alpha, color_t clr) { return (((uint32_t)alpha) << 24) | (clr & 0xFFFFFF); }
static inline color_t color_with_alpha_factor(float alpha_factor, color_t clr) { return (((uint32_t)(alpha_factor * 0xFF)) << 24) | (clr & 0xFFFFFF); }
static inline color_t color_black() { return 0xFF000000; }
static inline color_t color_gray_of(uint8_t value) { return color_argb(0xFF, value, value, value); }
static inline color_t color_gray_fct(float factor) { return color_argb(0xFF, (uint8_t)(factor * 0xFF), (uint8_t)(factor * 0xFF), (uint8_t)(factor * 0xFF)); }
static inline color_t color_white() { return 0xFFFFFFFF; }
static inline color_t color_transparent() { return 0x00000000; }
static inline uint8_t color_blend_channel(uint8_t bottom, uint8_t top, uint8_t alpha) { return (((uint32_t)bottom * (255 - alpha)) + ((uint32_t)top * (alpha))) / 255; }
static inline color_t color_alpha_to_heatmap(uint8_t a) { return (a < 128) ? color_rgb(0, a*2, 255 - a*2) : color_rgb((a-128)*2, 255 - (a-128)*2, 0); }

// from settings of linux terminal, dark tango theme
static inline color_t color_tango_black()          { return 0xFF2e3436; }
static inline color_t color_tango_red()            { return 0xFFcc0000; }
static inline color_t color_tango_green()          { return 0xFF4e9a06; }
static inline color_t color_tango_yellow()         { return 0xFFc4a000; }
static inline color_t color_tango_blue()           { return 0xFF3465a4; }
static inline color_t color_tango_magenta()        { return 0xFF75507b; }
static inline color_t color_tango_cyan()           { return 0xFF06989a; }
static inline color_t color_tango_white()          { return 0xFFd3d7cf; }
static inline color_t color_tango_dark_gray()      { return 0xFF555753; }
static inline color_t color_tango_bright_red()     { return 0xFFef2929; }
static inline color_t color_tango_bright_green()   { return 0xFF8ae234; }
static inline color_t color_tango_bright_yellow()  { return 0xFFfce94f; }
static inline color_t color_tango_bright_blue()    { return 0xFF729fcf; }
static inline color_t color_tango_bright_magenta() { return 0xFFad7fa8; }
static inline color_t color_tango_bright_cyan()    { return 0xFF34e2e2; }
static inline color_t color_tango_bright_white()   { return 0xFFeeeeec; }

static inline color_t color_nextstep_bg() { return 0xFF555577; }
static inline color_t color_nextstep_win_face() { return 0xFFaaaaaa; }
static inline color_t color_nextstep_win_highlight() { return 0xFFffffff; }
static inline color_t color_nextstep_win_shadow() { return 0xFF555555; }
static inline color_t color_nextstep_gradient_hi() { return 0xFFaaaabb; }
static inline color_t color_nextstep_gradient_low() { return 0xFF555566; }

color_t color_darken(color_t c, float darkness_factor); // factor in [0,1], 0=same, 1=black
color_t color_lighten(color_t c, float lightness_factor); // factor in [0,1], 0=same, 1=white
color_t color_transition(color_t a, color_t b, float transition_pos); // pos in [0,1]
color_t color_blend(color_t bottom, color_t top); // does not assume background color_t
