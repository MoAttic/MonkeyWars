/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. See mwui_skin.h. */
#include "mwui_skin.h"

enum { GLOW_ROWS = 8 };

typedef struct {
    uint32_t fill;    /* 0xAARRGGBB of the body, or 0 to take the theme's rim color */
    unsigned fill_a;  /* alpha of the body */
    unsigned rim_a;   /* alpha of the one texel rim in the theme's rim color */
    int glow;         /* 1 for the amber glow settling from the top edge, as the cartridge's panel frame has it */
} Look;

/* Indexed by skin. A dark body keeps the words readable over the rock behind it. */
static const Look k_look[MWUI_SKIN_COUNT] = {
    [MWUI_SKIN_PANEL] = {0x00100C08u, 0xC8, 0xB0, 1},
    [MWUI_SKIN_BUTTON] = {0x00100C08u, 0x60, 0x60, 0},
    [MWUI_SKIN_BUTTON_FOCUS] = {0, 0x70, 0xFF, 0},
    [MWUI_SKIN_SLIDER_TRACK] = {0x00100C08u, 0xA0, 0x80, 0},
    [MWUI_SKIN_SLIDER_FILL] = {0, 0xC0, 0xC0, 0},
    [MWUI_SKIN_SCROLL_TRACK] = {0x00100C08u, 0x80, 0x60, 0},
    [MWUI_SKIN_TAB] = {0x00100C08u, 0xC8, 0xB0, 1},
};

static unsigned channel(uint32_t argb, int shift)
{
    return (argb >> shift) & 0xFFu;
}

size_t mwui_skin_pixels(const MwuiTheme *theme, MwuiSkin skin, uint8_t *rgba, size_t capacity)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    if (!spec || !rgba || spec->width <= 0 || spec->height <= 0)
        return 0;
    const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
    if (capacity < bytes)
        return 0;
    const Look *look = &k_look[skin];
    const uint32_t rim = theme->color[MWUI_COLOR_RIM];
    const uint32_t body = look->fill ? look->fill : rim;
    for (int y = 0; y < spec->height; y++) {
        for (int x = 0; x < spec->width; x++) {
            const int edge = x == 0 || y == 0 || x == spec->width - 1 || y == spec->height - 1;
            unsigned r = channel(edge ? rim : body, 16), g = channel(edge ? rim : body, 8), b = channel(edge ? rim : body, 0);
            unsigned a = edge ? look->rim_a : look->fill_a;
            if (!edge && look->glow && y < GLOW_ROWS) {
                /* A fifth of the rim color at the top edge, fading to none at the glow's end. */
                const unsigned k = (unsigned)(GLOW_ROWS - y) * 20u / GLOW_ROWS; /* percent */
                r = (r * (100u - k) + channel(rim, 16) * k) / 100u;
                g = (g * (100u - k) + channel(rim, 8) * k) / 100u;
                b = (b * (100u - k) + channel(rim, 0) * k) / 100u;
            }
            uint8_t *out = rgba + ((size_t)y * (size_t)spec->width + (size_t)x) * 4u;
            out[0] = (uint8_t)r;
            out[1] = (uint8_t)g;
            out[2] = (uint8_t)b;
            out[3] = (uint8_t)a;
        }
    }
    return bytes;
}
