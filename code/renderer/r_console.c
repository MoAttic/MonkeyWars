/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_console.h"
#include "r_font.h"
#include "qcommon/com_curves.h"
#include "qcommon/com_hash.h"
#include "renderer/r_draw.h"
#include "renderer/r_hud.h"
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* The glyph range the console draws: the capitals, digits and punctuation the game's font holds (the console text is in
 * capitals). The space has no glyph. */
enum { GLYPH_FIRST = 0x21, GLYPH_LAST = 0x5f, GLYPH_COUNT = 128 };

static const double k_slide_seconds = 0.18;
/* Colors as 0xRRGGBB with an alpha out of 255, as the bytes the HUD takes. */
#define RGBA(hex, a)                                                                                                   \
    {(uint8_t)(((hex) >> 16u) & 255u), (uint8_t)(((hex) >> 8u) & 255u), (uint8_t)((hex) & 255u), (uint8_t)(a)}
static const uint8_t k_text_color[4] = RGBA(0xE7E6E1u, 255);   /* log lines */
static const uint8_t k_prompt_color[4] = RGBA(0xF7D372u, 255); /* prompt */
static const uint8_t k_white[4] = {255, 255, 255, 255};
static const uint8_t k_hairline_color[4] = RGBA(0xD4A13Bu, 255);
static const uint8_t k_grip_color[4] = RGBA(0xC8A24Au, 153); /* 60 percent */
/* The obsidian fill, 92 percent opaque. */
static const uint8_t k_fill[4] = {0x0B, 0x0C, 0x10, 235};
/* The side edges across their width: a light bevel, the gunmetal gradient, a dark bevel. At 720p each bevel is 2 px. */
enum { EDGE_TEXELS = 14, EDGE_BEVEL = 2 };
static const uint8_t k_edge_bevel_light[3] = {0x6E, 0x72, 0x78};
static const uint8_t k_edge_bevel_dark[3] = {0x1B, 0x1D, 0x20};
static const uint8_t k_edge_gradient[3][3] = {{0x5C, 0x60, 0x66}, {0x3B, 0x3E, 0x43}, {0x27, 0x29, 0x2D}};
/* The lip down its height. */
enum { LIP_ROWS = 16 };
static const uint8_t k_lip_gradient[3][3] = {{0x62, 0x65, 0x6A}, {0x3E, 0x41, 0x46}, {0x1F, 0x21, 0x24}};
/* The reference sizes are at 720p and scale with the target height. */
static const float k_edge_720 = 14.0f, k_lip_720 = 15.0f, k_grip_w_720 = 40.0f, k_grip_h_720 = 3.0f;
static const uint8_t k_divider_color[4] = RGBA(0x9C978Cu, 90); /* muted hint */

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_bool g_open;
static atomic_bool g_visible;
static atomic_int g_columns;
static char *g_text;
static size_t g_text_capacity;

double R_ConsoleSlideSeconds(void) { return k_slide_seconds; }

/* A position held in 0..1. A value that is not a number is closed. */
static float unit_clamp(float value) {
    if (!(value > 0.0f))
        return 0.0f;
    return value > 1.0f ? 1.0f : value;
}

float R_ConsoleEase(float progress) {
    return Com_Smoothstep(unit_clamp(progress));
}

float R_ConsoleStep(float progress, bool open, double dt) {
    const float from = unit_clamp(progress);
    if (!isfinite(dt) || !(dt > 0.0))
        return from;
    /* More than one slide's worth of time finishes the slide, and keeps the quotient in the range of a float. */
    const float moved = dt < k_slide_seconds ? (float)(dt / k_slide_seconds) : 1.0f;
    return unit_clamp(open ? from + moved : from - moved);
}

static bool target_ok(float target_w, float target_h) {
    return isfinite(target_w) && isfinite(target_h) && target_w > 0.0f && target_h > 0.0f;
}

bool R_ConsoleBuildLayout(float target_w, float target_h, float progress, R_ConsoleLayout *out) {
    if (!out || !target_ok(target_w, target_h))
        return false;
    const float panel_h = target_h * (float)R_CONSOLE_HEIGHT_NUM / (float)R_CONSOLE_HEIGHT_DEN;
    const float scale = target_h / 720.0f;
    const float edge = k_edge_720 * scale;
    const float lip = k_lip_720 * scale;
    /* The output rows and the prompt fill what the lip leaves. */
    const float row = (panel_h - lip) / (float)(R_CONSOLE_ROWS + 1);
    const float eased = R_ConsoleEase(progress);
    const float y1 = panel_h - (1.0f - eased) * panel_h;
    const float y0 = y1 - panel_h;
    const float top = y1 - lip;
    float hair = scale < 1.0f ? 1.0f : scale;
    const float grip_w = k_grip_w_720 * scale, grip_h = k_grip_h_720 * scale;
    const float mid = (top + y1) * 0.5f;
    memset(out, 0, sizeof *out);
    out->panel = (R_ConsoleRect){0.0f, y0, target_w, y1};
    out->left = (R_ConsoleRect){0.0f, y0, edge, top};
    out->right = (R_ConsoleRect){target_w - edge, y0, target_w, top};
    out->body = (R_ConsoleRect){edge, y0, target_w - edge, top};
    out->lip = (R_ConsoleRect){0.0f, top, target_w, y1};
    out->hairline = (R_ConsoleRect){0.0f, top, target_w, top + hair};
    out->grip = (R_ConsoleRect){(target_w - grip_w) * 0.5f, mid - grip_h * 0.5f + hair * 0.5f,
                                  (target_w + grip_w) * 0.5f, mid + grip_h * 0.5f + hair * 0.5f};
    out->text = (R_ConsoleRect){edge + row * 0.5f, y0, target_w - edge - row * 0.5f, top};
    out->edge = edge;
    out->lip_height = lip;
    out->row_height = row;
    return true;
}

/* ---- which characters the ROM font can be trusted for
 *
 * The game's font tables send the ASCII punctuation to slots that hold other pictures: the live console drew '/' as '*',
 * '_' as '(R)', ':' as '=', '=' as '#', '(' as ')' and '>' as '"'. The ROM font is therefore read for the digits and the
 * capitals only. Every other character is drawn from the 5 by 7 strokes below, which cannot show a wrong slot. */

bool R_ConsoleGlyphFromRom(unsigned code) {
    return (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z');
}

/* Rows top to bottom, bit 4 the left column, for 0x21 to 0x5f outside the digits and capitals. */
static const struct {
    unsigned char code;
    uint8_t rows[R_CONSOLE_STROKE_ROWS];
} k_strokes[] = {
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},  {'"', {0x0a, 0x0a, 0x0a, 0x00, 0x00, 0x00, 0x00}},
    {'#', {0x0a, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x0a}},  {'$', {0x04, 0x0f, 0x14, 0x0e, 0x05, 0x1e, 0x04}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},  {'&', {0x0c, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0d}},
    {'\'', {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}}, {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},  {'*', {0x00, 0x04, 0x15, 0x0e, 0x15, 0x04, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00}},  {',', {0x00, 0x00, 0x00, 0x00, 0x0c, 0x04, 0x08}},
    {'-', {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}},  {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}},
    {'/', {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}},  {':', {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x0c, 0x00}},
    {';', {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x04, 0x08}},  {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'=', {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00}},  {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'?', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},  {'@', {0x0e, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0e}},
    {'[', {0x0e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0e}},  {'\\', {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}},
    {']', {0x0e, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0e}},  {'^', {0x04, 0x0a, 0x11, 0x00, 0x00, 0x00, 0x00}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f}},
};

const uint8_t *R_ConsoleStrokeRows(unsigned code) {
    for (size_t i = 0; i < sizeof k_strokes / sizeof *k_strokes; ++i)
        if (k_strokes[i].code == code)
            return k_strokes[i].rows;
    return NULL;
}

/* Glyph height and advance as shares of the row: the glyph leaves clear space above and below, and the advance keeps
 * columns apart. */
static const float k_glyph_share = 0.66f;
static const float k_advance_share = 0.66f;
static const float k_pad_share = 0.6f;

/* A thin line across the text area between the last output row and the prompt row. */
R_ConsoleRect R_ConsoleDivider(const R_ConsoleLayout *lay) {
    const float y = lay->text.y0 + (float)R_CONSOLE_ROWS * lay->row_height;
    float thick = lay->row_height * 0.06f;
    if (thick < 1.0f)
        thick = 1.0f;
    const float pad = lay->row_height * k_pad_share;
    return (R_ConsoleRect){lay->text.x0 + pad, y - thick * 0.5f, lay->text.x1 - pad, y + thick * 0.5f};
}

bool R_ConsoleTextMetrics(const R_ConsoleLayout *lay, int cell_w, int cell_h, R_ConsoleText *out) {
    if (!lay || !out || cell_w <= 0 || cell_h <= 0 || !isfinite(lay->row_height) || !(lay->row_height > 0.0f))
        return false;
    const float row = lay->row_height;
    memset(out, 0, sizeof *out);
    out->glyph_h = row * k_glyph_share;
    out->advance = row * k_advance_share;
    out->scale_y = out->glyph_h / (float)cell_h;
    out->scale_x = out->scale_y;
    if ((float)cell_w * out->scale_x > out->advance * 0.9f)
        out->scale_x = out->advance * 0.9f / (float)cell_w;
    out->x0 = lay->text.x0 + row * k_pad_share;
    out->x1 = lay->text.x1 - row * k_pad_share;
    out->y_inset = (row - out->glyph_h) * 0.5f;
    const float fit = out->x1 > out->x0 ? (out->x1 - out->x0) / out->advance : 0.0f;
    out->columns = fit < (float)INT_MAX ? (int)fit : INT_MAX;
    return true;
}

/* ---- the request from the frame loop */

void R_ConsoleSet(bool open, const char *text) {
    atomic_store(&g_open, open);
    if (!text)
        return;
    const size_t need = strlen(text) + 1;
    pthread_mutex_lock(&g_lock);
    if (need > g_text_capacity) {
        char *grown = realloc(g_text, need);
        if (grown) {
            g_text = grown;
            g_text_capacity = need;
        }
    }
    if (need <= g_text_capacity)
        memcpy(g_text, text, need);
    pthread_mutex_unlock(&g_lock);
}

bool R_ConsoleWanted(void) { return atomic_load(&g_open) || atomic_load(&g_visible); }

int R_ConsoleColumns(void) { return atomic_load(&g_columns); }

/* The digits and capitals the font cache lacks under language, in out. The game draws a glyph into the cache the first
 * time it shows it, so a page that opens before the game drew any text has none: the caller has the game draw these once
 * at no opacity. */
size_t R_FontMissingGlyphs(int language, char *out, size_t cap) {
    size_t n = 0;
    if (!out || cap == 0)
        return 0;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST && n + 1 < cap; ++code)
        if (R_ConsoleGlyphFromRom(code) && !R_FontLookup(language, code, NULL))
            out[n++] = (char)code;
    out[n] = '\0';
    return n;
}

size_t R_ConsoleMissingGlyphs(int language, char *out, size_t cap) {
    R_FontLanguageSet(language);
    if (!R_ConsoleWanted())
        return 0;
    return R_FontMissingGlyphs(language, out, cap);
}

/* ---- the drawn console */

struct R_Console {
    uint64_t epoch;
    bool have_epoch;
    R_TextureHandle rail[2], lip;
    bool built;
    int glyph_language;
    R_TextureHandle glyph[GLYPH_COUNT];
    bool glyph_built[GLYPH_COUNT];
    uint64_t glyph_print[GLYPH_COUNT]; /* of the ROM glyph last seen, which R_FontClear can replace */
    float progress;
    double last_time;
    bool timed;
};

R_Console *R_ConsoleOpen(void) { return calloc(1, sizeof(R_Console)); }

void R_ConsoleClose(R_Console *console) { free(console); }

static void rgb_texel(uint8_t *out, const uint8_t rgb[3], uint8_t alpha) {
    out[0] = rgb[0];
    out[1] = rgb[1];
    out[2] = rgb[2];
    out[3] = alpha;
}

/* Three stops spread over n steps, linear between them: first at 0, second halfway, third at the end. */
static void gradient_texel(uint8_t *out, const uint8_t stops[3][3], int step, int n) {
    const float t = n > 1 ? (float)step / (float)(n - 1) : 0.0f;
    const int lower = t < 0.5f ? 0 : 1;
    const float u = (t - 0.5f * (float)lower) * 2.0f;
    for (int c = 0; c < 3; ++c)
        out[c] = (uint8_t)((float)stops[lower][c] + ((float)stops[lower + 1][c] - (float)stops[lower][c]) * u + 0.5f);
    out[3] = 255;
}

/**
 * Builds a side edge across its width: the light bevel on the outside, the gradient, the dark bevel on the inside.
 * @param right True for the right edge, whose outside is its last texel.
 * @return The registered texture, or R_TEXTURE_NONE when the renderer refused it.
 */
static R_TextureHandle edge_texture(bool right) {
    uint8_t rgba[EDGE_TEXELS * 4];
    const int inner = EDGE_TEXELS - 2 * EDGE_BEVEL;
    for (int x = 0; x < EDGE_TEXELS; ++x) {
        const int from_outside = right ? EDGE_TEXELS - 1 - x : x;
        uint8_t *texel = rgba + (size_t)x * 4u;
        if (from_outside < EDGE_BEVEL)
            rgb_texel(texel, k_edge_bevel_light, 255);
        else if (from_outside >= EDGE_TEXELS - EDGE_BEVEL)
            rgb_texel(texel, k_edge_bevel_dark, 255);
        else
            gradient_texel(texel, k_edge_gradient, from_outside - EDGE_BEVEL, inner);
    }
    return R_RegisterTexture(EDGE_TEXELS, 1, rgba);
}

/**
 * Registers the edge and lip textures of the skin.
 * @param con Console to build for.
 * @return True when the renderer accepted every texture.
 */
static bool build_skin(R_Console *con) {
    uint8_t lip[LIP_ROWS * 4];
    for (int r = 0; r < LIP_ROWS; ++r)
        gradient_texel(lip + (size_t)r * 4u, k_lip_gradient, r, LIP_ROWS);
    con->rail[0] = edge_texture(false);
    con->rail[1] = edge_texture(true);
    con->lip = R_RegisterTexture(1, LIP_ROWS, lip);
    con->built = con->rail[0] != R_TEXTURE_NONE && con->rail[1] != R_TEXTURE_NONE && con->lip != R_TEXTURE_NONE;
    return con->built;
}

/**
 * Drops the console's textures when the registry was cleared since they were made.
 * @param con Console to check.
 */
static void sync_registry(R_Console *con) {
    const uint64_t epoch = R_RegistryEpoch();
    if (!con->have_epoch || con->epoch != epoch) {
        con->have_epoch = true;
        con->epoch = epoch;
        con->rail[0] = con->rail[1] = con->lip = R_TEXTURE_NONE;
        con->built = false;
        memset(con->glyph_built, 0, sizeof con->glyph_built);
    }
}

/**
 * The textured quad of a console rectangle over a whole texture.
 * @param r Rectangle in target pixels.
 * @return Quad whose UV spans the texture.
 */
static R_Quad quad_of(const R_ConsoleRect *r) {
    return (R_Quad){r->x0, r->y0, r->x1, r->y1, 0.0f, 0.0f, 1.0f, 1.0f};
}

/**
 * Draws the obsidian fill, the edges, the lip, the hairline and the grip bar in HUD pixels of the target.
 * @param con Console holding the skin textures.
 * @param lay Layout of this frame.
 * @return MOTECH_OK or the first failure.
 */
static int emit_skin(const R_Console *con, const R_ConsoleLayout *lay) {
    const R_Quad left = quad_of(&lay->left), right = quad_of(&lay->right), lip = quad_of(&lay->lip);
    int status = R_HudFill(lay->body.x0, lay->body.y0, lay->body.x1, lay->body.y1, k_fill);
    if (status == MOTECH_OK)
        status = R_HudImage(con->rail[0], &left, k_white, R_BLEND_ALPHA);
    if (status == MOTECH_OK)
        status = R_HudImage(con->rail[1], &right, k_white, R_BLEND_ALPHA);
    if (status == MOTECH_OK)
        status = R_HudImage(con->lip, &lip, k_white, R_BLEND_ALPHA);
    if (status == MOTECH_OK)
        status = R_HudFill(lay->hairline.x0, lay->hairline.y0, lay->hairline.x1, lay->hairline.y1, k_hairline_color);
    if (status == MOTECH_OK)
        status = R_HudFill(lay->grip.x0, lay->grip.y0, lay->grip.x1, lay->grip.y1, k_grip_color);
    return status;
}

/**
 * Registers one ROM glyph as white texels whose alpha is its 4 bit intensity.
 * @param con Console that keeps the handle.
 * @param language The game's text language.
 * @param code Character code.
 * @return True when the glyph is registered.
 */
static bool build_glyph(R_Console *con, int language, unsigned code) {
    R_FontGlyph glyph;
    if (!R_FontLookup(language, code, &glyph) || glyph.width <= 0 || glyph.height <= 0)
        return false;
    uint8_t *rgba = malloc((size_t)glyph.width * (size_t)glyph.height * 4u);
    if (!rgba)
        return false;
    const size_t texels = (size_t)glyph.width * (size_t)glyph.height;
    for (size_t i = 0; i < texels; ++i) {
        const unsigned pair = glyph.texels[i >> 1u];
        const unsigned nibble = i & 1u ? pair & 15u : pair >> 4u;
        memset(rgba + i * 4u, 255, 3);
        rgba[i * 4u + 3u] = (uint8_t)(nibble * 17u);
    }
    con->glyph[code] = R_RegisterTexture((uint32_t)glyph.width, (uint32_t)glyph.height, rgba);
    free(rgba);
    return con->glyph[code] != R_TEXTURE_NONE;
}

/* A stroke glyph: each of the 5 by 7 dots a solid block of texels, so the filter leaves a clean edge. */
enum {
    STROKE_BLOCK = 4,
    STROKE_W = R_CONSOLE_STROKE_COLS * STROKE_BLOCK,
    STROKE_H = R_CONSOLE_STROKE_ROWS * STROKE_BLOCK
};

/**
 * Registers one stroke glyph.
 * @param con Console that keeps the handle.
 * @param code Character code with strokes.
 * @return True when the glyph is registered.
 */
static bool build_stroke(R_Console *con, unsigned code) {
    const uint8_t *rows = R_ConsoleStrokeRows(code);
    if (!rows)
        return false;
    uint8_t rgba[STROKE_W * STROKE_H * 4];
    memset(rgba, 255, sizeof rgba);
    for (int y = 0; y < STROKE_H; ++y)
        for (int x = 0; x < STROKE_W; ++x) {
            const unsigned column = (unsigned)(R_CONSOLE_STROKE_COLS - 1 - x / STROKE_BLOCK);
            const bool dot = ((unsigned)rows[y / STROKE_BLOCK] >> column) & 1u;
            rgba[((size_t)y * STROKE_W + (size_t)x) * 4u + 3u] = dot ? 255 : 0;
        }
    con->glyph[code] = R_RegisterTexture(STROKE_W, STROKE_H, rgba);
    return con->glyph[code] != R_TEXTURE_NONE;
}

/**
 * Finds the largest glyph the font has now, and marks the glyphs whose picture changed to be built again.
 * @param con Console that keeps the prints of the glyphs.
 * @param language The game's text language.
 * @param cell_w Receives the greatest width in texels, 0 while the font is cold.
 * @param cell_h Receives the greatest height.
 */
static void measure_glyphs(R_Console *con, int language, int *cell_w, int *cell_h) {
    *cell_w = 0;
    *cell_h = 0;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST; ++code) {
        R_FontGlyph glyph;
        if (!R_ConsoleGlyphFromRom(code) || !R_FontLookup(language, code, &glyph))
            continue;
        /* A print of its size and texels, two texels a byte. */
        const size_t bytes = ((size_t)glyph.width * (size_t)glyph.height + 1u) / 2u;
        const uint64_t sized = Com_Fnv64(Com_Fnv64(COM_FNV64_OFFSET, (uint64_t)glyph.width), (uint64_t)glyph.height);
        const uint64_t print = Com_Fnv64Bytes(sized, glyph.texels, bytes);
        if (con->glyph_print[code] != print) {
            con->glyph_print[code] = print;
            con->glyph_built[code] = false;
        }
        if (glyph.width > *cell_w)
            *cell_w = glyph.width;
        if (glyph.height > *cell_h)
            *cell_h = glyph.height;
    }
}

/** Where one character of the console stands. */
typedef struct TextSpot {
    float x, y; /* top left of its column and row */
    unsigned row;
} TextSpot;

/**
 * Draws one character. One the font has no glyph for stays blank, the rest of the line still shows.
 * @param con Console holding the glyph textures.
 * @param row_height Height of a row.
 * @param metrics Metrics of the text.
 * @param spot Where it stands.
 * @param c The character, from GLYPH_FIRST to GLYPH_LAST.
 * @return MOTECH_OK or the failure of the draw.
 */
static int emit_char(R_Console *con, float row_height, const R_ConsoleText *metrics, const TextSpot *spot,
                     unsigned char c) {
    const int language = con->glyph_language;
    const bool rom = R_ConsoleGlyphFromRom(c);
    if (!con->glyph_built[c])
        con->glyph_built[c] = rom ? build_glyph(con, language, c) : build_stroke(con, c);
    if (!con->glyph_built[c])
        return MOTECH_OK;
    float dh = metrics->glyph_h;
    float dw = dh * (float)R_CONSOLE_STROKE_COLS / (float)R_CONSOLE_STROKE_ROWS;
    if (rom) {
        R_FontGlyph glyph;
        if (!R_FontLookup(language, c, &glyph))
            return MOTECH_OK;
        dw = (float)glyph.width * metrics->scale_x;
        dh = (float)glyph.height * metrics->scale_y;
    }
    /* Centred in its column and in the clear space of its row. */
    const float gx = spot->x + (metrics->advance - dw) * 0.5f;
    const float gy = spot->y + (row_height - dh) * 0.5f;
    const R_ConsoleRect cell = {gx, gy, gx + dw, gy + dh};
    const R_Quad quad = quad_of(&cell);
    return R_HudImage(con->glyph[c], &quad, spot->row == (unsigned)R_CONSOLE_ROWS ? k_prompt_color : k_text_color,
                      R_BLEND_ALPHA);
}

/**
 * Draws the divider and the text rows: each character is its own centred quad in its column and row.
 * @param con Console holding the glyph textures.
 * @param lay Layout of this frame.
 * @param th Target height in pixels.
 * @return MOTECH_OK or the first failure.
 */
static int emit_text(R_Console *con, const R_ConsoleLayout *lay, float th) {
    const int language = R_FontLanguage();
    if (language != con->glyph_language) {
        con->glyph_language = language;
        memset(con->glyph_built, 0, sizeof con->glyph_built);
    }
    int cell_w = 0, cell_h = 0;
    measure_glyphs(con, language, &cell_w, &cell_h);
    R_ConsoleText metrics;
    if (!R_ConsoleTextMetrics(lay, cell_w, cell_h, &metrics))
        return MOTECH_OK; /* the font cache is still cold: the skin shows and the text follows */
    atomic_store(&g_columns, metrics.columns);

    const R_ConsoleRect divider = R_ConsoleDivider(lay);
    int status = R_HudFill(divider.x0, divider.y0, divider.x1, divider.y1, k_divider_color);
    pthread_mutex_lock(&g_lock);
    const size_t length = g_text ? strlen(g_text) : 0;
    TextSpot next = {.x = metrics.x0, .y = lay->text.y0};
    for (size_t i = 0; status == MOTECH_OK && i < length; ++i) {
        unsigned char c = (unsigned char)g_text[i];
        if (c == '\n') {
            next.y += lay->row_height;
            next.x = metrics.x0;
            ++next.row;
            continue;
        }
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        const TextSpot spot = next;
        next.x += metrics.advance;
        const bool unknown = c < GLYPH_FIRST || c > GLYPH_LAST;
        const bool past = spot.x + metrics.advance > metrics.x1 || spot.row > (unsigned)R_CONSOLE_ROWS;
        const bool outside = spot.y + lay->row_height <= 0.0f || spot.y >= th;
        if (!unknown && !past && !outside)
            status = emit_char(con, lay->row_height, &metrics, &spot, c);
    }
    pthread_mutex_unlock(&g_lock);
    return status;
}

int R_ConsoleEmit(R_Console *con, float target_w, float target_h, double now) {
    if (!con || !target_ok(target_w, target_h) || !isfinite(now))
        return MOTECH_ERR_INVALID;
    const bool open = atomic_load(&g_open);
    double dt = con->timed ? now - con->last_time : 0.0;
    if (dt < 0.0)
        dt = 0.0;
    con->last_time = now;
    con->timed = true;
    con->progress = R_ConsoleStep(con->progress, open, dt);
    atomic_store(&g_visible, con->progress > 0.0f);
    if (con->progress <= 0.0f)
        return MOTECH_OK;
    sync_registry(con);
    if (!con->built && !build_skin(con))
        return MOTECH_ERR_IO; /* the renderer refused a texture: no console to draw */
    R_ConsoleLayout lay;
    if (!R_ConsoleBuildLayout(target_w, target_h, con->progress, &lay))
        return MOTECH_ERR_INVALID;
    const int status = emit_skin(con, &lay);
    return status != MOTECH_OK ? status : emit_text(con, &lay, target_h);
}
