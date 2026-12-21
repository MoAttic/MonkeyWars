/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. See mwui_skin.h. */
#include "mwui_skin.h"

/* The hybrid metallic skins (the Artist's 9 rect and texel locked cartridge dither spec). Every gradient is a 4x4 Bayer
 * ordered dither on a 2 texel cell between neighbours of the cartridge's tex_006 CLUT ramps, so a wide gradient or a
 * diagonal shows the cartridge's own stepping and never a smooth ramp. The corner is one to one and the edge strips are a
 * multiple of the 8 texel dither period, so the mesh can tile a strip with no stretch and no seam. */

/* tex_006 gunmetal, dark to light, and the dark steel of a bay. */
static const uint32_t k_gun[10] = {0x080000u, 0x101010u, 0x181818u, 0x202020u, 0x292929u,
                                   0x313131u, 0x393931u, 0x414141u, 0x524A4Au, 0x626262u};
static const uint32_t k_bay[5] = {0x0C1014u, 0x12181Eu, 0x182028u, 0x202A34u, 0x2A3642u};

#define AMBER_INNER 0xDA9822u /* the inner hair trim of a frame and the inset of a socket */
#define AMBER_OUTER 0xF8CC58u /* the outer trim of the Trial Catalog sidebar */

/* The console drawer keeps the earlier gradient template. */
enum { SIDE = 14, LIP = 15 };
#define CON_HIGHLIGHT 0x6E7278u
#define CON_SHADOW 0x1B1D20u
#define CON_EDGE_OUT 0x5C6066u
#define CON_EDGE_MID 0x3B3E43u
#define CON_EDGE_IN 0x27292Du
#define CON_NOTCH 0xC8A24Au
#define CON_HAIR 0xD4A13Bu
#define CON_GLASS 0x0B0C10u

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

static int imin(int a, int b)
{
    return a < b ? a : b;
}

/* The 4x4 Bayer matrix, and the threshold of a texel in 1024ths: the dither cell is 2 texels, 1 px at 540 lines and 2 px at
 * 1080. */
static unsigned bayer(int x, int y)
{
    static const unsigned char k[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return (unsigned)k[(y / 2) & 3][(x / 2) & 3] * 64u + 32u;
}

/* The ramp entry at t (0 to 1024 along the whole ramp) chosen between its two neighbours by the Bayer threshold. */
static uint32_t ramp_at(const uint32_t *ramp, int count, unsigned t, int x, int y)
{
    if (t >= 1024u)
        return ramp[count - 1];
    const unsigned scaled = t * (unsigned)(count - 1);
    const int index = (int)(scaled / 1024u);
    return (scaled % 1024u) > bayer(x, y) ? ramp[index + 1] : ramp[index];
}

/* Where an edge's depth sits along its ramp. */
static unsigned along(int depth, int span)
{
    if (span <= 0 || depth <= 0)
        return 0;
    return depth >= span ? 1024u : (unsigned)depth * 1024u / (unsigned)span;
}

/* The frame template: a menu panel (16 texels), the loadout bay's inset frame (14) and the keycap socket (10). */
typedef struct {
    int edge;
    int recessed;  /* the socket: dark top and left, light bottom and right, no rivet and no chamfer */
    int rivet;     /* 1 for the riveted corner */
    uint32_t bay;  /* the glass of the middle */
    unsigned bay_a;
} FrameStyle;

static const uint32_t k_edge_ramp[7] = {0x524A4Au, 0x414141u, 0x393931u, 0x313131u, 0x292929u, 0x202020u, 0x181818u};
static const uint32_t k_socket_ramp[4] = {0x313131u, 0x292929u, 0x202020u, 0x181818u};

static Texel frame_texel(const FrameStyle *s, int x, int y, int w, int h)
{
    const int E = s->edge;
    const int dl = x, dr = w - 1 - x, dt = y, db = h - 1 - y;
    const int cx = imin(dl, dr), cy = imin(dt, db);
    const int m = imin(cx, cy);
    const int corner = cx < E && cy < E;
    if (!s->recessed && corner && cx + cy < 3)
        return (Texel){0, 0, 0, 0}; /* the corner's outer miter cut */
    if (m >= E)
        return solid(s->bay, s->bay_a);
    if (m < (s->recessed ? 1 : 2)) {
        const int light = (dt == m || dl == m) != (s->recessed != 0);
        return solid(light ? k_gun[9] : k_gun[1], 255);
    }
    if (m == E - 1)
        return solid(AMBER_INNER, 255); /* the hair trim between the frame and the bay */
    Texel t;
    if (corner && !s->recessed) {
        static const uint32_t k_corner[3] = {0x524A4Au, 0x414141u, 0x393931u};
        t = solid(ramp_at(k_corner, 3, along(cx + cy, 2 * E), x, y), 255);
        if ((cx == 7 || cx == 8) && (cy == 7 || cy == 8) && s->rivet)
            t = solid(cx == 7 && cy == 7 ? k_gun[9] : k_gun[1], 255); /* a 2 texel rivet with its highlight */
        if ((cx == E - 3 && cy >= E - 3) || (cy == E - 3 && cx >= E - 3))
            t = blend(t, AMBER_INNER, 50); /* the corner's inner notch */
        return t;
    }
    if (s->recessed)
        return solid(ramp_at(k_socket_ramp, 4, along(m - 1, E - 3), x, y), 255);
    return solid(ramp_at(k_edge_ramp, 7, along(m - 2, E - 4), x, y), 255);
}

static const FrameStyle k_panel = {16, 0, 1, 0x0C1014u, 232};
static const FrameStyle k_inset = {14, 0, 1, 0x0C1014u, 0}; /* the bay is clear: the backdrop shows through */
static const FrameStyle k_socket = {10, 1, 0, 0x12181Eu, 255};

/* The Trial Catalog sidebar: four 20 texel corners cut on the diagonal, a 3 texel outer trim in F8CC58 that follows the cut
 * and a 20 texel gunmetal bevel behind it. The depth in a corner is measured so it is the edge's own depth at the cell's
 * border, which keeps the trim and the bevel one band across the join. */
static Texel sidebar_texel(int x, int y, int w, int h)
{
    enum { E = 20, TRIM = 3 };
    static const uint32_t k_bevel[8] = {0x626262u, 0x524A4Au, 0x414141u, 0x393931u, 0x313131u, 0x292929u, 0x202020u, 0x181818u};
    const int cx = imin(x, w - 1 - x), cy = imin(y, h - 1 - y);
    const int m = imin(cx, cy);
    if (m >= E)
        return solid(k_bay[1], 240);
    int depth = m;
    if (cx < E && cy < E) {
        depth = cx + cy - (E - 1);
        /* Half coverage on the outside diagonal keeps the cut smooth under linear filtering. */
        if (depth == -1)
            return solid(AMBER_OUTER, 128);
        if (depth < 0)
            return (Texel){0, 0, 0, 0};
    }
    if (depth < TRIM)
        return solid(AMBER_OUTER, 255);
    return solid(ramp_at(k_bevel, 8, along(depth - TRIM, E - TRIM), x, y), 255);
}

/* The shared backdrop: one 8 texel column, top to bottom the dark steel bay from light to dark. */
static Texel backdrop_texel(int x, int y, int h)
{
    static const uint32_t k_down[5] = {0x2A3642u, 0x202A34u, 0x182028u, 0x12181Eu, 0x0C1014u};
    return solid(ramp_at(k_down, 5, along(y, h - 1), x, y), 255);
}

/* The console drawer: side edges and a bottom lip, no top edge, a flat bay. The bay is open to the top of the window. */
static Texel console_edge(int depth, int span)
{
    const unsigned t = span > 1 ? (unsigned)depth * 200u / (unsigned)(span - 1) : 0u; /* 0 to 200 */
    const uint32_t from = t <= 100u ? CON_EDGE_OUT : CON_EDGE_MID, to = t <= 100u ? CON_EDGE_MID : CON_EDGE_IN;
    return blend(solid(from, 255), to, t <= 100u ? t : t - 100u);
}

static Texel console_texel(int x, int y, int w, int h)
{
    const int dl = x, dr = w - 1 - x, db = h - 1 - y;
    const int side = imin(dl, dr);
    const int in_side = side < SIDE, in_lip = db < LIP;
    if (!in_side && !in_lip)
        return solid(CON_GLASS, 235);
    if (dl < 2 || dr < 2 || db < 2) {
        const int light = dl == imin(dl, imin(dr, db));
        return solid(light ? CON_HIGHLIGHT : CON_SHADOW, 255);
    }
    Texel t = (in_side && (!in_lip || side <= db)) ? console_edge(side, SIDE) : console_edge(db, LIP);
    if (in_lip && !in_side && db == LIP - 1)
        t = blend(t, CON_HAIR, 80); /* the hairline atop the lip */
    return t;
}

enum { GLOW_ROWS = 8 };

typedef struct {
    uint32_t fill;    /* 0xAARRGGBB of the body, or 0 to take the theme's rim color */
    unsigned fill_a;  /* alpha of the body */
    unsigned rim_a;   /* alpha of the one texel rim */
    int glow;         /* 1 for the amber glow settling from the top edge, as the cartridge's panel frame has it */
    uint32_t rim;     /* the rim's color, or 0 to take the theme's rim color */
} Look;

/* Indexed by skin, for the plain skins that are not part of the metallic template. A row rests as dark steel in a gunmetal
 * rim and the focused row takes the theme's gold. */
static const Look k_look[MWUI_SKIN_COUNT] = {
    [MWUI_SKIN_BUTTON] = {0x0012181Eu, 0xB0, 0xFF, 0, 0x00313131u},
    [MWUI_SKIN_BUTTON_FOCUS] = {0x00202A34u, 0xD0, 0xFF, 0, 0},
    [MWUI_SKIN_SLIDER_TRACK] = {0x000C1014u, 0xE0, 0xFF, 0, 0x00292929u},
    [MWUI_SKIN_SLIDER_FILL] = {0, 0xE0, 0xE0, 0, 0},
    [MWUI_SKIN_SCROLL_TRACK] = {0x000C1014u, 0xC0, 0xFF, 0, 0x00292929u},
    [MWUI_SKIN_TAB] = {0x00182028u, 0xE0, 0xFF, 0, 0x00DA9822u},
};

static unsigned channel(uint32_t argb, int shift)
{
    return (argb >> shift) & 0xFFu;
}

static Texel plain_texel(const MwuiTheme *theme, MwuiSkin skin, int x, int y, int w, int h)
{
    const Look *look = &k_look[skin];
    const uint32_t theme_rim = theme->color[MWUI_COLOR_RIM];
    const uint32_t rim = look->rim ? look->rim : theme_rim;
    const uint32_t body = look->fill ? look->fill : theme_rim;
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
    if (skin == MWUI_SKIN_TAB) {
        /* The tab selector's chevrons: a "<" in the left cap and a ">" in the right, in the rim color, two texels thick. */
        const int side = x < w / 2 ? x : w - 1 - x;
        const int dy = y > 14 ? y - 14 : 14 - y;
        const int arm = (side - 2) * 2;
        if (side >= 2 && side <= 6 && y >= 4 && (dy == arm || dy == arm + 1))
            t = (Texel){channel(rim, 16), channel(rim, 8), channel(rim, 0), 255};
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
            switch (skin) {
            case MWUI_SKIN_PANEL:
                t = frame_texel(&k_panel, x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_FRAME_INSET:
                t = frame_texel(&k_inset, x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_SOCKET:
                t = frame_texel(&k_socket, x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_SIDEBAR:
                t = sidebar_texel(x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_BACKDROP:
                t = backdrop_texel(x, y, spec->height);
                break;
            case MWUI_SKIN_SCANLINES:
                t = y % 4 < 2 ? solid(0x000000u, 8) : (Texel){0, 0, 0, 0}; /* about 8 luma darker than white */
                break;
            case MWUI_SKIN_CONSOLE:
                t = console_texel(x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_CONSOLE_GRIP:
                t = solid(CON_NOTCH, 153); /* the grip bar, 60 percent */
                break;
            default:
                t = plain_texel(theme, skin, x, y, spec->width, spec->height);
                break;
            }
            uint8_t *out = rgba + ((size_t)y * (size_t)spec->width + (size_t)x) * 4u;
            out[0] = (uint8_t)t.r;
            out[1] = (uint8_t)t.g;
            out[2] = (uint8_t)t.b;
            out[3] = (uint8_t)t.a;
        }
    }
    return bytes;
}
