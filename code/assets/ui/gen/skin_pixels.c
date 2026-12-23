/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. See skin_pixels.h. */
#include "skin_pixels.h"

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
    if (m == E - 1 || (!s->recessed && m == E - 2))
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

/* Translucent dark-to-amber CRT scanline glass panel with a soft right/bottom drop shadow, matching v1.0.40. */
static Texel panel_texel(int x, int y, int w, int h)
{
    enum { SHADOW = 5, OFFSET = 4, PANEL_BAND = 3, PANEL_RIM = 2, PANEL_TOP_LIT = 8, PANEL_FOOT = 3, PANEL_SIDE = 3 };
    const int in_glass = x < w - SHADOW && y < h - SHADOW;
    if (!in_glass) {
        if (x < OFFSET || y < OFFSET)
            return (Texel){0, 0, 0, 0};
        const int dx = x >= w - SHADOW ? x - (w - SHADOW) : 0;
        const int dy = y >= h - SHADOW ? y - (h - SHADOW) : 0;
        const int dist = dx > dy ? dx : dy;
        const unsigned a = dist < SHADOW ? (unsigned)(SHADOW - dist) * 105u / (unsigned)SHADOW : 0u;
        return (Texel){0, 0, 0, a};
    }
    /* CRT scanline bands of PANEL_BAND texels each: a dark warm charcoal band and a translucent amber glow band. A band
     * is several texels tall so it stays a crisp stripe under linear filtering at any window size, and the pitch of two
     * bands divides the 48 texel centre cell that the skin tiles, so the stripes run unbroken down a tall panel. */
    const int glow = (y / PANEL_BAND) % 2;
    Texel t = glow ? (Texel){58, 38, 6, 162} : (Texel){16, 11, 2, 168};
    const int glass_h = h - SHADOW;
    const int glass_w = w - SHADOW;
    if (y < PANEL_RIM) /* the bright amber rim along the top edge */
        return (Texel){226, 150, 26, 255};
    if (y == PANEL_RIM) /* and its falloff into the glass */
        return (Texel){132, 86, 14, 224};
    unsigned shade = 100;
    if (y < PANEL_TOP_LIT)
        shade = 100u + (unsigned)(PANEL_TOP_LIT - y) * 4u; /* a lit lip under the rim */
    else if (y >= glass_h - PANEL_FOOT)
        shade = 62; /* the dark foot of the glass */
    if (x < PANEL_SIDE || x >= glass_w - PANEL_SIDE)
        shade = shade * 72u / 100u; /* the darker vertical edges */
    t.r = t.r * shade / 100u > 255u ? 255u : t.r * shade / 100u;
    t.g = t.g * shade / 100u > 255u ? 255u : t.g * shade / 100u;
    t.b = t.b * shade / 100u > 255u ? 255u : t.b * shade / 100u;
    return t;
}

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

/* The bar template of a button, a focus bar, a tab, a slider and a scroll track: a 2 texel bevel of the cartridge gunmetal
 * (light on the top and left, dark on the bottom and right, swapped for a recessed track), an optional gold trim texel
 * just inside the bevel and a body that runs down a Bayer dithered ramp with a brushed streak, so no skin has a flat one
 * texel rim. The corner texel is clear so the bar reads as cut. */
typedef struct {
    const uint32_t *ramp;
    int count;
    unsigned alpha;    /* alpha of the body */
    int recessed;      /* a track: dark top and left, light bottom and right */
    unsigned trim_pct; /* opacity of the gold trim texel, 0 for none */
    uint32_t trim;
} BarStyle;

static const uint32_t k_ramp_track[3] = {0x0C1014u, 0x12181Eu, 0x182028u};

/* Indexed by skin, for the bar skins. */
static const BarStyle k_bar[MWUI_SKIN_COUNT] = {
    [MWUI_SKIN_SCROLL_TRACK] = {k_ramp_track, 3, 0xE8, 1, 0, 0},
};

/* Resting rows draw no box over the scanline glass. */
static Texel clear_texel(void)
{
    return (Texel){0, 0, 0, 0};
}

/* Soft translucent warm gold glow bar under the focused row, feathered smoothly with no hard border. */
static Texel focus_glow_texel(int x, int y, int w, int h, unsigned peak_alpha)
{
    const float fx = (float)imin(x, w - 1 - x) / (float)(w > 2 ? (w - 1) / 3 : 1);
    const float fy = (float)imin(y, h - 1 - y) / (float)(h > 2 ? (h - 1) / 2 : 1);
    const float tx = fx >= 1.0f ? 1.0f : fx;
    const float ty = fy >= 1.0f ? 1.0f : fy;
    const float sx = tx * tx * (3.0f - 2.0f * tx);
    const float sy = ty * ty * (3.0f - 2.0f * ty);
    const unsigned a = (unsigned)((float)peak_alpha * sx * sy + 0.5f);
    return (Texel){224, 160, 42, a};
}

/* Thin amber-outlined slider track with a dark translucent interior. */
static Texel slider_track_texel(int x, int y, int w, int h)
{
    if (x == 0 || y == 0 || x == w - 1 || y == h - 1)
        return solid(AMBER_INNER, 230);
    return (Texel){16, 10, 3, 150};
}

/* Smooth translucent amber fill that keeps a 1-texel clear margin inside the slider track border. */
static Texel slider_fill_texel(int x, int y, int w, int h)
{
    if (x == 0 || y == 0 || x == w - 1 || y == h - 1)
        return (Texel){0, 0, 0, 0};
    const unsigned t = h > 3 ? (unsigned)(y - 1) * 255u / (unsigned)(h - 3) : 0u;
    const unsigned r = (216u * (255u - t) + 143u * t) / 255u;
    const unsigned g = (152u * (255u - t) + 90u * t) / 255u;
    const unsigned b = (40u * (255u - t) + 16u * t) / 255u;
    return (Texel){r, g, b, 192};
}

/* The tab selector: transparent body, filled amber left/right chevrons and a subtle bottom hairline. */
static Texel tab_texel(int x, int y, int w, int h)
{
    const int mid_y = (h - 2) / 2;
    const int dy = y > mid_y ? y - mid_y : mid_y - y;
    const int from_left = x - 2;
    const int from_right = (w - 3) - x;
    if (from_left >= 0 && from_left <= 4 && dy <= from_left)
        return solid(0xFFD040u, 255);
    if (from_right >= 0 && from_right <= 4 && dy <= from_right)
        return solid(0xFFD040u, 255);
    if (y == h - 1)
        return solid(AMBER_INNER, 130);
    return (Texel){0, 0, 0, 0};
}

/* The brushed streak of a row: a fixed pseudo random shift of the ramp position, the same across the whole row. */
static unsigned streak(int y)
{
    return ((unsigned)y * 53u) % 5u * 40u;
}

static Texel bar_texel(const BarStyle *s, int x, int y, int w, int h)
{
    const int dl = x, dr = w - 1 - x, dt = y, db = h - 1 - y;
    const int cx = imin(dl, dr), cy = imin(dt, db);
    const int m = imin(cx, cy);
    if (cx == 0 && cy == 0)
        return (Texel){0, 0, 0, 0};
    if (m < 2) {
        const int light = (dt == m || dl == m) != (s->recessed != 0);
        return solid(light ? k_gun[9] : k_gun[1], 255);
    }
    unsigned t = along(y, h - 1) + streak(y);
    if (t > 1024u)
        t = 1024u;
    Texel body = solid(ramp_at(s->ramp, s->count, t, x, y), s->alpha);
    if (m == 2 && s->trim_pct)
        body = blend(body, s->trim, s->trim_pct);
    return body;
}

size_t skin_pixels(const MwuiTheme *theme, MwuiSkin skin, uint8_t *rgba, size_t capacity)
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
                t = panel_texel(x, y, spec->width, spec->height);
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
            case MWUI_SKIN_TAB:
                t = tab_texel(x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_BUTTON:
                t = clear_texel();
                break;
            case MWUI_SKIN_BUTTON_FOCUS:
                t = focus_glow_texel(x, y, spec->width, spec->height, 36);
                break;
            case MWUI_SKIN_FOCUS_BAR:
                t = focus_glow_texel(x, y, spec->width, spec->height, 64);
                break;
            case MWUI_SKIN_SLIDER_TRACK:
                t = slider_track_texel(x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_SLIDER_FILL:
                t = slider_fill_texel(x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_SCROLL_TRACK:
                t = bar_texel(&k_bar[skin], x, y, spec->width, spec->height);
                break;
            case MWUI_SKIN_PAUSE_BACKING:
                /* The archive's backing gradient: black, alpha 0x72 on the top texel and 0x94 on the bottom one. */
                t = solid(0x000000u, y == 0 ? 0x72 : 0x94);
                break;
            default:
                return 0; /* a skin this renderer has no look for is refused, never drawn blank */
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
