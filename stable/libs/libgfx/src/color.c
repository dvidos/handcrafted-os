#include "../include/color.h"


Color color_darken(Color c, float darkness_factor) {
    return color_rgb(
        (uint8_t)(color_r(c) * (1 - darkness_factor)),
        (uint8_t)(color_g(c) * (1 - darkness_factor)),
        (uint8_t)(color_b(c) * (1 - darkness_factor))
    );
}

Color color_lighten(Color c, float lightness_factor) {
    return color_transition(c, color_white(), lightness_factor);
}

Color color_transition(Color a, Color b, float transition_factor) {
    int diff_a = (int)color_a(b) - (int)color_a(a);
    int diff_r = (int)color_r(b) - (int)color_r(a);
    int diff_g = (int)color_g(b) - (int)color_g(a);
    int diff_b = (int)color_b(b) - (int)color_b(a);

    return color_argb(
        (uint8_t)((int)color_a(a) + diff_a * transition_factor),
        (uint8_t)((int)color_r(a) + diff_r * transition_factor),
        (uint8_t)((int)color_g(a) + diff_g * transition_factor),
        (uint8_t)((int)color_b(a) + diff_b * transition_factor)
    );
}

Color color_blend(Color bottom, Color top) {
    // Porter-Duff "over" algorithm:
    // R.a = B.a + A.a * (1 - B.a)
    // R.rgb = (B.rgb * B.a + A.rgb * A.a * (1 - B.a)) / R.a

    // there's an opportunity to speed up, using precalculated lookup (64k of uint8s)
    // see https://github.com/dvidos/handcrafted-os/blob/da8b29e7f6199326f038f655dea99544e089e25a/nursery/graphics/try2/src/kernel/graphics/color.c#L15-L18

    uint32_t top_a = color_a(top);
    if      (top_a == 0xFF) return top;
    else if (top_a == 0x00) return bottom;

    uint32_t top_a_inv = 255 - top_a;
    uint32_t top_r = color_r(top);
    uint32_t top_g = color_g(top);
    uint32_t top_b = color_b(top);

    uint32_t bottom_a = color_a(bottom);
    uint32_t bottom_r = color_r(bottom);
    uint32_t bottom_g = color_g(bottom);
    uint32_t bottom_b = color_b(bottom);

    // result
    uint32_t result_a = top_a + (bottom_a * top_a_inv) / 255;
    uint32_t result_r = 0;
    uint32_t result_g = 0;
    uint32_t result_b = 0;

    if (result_a > 0) {       
        result_r = (top_r * top_a + bottom_r * bottom_a * top_a_inv / 255) / result_a;
        result_g = (top_g * top_a + bottom_g * bottom_a * top_a_inv / 255) / result_a;
        result_b = (top_b * top_a + bottom_b * bottom_a * top_a_inv / 255) / result_a;
    }
    
    return color_argb((uint8_t)result_a, (uint8_t)result_r, (uint8_t)result_g, (uint8_t)result_b);
}
