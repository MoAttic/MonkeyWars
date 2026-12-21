/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. See mwui_skin.h. */
#include "mwui_skin.h"

/* The metallic frame template (the Artist spec, MonkeyWars 1.1). One frame for every menu screen and the console drawer.
 * Texels are laid for 1080 lines: a corner and an edge are 18 texels, which the theme's texel scale makes 12 px at 720
 * lines. No rib is drawn anywhere, so a stretched edge shows only a smooth gradient. */
enum { EDGE = 18, BEVEL = 2, RIVET_AT = 8, CHAMFER = 3, SIDE = 14, LIP = 15 };

#define GUN_HIGHLIGHT 0x6E7278u /* the bevel's top and left */
#define GUN_SHADOW 0x1B1D20u    /* the bevel's bottom and right */
#define GUN_CORNER 0x4A4D52u    /* the chamfered brushed gunmetal of a corner */
#define GUN_EDGE_OUT 0x5C6066u  /* an edge's gradient from its outer texel */
#define GUN_EDGE_MID 0x3B3E43u  /* through its middle */
#define GUN_EDGE_IN 0x27292Du   /* to its inner texel */
#define AMBER_NOTCH 0xC8A24Au   /* the corner's inner notch, 50 percent */
#define AMBER_HAIR 0xD4A13Bu    /* the hairline between frame and bay, 80 percent */
#define RIVET 0x23262Au
#define GLASS_MENU 0x0E1015u    /* the recessed glass of a menu, 90 percent */
#define GLASS_CONSOLE 0x0B0C10u /* the recessed glass of the console, 92 percent */

typedef struct {
    unsigned r, g, b, a;
} Texel;

static Texel solid(uint32_t rgb, unsigned a)
{
    return (Texel){(rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu, a};
}

/* rgb over a texel at percent opacity. */
static Texel blend(Texel under, uint32_t rgb, unsigned percent)
{
    const Texel over = solid(rgb, 255);
    return (Texel){(under.r * (100u - percent) + over.r * percent) / 100u, (under.g * (100u - percent) + over.g * percent) / 100u,
                   (under.b * (100u - percent) + over.b * percent) / 100u, under.a};
}

/* The edge gradient at depth 0 (outer texel) to span - 1 (inner texel): out, mid, in with a straight line between. */
static Texel edge_gradient(int depth, int span)
{
    const unsigned t = span > 1 ? (unsigned)depth * 200u / (unsigned)(span - 1) : 0u; /* 0 to 200 */
    const uint32_t from = t <= 100u ? GUN_EDGE_OUT : GUN_EDGE_MID, to = t <= 100u ? GUN_EDGE_MID : GUN_EDGE_IN;
    const unsigned k = t <= 100u ? t : t - 100u;
    return blend(solid(from, 255), to, k);
}

static int imin(int a, int b)
{
    return a < b ? a : b;
}

/* The two texel outer bevel: the nearest outer edge decides, top and left light, right and bottom dark. A tie falls to the
 * first of top, left, bottom and right, which draws the miter of a corner along its diagonal. */
static int bevel(int dt, int dl, int db, int dr, Texel *out)
{
    const int m = imin(imin(dt, dl), imin(db, dr));
    if (m >= BEVEL)
        return 0;
    const int light = dt == m || dl == m;
    *out = solid(light ? GUN_HIGHLIGHT : GUN_SHADOW, 255);
    return 1;
}

/* The glass of a menu panel: a dark body with a 2 texel scanline every other pair of rows. */
static Texel glass(int y, uint32_t rgb, unsigned alpha, int scanlines)
{
    Texel t = solid(rgb, alpha);
    if (scanlines && (y / 2) % 2 == 1) {
        t.r = t.r * 82u / 100u;
        t.g = t.g * 82u / 100u;
        t.b = t.b * 82u / 100u;
    }
    return t;
}

static Texel frame_texel(int x, int y, int w, int h)
{
    const int dl = x, dr = w - 1 - x, dt = y, db = h - 1 - y;
    const int cx = imin(dl, dr), cy = imin(dt, db);
    const int m = imin(cx, cy);
    const int corner = cx < EDGE && cy < EDGE;
    Texel t;
    if (corner && cx + cy < CHAMFER)
        return (Texel){0, 0, 0, 0}; /* the corner's outer chamfer */
    if (m >= EDGE)
        return glass(y, GLASS_MENU, 230, 1);
    if (bevel(dt, dl, db, dr, &t))
        return t;
    if (corner) {
        t = solid(GUN_CORNER, 255);
        if ((cx == EDGE - 2 && cy >= EDGE - 2) || (cy == EDGE - 2 && cx >= EDGE - 2))
            t = blend(t, AMBER_NOTCH, 50);
        if ((cx == RIVET_AT || cx == RIVET_AT + 1) && (cy == RIVET_AT || cy == RIVET_AT + 1))
            t = solid(RIVET, 255);
    } else {
        t = edge_gradient(m, EDGE);
    }
    if (m == EDGE - 1)
        t = blend(t, AMBER_HAIR, 80); /* the hairline between the frame and the bay */
    return t;
}

/* The console drawer: side edges and a bottom lip, no top edge, a flat bay. The bay is open to the top of the window. */
static Texel console_texel(int x, int y, int w, int h)
{
    const int dl = x, dr = w - 1 - x, db = h - 1 - y;
    const int side = imin(dl, dr);
    const int in_side = side < SIDE, in_lip = db < LIP;
    Texel t;
    if (!in_side && !in_lip)
        return solid(GLASS_CONSOLE, 235);
    if (bevel(1 << 20, dl, db, dr, &t))
        return t;
    /* Where a side meets the lip the nearer outer edge wins, which cuts the join along its diagonal. */
    if (in_side && (!in_lip || side <= db))
        t = edge_gradient(side, SIDE);
    else
        t = edge_gradient(db, LIP);
    if (in_lip && !in_side && db == LIP - 1)
        t = blend(t, AMBER_HAIR, 80); /* the hairline atop the lip */
    return t;
}

typedef struct {
    uint32_t fill;    /* 0xAARRGGBB of the body, or 0 to take the theme's rim color */
    unsigned fill_a;  /* alpha of the body */
    unsigned rim_a;   /* alpha of the one texel rim in the theme's rim color */
    int glow;         /* 1 for the amber glow settling from the top edge, as the cartridge's panel frame has it */
} Look;

enum { GLOW_ROWS = 8 };

/* Indexed by skin, for the plain skins that are not part of the metallic template. */
static const Look k_look[MWUI_SKIN_COUNT] = {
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

static Texel plain_texel(const MwuiTheme *theme, MwuiSkin skin, int x, int y, int w, int h)
{
    const Look *look = &k_look[skin];
    const uint32_t rim = theme->color[MWUI_COLOR_RIM];
    const uint32_t body = look->fill ? look->fill : rim;
    const int edge = x == 0 || y == 0 || x == w - 1 || y == h - 1;
    Texel t = {channel(edge ? rim : body, 16), channel(edge ? rim : body, 8), channel(edge ? rim : body, 0),
               edge ? look->rim_a : look->fill_a};
    if (!edge && look->glow && y < GLOW_ROWS) {
        /* A fifth of the rim color at the top edge, fading to none at the glow's end. */
        const unsigned k = (unsigned)(GLOW_ROWS - y) * 20u / GLOW_ROWS; /* percent */
        t.r = (t.r * (100u - k) + channel(rim, 16) * k) / 100u;
        t.g = (t.g * (100u - k) + channel(rim, 8) * k) / 100u;
        t.b = (t.b * (100u - k) + channel(rim, 0) * k) / 100u;
    }
    return t;
}

size_t mwui_skin_pixels(const MwuiTheme *theme, MwuiSkin skin, uint8_t *rgba, size_t capacity)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    if (!spec || !rgba || spec->width <= 0 || spec->height <= 0)
        return 0;
    const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
    if (capacity < bytes)
        return 0;
    for (int y = 0; y < spec->height; y++) {
        for (int x = 0; x < spec->width; x++) {
            Texel t;
            if (skin == MWUI_SKIN_PANEL)
                t = frame_texel(x, y, spec->width, spec->height);
            else if (skin == MWUI_SKIN_CONSOLE)
                t = console_texel(x, y, spec->width, spec->height);
            else if (skin == MWUI_SKIN_CONSOLE_GRIP)
                t = solid(AMBER_NOTCH, 153); /* the grip bar, 60 percent */
            else
                t = plain_texel(theme, skin, x, y, spec->width, spec->height);
            uint8_t *out = rgba + ((size_t)y * (size_t)spec->width + (size_t)x) * 4u;
            out[0] = (uint8_t)t.r;
            out[1] = (uint8_t)t.g;
            out[2] = (uint8_t)t.b;
            out[3] = (uint8_t)t.a;
        }
    }
    return bytes;
}
