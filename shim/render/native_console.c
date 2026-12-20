/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_console.h"
#include "native_font.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* The glyph range the console draws: the capitals, digits and punctuation the game's font holds (the console text is in
 * capitals). The space has no glyph. */
enum { GLYPH_FIRST = 0x21, GLYPH_LAST = 0x5f, GLYPH_COUNT = 128 };

static const double k_slide_seconds = 0.18;
static const float k_text_color[4] = {1.0f, 0.82f, 0.45f, 1.0f};
static const float k_prompt_color[4] = {1.0f, 0.96f, 0.82f, 1.0f};
static const float k_white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
/* Obsidian glass: near black with a blue cast, a little lighter toward the bottom, translucent. */
static const float k_glass_top[4] = {0.015f, 0.016f, 0.024f, 0.86f};
static const float k_glass_bottom[4] = {0.035f, 0.038f, 0.052f, 0.80f};
enum { GLASS_ROWS = 16 };

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_bool g_open;
static atomic_bool g_visible;
static atomic_int g_language;
static atomic_int g_columns;
static char *g_text;
static size_t g_text_capacity;

uint8_t *(*n64c_native_console_texture_source)(unsigned index, int *width, int *height);

double n64c_native_console_slide_seconds(void) { return k_slide_seconds; }

float n64c_native_console_ease(float progress) {
    const float p = progress < 0.0f ? 0.0f : progress > 1.0f ? 1.0f : progress;
    return p * p * (3.0f - 2.0f * p);
}

float n64c_native_console_step(float progress, bool open, double dt) {
    const float moved = (float)(dt / k_slide_seconds);
    float next = open ? progress + moved : progress - moved;
    if (next < 0.0f)
        next = 0.0f;
    if (next > 1.0f)
        next = 1.0f;
    return next;
}

bool n64c_native_console_layout(float target_w, float target_h, float progress, float strip_aspect,
                                N64cConsoleLayout *out) {
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f) || !(strip_aspect >= 1.0f))
        return false;
    const float panel_h = target_h * (float)N64C_CONSOLE_HEIGHT_NUM / (float)N64C_CONSOLE_HEIGHT_DEN;
    /* The rows, the prompt and a bar row above and below. */
    const float row = panel_h / (float)(N64C_CONSOLE_ROWS + 3);
    const float edge = row;
    const float reach = panel_h + edge;
    const float eased = n64c_native_console_ease(progress);
    const float y1 = panel_h - (1.0f - eased) * reach;
    const float y0 = y1 - panel_h;
    const float xs[4] = {0.0f, edge, target_w - edge, target_w};
    const float ys[4] = {y0, y0 + edge, y1 - edge, y1};
    memset(out, 0, sizeof *out);
    out->panel = (N64cConsoleRect){0.0f, y0, target_w, y1};
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            out->slice[r * 3 + c] = (N64cConsoleRect){xs[c], ys[r], xs[c + 1], ys[r + 1]};
    float tab_w = edge * strip_aspect;
    if (tab_w > target_w)
        tab_w = target_w;
    out->tab = (N64cConsoleRect){(target_w - tab_w) * 0.5f, y1, (target_w + tab_w) * 0.5f, y1 + edge};
    out->text = (N64cConsoleRect){edge + edge * 0.5f, y0 + edge, target_w - edge - edge * 0.5f, y1 - edge};
    out->edge = edge;
    out->row_height = row;
    return true;
}

/* ---- which characters the ROM font can be trusted for
 *
 * The game's font tables send the ASCII punctuation to slots that hold other pictures: the live console drew '/' as '*',
 * '_' as '(R)', ':' as '=', '=' as '#', '(' as ')' and '>' as '"'. The ROM font is therefore read for the digits and the
 * capitals only. Every other character is drawn from the 5 by 7 strokes below, which cannot show a wrong slot. */

bool n64c_native_console_glyph_from_rom(unsigned code) {
    return (code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z');
}

/* Rows top to bottom, bit 4 the left column, for 0x21 to 0x5f outside the digits and capitals. */
static const struct {
    unsigned char code;
    uint8_t rows[N64C_CONSOLE_STROKE_ROWS];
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

const uint8_t *n64c_native_console_stroke_rows(unsigned code) {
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
static const float k_divider_color[4] = {1.0f, 0.82f, 0.45f, 0.30f};

/* A thin line across the text area between the last output row and the prompt row. */
N64cConsoleRect n64c_native_console_divider(const N64cConsoleLayout *lay) {
    const float y = lay->text.y0 + (float)N64C_CONSOLE_ROWS * lay->row_height;
    float thick = lay->row_height * 0.06f;
    if (thick < 1.0f)
        thick = 1.0f;
    const float pad = lay->row_height * k_pad_share;
    return (N64cConsoleRect){lay->text.x0 + pad, y - thick * 0.5f, lay->text.x1 - pad, y + thick * 0.5f};
}

bool n64c_native_console_text_metrics(const N64cConsoleLayout *lay, int cell_w, int cell_h, N64cConsoleText *out) {
    if (!lay || !out || cell_w <= 0 || cell_h <= 0 || !(lay->row_height > 0.0f))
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
    out->columns = out->x1 > out->x0 ? (int)((out->x1 - out->x0) / out->advance) : 0;
    return true;
}

/* ---- the request from the frame loop */

void n64c_native_console_set(bool open, const char *text) {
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

bool n64c_native_console_wanted(void) { return atomic_load(&g_open) || atomic_load(&g_visible); }

int n64c_native_console_columns(void) { return atomic_load(&g_columns); }

size_t n64c_native_console_missing_glyphs(int language, char *out, size_t cap) {
    atomic_store(&g_language, language);
    if (!out || cap == 0 || !n64c_native_console_wanted())
        return 0;
    size_t n = 0;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST && n + 1 < cap; ++code)
        if (n64c_native_console_glyph_from_rom(code) && !n64c_native_font_glyph(language, code, NULL))
            out[n++] = (char)code;
    out[n] = '\0';
    return n;
}

/* ---- the drawn console */

struct N64cNativeConsole {
    uint64_t epoch;
    bool have_epoch;
    R_MaterialHandle body, line, rail[2], bar[2];
    int strip_w, strip_h;
    int glyph_language;
    R_MaterialHandle glyph[GLYPH_COUNT];
    bool glyph_built[GLYPH_COUNT];
    float progress;
    double last_time;
    bool timed;
};

N64cNativeConsole *n64c_native_console_open(void) { return calloc(1, sizeof(N64cNativeConsole)); }

void n64c_native_console_close(N64cNativeConsole *console) { free(console); }

static R_MaterialHandle material_of(uint32_t w, uint32_t h, const uint8_t *rgba) {
    const R_TextureHandle tex = R_RegisterTexture(w, h, rgba);
    if (tex == R_TEXTURE_NONE)
        return R_MATERIAL_NONE;
    R_MaterialDef def = R_MaterialDefault(tex);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    def.state.sampler.filter = R_FILTER_LINEAR;
    return R_RegisterMaterial(&def);
}

/* The image turned a quarter: texel (x, y) of the w by h source is texel (y, x) of the h by w result. */
static uint8_t *transposed(const uint8_t *rgba, int w, int h) {
    uint8_t *out = malloc((size_t)w * (size_t)h * 4u);
    if (!out)
        return NULL;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            memcpy(out + ((size_t)x * (size_t)h + (size_t)y) * 4u, rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u, 4u);
    return out;
}

static bool build_skin(N64cNativeConsole *con) {
    if (!n64c_native_console_texture_source)
        return false;
    int w[2] = {0, 0}, h[2] = {0, 0};
    uint8_t *rgba[2] = {NULL, NULL};
    bool ok = true;
    for (int side = 0; side < 2 && ok; ++side) {
        rgba[side] = n64c_native_console_texture_source(side ? N64C_CONSOLE_TEXTURE_RIGHT : N64C_CONSOLE_TEXTURE_LEFT,
                                                        &w[side], &h[side]);
        ok = rgba[side] && w[side] > 0 && h[side] >= w[side];
    }
    ok = ok && w[0] == w[1] && h[0] == h[1];
    if (ok) {
        for (int side = 0; side < 2; ++side) {
            con->rail[side] = material_of((uint32_t)w[side], (uint32_t)h[side], rgba[side]);
            uint8_t *turned = transposed(rgba[side], w[side], h[side]);
            if (turned)
                con->bar[side] = material_of((uint32_t)h[side], (uint32_t)w[side], turned);
            free(turned);
            ok = ok && con->rail[side] != R_MATERIAL_NONE && con->bar[side] != R_MATERIAL_NONE;
        }
        uint8_t glass[GLASS_ROWS * 4];
        for (int r = 0; r < GLASS_ROWS; ++r)
            for (int c = 0; c < 4; ++c) {
                const float t = (float)r / (float)(GLASS_ROWS - 1);
                const float v = k_glass_top[c] + (k_glass_bottom[c] - k_glass_top[c]) * t;
                glass[r * 4 + c] = (uint8_t)(v * 255.0f + 0.5f);
            }
        con->body = material_of(1, GLASS_ROWS, glass);
        const uint8_t white[4] = {255, 255, 255, 255};
        con->line = material_of(1, 1, white);
        ok = ok && con->body != R_MATERIAL_NONE && con->line != R_MATERIAL_NONE;
        if (ok) {
            con->strip_w = w[0];
            con->strip_h = h[0];
        }
    }
    free(rgba[0]);
    free(rgba[1]);
    return ok;
}

static void sync_registry(N64cNativeConsole *con) {
    const uint64_t epoch = R_RegistryEpoch();
    if (!con->have_epoch || con->epoch != epoch) {
        con->have_epoch = true;
        con->epoch = epoch;
        con->line = con->body = con->rail[0] = con->rail[1] = con->bar[0] = con->bar[1] = R_MATERIAL_NONE;
        con->strip_w = con->strip_h = 0;
        memset(con->glyph_built, 0, sizeof con->glyph_built);
    }
}

static bool emit_quads(const R_Quad *quads, size_t count, R_MaterialHandle material, float target_w, float target_h,
                       N64cConsoleSink sink, void *user) {
    if (count == 0)
        return true;
    R_NativeDraw *draw = R_NativeDrawFromQuads(quads, count, material, target_w, target_h, NULL);
    return draw ? sink(user, draw) : true; /* a draw the renderer refuses is left out, not the frame */
}

static R_Quad quad_of(const N64cConsoleRect *r, float sx, float sy, float sw, float sh, const float color[4]) {
    R_Quad q;
    memset(&q, 0, sizeof q);
    q.x = r->x0;
    q.y = r->y0;
    q.width = r->x1 - r->x0;
    q.height = r->y1 - r->y0;
    q.src_x = sx;
    q.src_y = sy;
    q.src_width = sw;
    q.src_height = sh;
    memcpy(q.color, color, sizeof q.color);
    return q;
}

static bool emit_skin(N64cNativeConsole *con, const N64cConsoleLayout *lay, float tw, float th, N64cConsoleSink sink,
                      void *user) {
    const float sw = (float)con->strip_w, sh = (float)con->strip_h;
    /* The flared end of a rail is two strip widths of its length, never more than half of it. */
    float cap = 2.0f * sw;
    if (cap > sh * 0.5f)
        cap = sh * 0.5f;
    const N64cConsoleRect *s = lay->slice;
    R_Quad body = quad_of(&lay->panel, 0.0f, 0.0f, 1.0f, (float)GLASS_ROWS, k_white);
    if (!emit_quads(&body, 1, con->body, tw, th, sink, user))
        return false;
    for (int side = 0; side < 2; ++side) {
        const int top = side ? 2 : 0, mid = side ? 5 : 3, bottom = side ? 8 : 6;
        const R_Quad rail[3] = {quad_of(&s[top], 0.0f, 0.0f, sw, cap, k_white),
                                quad_of(&s[mid], 0.0f, cap, sw, sh - 2.0f * cap, k_white),
                                quad_of(&s[bottom], 0.0f, sh - cap, sw, cap, k_white)};
        if (!emit_quads(rail, 3, con->rail[side], tw, th, sink, user))
            return false;
    }
    /* The bars run along the turned strips, which are strip_h wide and strip_w tall. */
    const R_Quad top = quad_of(&s[1], cap, 0.0f, sh - 2.0f * cap, sw, k_white);
    if (!emit_quads(&top, 1, con->bar[0], tw, th, sink, user))
        return false;
    const R_Quad low[2] = {quad_of(&s[7], cap, 0.0f, sh - 2.0f * cap, sw, k_white),
                           quad_of(&lay->tab, 0.0f, 0.0f, sh, sw, k_white)};
    return emit_quads(low, 2, con->bar[1], tw, th, sink, user);
}

/* One glyph as white texels whose alpha is its 4 bit intensity, two texels a byte, the high nibble first. */
static bool build_glyph(N64cNativeConsole *con, int language, unsigned code) {
    N64cFontGlyph glyph;
    if (!n64c_native_font_glyph(language, code, &glyph) || glyph.width <= 0 || glyph.height <= 0)
        return false;
    uint8_t *rgba = malloc((size_t)glyph.width * (size_t)glyph.height * 4u);
    if (!rgba)
        return false;
    const size_t texels = (size_t)glyph.width * (size_t)glyph.height;
    for (size_t i = 0; i < texels; ++i) {
        const unsigned nibble = i & 1u ? glyph.texels[i >> 1] & 15u : (unsigned)glyph.texels[i >> 1] >> 4;
        memset(rgba + i * 4u, 255, 3);
        rgba[i * 4u + 3u] = (uint8_t)(nibble * 17u);
    }
    con->glyph[code] = material_of((uint32_t)glyph.width, (uint32_t)glyph.height, rgba);
    free(rgba);
    return con->glyph[code] != R_MATERIAL_NONE;
}

/* A stroke glyph: each of the 5 by 7 dots a solid block of texels, so the filter leaves a clean edge. */
enum {
    STROKE_BLOCK = 4,
    STROKE_W = N64C_CONSOLE_STROKE_COLS * STROKE_BLOCK,
    STROKE_H = N64C_CONSOLE_STROKE_ROWS * STROKE_BLOCK
};

static bool build_stroke(N64cNativeConsole *con, unsigned code) {
    const uint8_t *rows = n64c_native_console_stroke_rows(code);
    if (!rows)
        return false;
    uint8_t rgba[STROKE_W * STROKE_H * 4];
    memset(rgba, 255, sizeof rgba);
    for (int y = 0; y < STROKE_H; ++y)
        for (int x = 0; x < STROKE_W; ++x) {
            const int dot = (rows[y / STROKE_BLOCK] >> (N64C_CONSOLE_STROKE_COLS - 1 - x / STROKE_BLOCK)) & 1;
            rgba[((size_t)y * STROKE_W + (size_t)x) * 4u + 3u] = dot ? 255 : 0;
        }
    con->glyph[code] = material_of(STROKE_W, STROKE_H, rgba);
    return con->glyph[code] != R_MATERIAL_NONE;
}

static bool emit_text(N64cNativeConsole *con, const N64cConsoleLayout *lay, float tw, float th, N64cConsoleSink sink,
                      void *user) {
    const int language = atomic_load(&g_language);
    if (language != con->glyph_language) {
        con->glyph_language = language;
        memset(con->glyph_built, 0, sizeof con->glyph_built);
    }
    int cell_w = 0, cell_h = 0;
    for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST; ++code) {
        N64cFontGlyph glyph;
        if (n64c_native_console_glyph_from_rom(code) && n64c_native_font_glyph(language, code, &glyph)) {
            if (glyph.width > cell_w)
                cell_w = glyph.width;
            if (glyph.height > cell_h)
                cell_h = glyph.height;
        }
    }
    N64cConsoleText metrics;
    if (!n64c_native_console_text_metrics(lay, cell_w, cell_h, &metrics))
        return true; /* the font cache is still cold: the skin shows and the text follows */
    atomic_store(&g_columns, metrics.columns);

    const N64cConsoleRect divider = n64c_native_console_divider(lay);
    const R_Quad rule = quad_of(&divider, 0.0f, 0.0f, 1.0f, 1.0f, k_divider_color);
    bool ok = emit_quads(&rule, 1, con->line, tw, th, sink, user);
    pthread_mutex_lock(&g_lock);
    const size_t length = g_text ? strlen(g_text) : 0;
    R_Quad *quads = length ? malloc(length * sizeof *quads) : NULL;
    if (quads) {
        for (unsigned code = GLYPH_FIRST; code <= GLYPH_LAST && ok; ++code) {
            const bool rom = n64c_native_console_glyph_from_rom(code);
            size_t count = 0;
            float row_y = lay->text.y0;
            float x = metrics.x0;
            unsigned row = 0;
            for (size_t i = 0; i < length; ++i) {
                unsigned char c = (unsigned char)g_text[i];
                if (c == '\n') {
                    row_y += lay->row_height;
                    x = metrics.x0;
                    ++row;
                    continue;
                }
                if (c >= 'a' && c <= 'z')
                    c = (unsigned char)(c - 'a' + 'A');
                const float at = x;
                x += metrics.advance;
                if (c != code || at + metrics.advance > metrics.x1 || row_y + lay->row_height <= 0.0f || row_y >= th ||
                    row > (unsigned)N64C_CONSOLE_ROWS)
                    continue;
                if (!con->glyph_built[code])
                    con->glyph_built[code] = rom ? build_glyph(con, language, code) : build_stroke(con, code);
                if (!con->glyph_built[code])
                    break;
                float dh = metrics.glyph_h;
                float dw = dh * (float)N64C_CONSOLE_STROKE_COLS / (float)N64C_CONSOLE_STROKE_ROWS;
                float src_w = (float)STROKE_W, src_h = (float)STROKE_H;
                if (rom) {
                    N64cFontGlyph glyph;
                    if (!n64c_native_font_glyph(language, code, &glyph))
                        break;
                    src_w = (float)glyph.width;
                    src_h = (float)glyph.height;
                    dw = src_w * metrics.scale_x;
                    dh = src_h * metrics.scale_y;
                }
                /* Centred in its column and in the clear space of its row. */
                const float gx = at + (metrics.advance - dw) * 0.5f;
                const float gy = row_y + (lay->row_height - dh) * 0.5f;
                const N64cConsoleRect cell = {gx, gy, gx + dw, gy + dh};
                quads[count++] = quad_of(&cell, 0.0f, 0.0f, src_w, src_h,
                                         row == (unsigned)N64C_CONSOLE_ROWS ? k_prompt_color : k_text_color);
            }
            if (count)
                ok = emit_quads(quads, count, con->glyph[code], tw, th, sink, user);
        }
    }
    pthread_mutex_unlock(&g_lock);
    free(quads);
    return ok;
}

bool n64c_native_console_emit(N64cNativeConsole *con, float target_w, float target_h, double now, N64cConsoleSink sink,
                              void *user) {
    if (!con || !sink)
        return false;
    const bool open = atomic_load(&g_open);
    double dt = con->timed ? now - con->last_time : 0.0;
    if (dt < 0.0)
        dt = 0.0;
    con->last_time = now;
    con->timed = true;
    con->progress = n64c_native_console_step(con->progress, open, dt);
    atomic_store(&g_visible, con->progress > 0.0f);
    if (con->progress <= 0.0f)
        return true;
    sync_registry(con);
    if (con->strip_w == 0 && !build_skin(con))
        return true; /* the ROM images are not there: no console to draw */
    N64cConsoleLayout lay;
    if (!n64c_native_console_layout(target_w, target_h, con->progress,
                                    (float)con->strip_h / (float)con->strip_w, &lay))
        return true;
    return emit_skin(con, &lay, target_w, target_h, sink, user) && emit_text(con, &lay, target_w, target_h, sink, user);
}
