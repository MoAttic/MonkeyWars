/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Prepack screens: native resolution MoTech SDF text, left aligned. See sys_prepack.h. */
#include "sys/sys_prepack.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_runner.h"
#include "motech/font.h"
#include "motech/status.h"
#include "sys/sys_public.h"
#include "sys/sys_video_policy.h"

/* The widest and tallest frame drawn: pixel coordinates and the row pitch stay well inside an int. */
enum { PREPACK_MAX_SIDE = 32768 };

typedef struct Rgb {
    float r, g, b;
} Rgb;

static const Rgb k_gold = {222.0f, 176.0f, 82.0f};
static const Rgb k_gold_dim = {128.0f, 98.0f, 44.0f};
static const Rgb k_text = {238.0f, 232.0f, 218.0f};
static const Rgb k_detail = {170.0f, 158.0f, 134.0f};
static const Rgb k_ember = {214.0f, 98.0f, 66.0f};
static const Rgb k_notice = {240.0f, 128.0f, 96.0f};
static const Rgb k_button_fill = {24.0f, 20.0f, 26.0f};
static const Rgb k_button_hover = {48.0f, 38.0f, 28.0f};
static const Rgb k_button_ink = {20.0f, 14.0f, 8.0f};
static const Rgb k_white = {255.0f, 255.0f, 255.0f};
static const Rgb k_dim = {200.0f, 201.0f, 205.0f};
static const Rgb k_ground = {20.0f, 21.0f, 25.0f};
static const Rgb k_listed = {204.0f, 205.0f, 210.0f};

void Sys_PrepackAscii(char *out, size_t cap, const char *text) {
    if (!out || !cap)
        return;
    size_t n = 0;
    for (; text && n + 1 < cap && text[n] != '\0'; ++n) {
        unsigned char c = (unsigned char)text[n];
        if (c == '\t' || c == '\r')
            c = ' ';
        out[n] = (c == '\n' || (c >= MOTECH_FONT_FIRST && c <= MOTECH_FONT_LAST)) ? (char)c : '?';
    }
    out[n] = '\0';
}

float Sys_PrepackSdfAlpha(float sample, float range) {
    if (!(range > 0.0f))
        return sample >= 128.0f ? 1.0f : 0.0f;
    const float distance = (sample - 128.0f) / 127.0f * range; /* screen pixels, positive inside the glyph */
    const float a = distance + 0.5f;
    if (!(a > 0.0f))
        return 0.0f; /* a NaN covers nothing */
    return a > 1.0f ? 1.0f : a;
}

static float clamp01(float v) {
    if (v < 0.0f)
        return 0.0f;
    return v > 1.0f ? 1.0f : v;
}

static int clamp_atlas_index(int value, int end) {
    if (value < 0)
        return 0;
    return value > end ? end : value;
}

/** Blends a color over one pixel with a coverage 0..1. */
static void blend(uint8_t *rgba, uint32_t w, uint32_t h, int x, int y, Rgb c, float a) {
    if (x < 0 || y < 0 || x >= (int)w || y >= (int)h || a <= 0.0f)
        return;
    uint8_t *p = rgba + ((size_t)y * w + (size_t)x) * 4u;
    a = clamp01(a);
    p[0] = (uint8_t)((float)p[0] + (c.r - (float)p[0]) * a + 0.5f);
    p[1] = (uint8_t)((float)p[1] + (c.g - (float)p[1]) * a + 0.5f);
    p[2] = (uint8_t)((float)p[2] + (c.b - (float)p[2]) * a + 0.5f);
    p[3] = 255;
}

static void fill_rect(uint8_t *rgba, uint32_t w, uint32_t h, int x, int y, int rw, int rh, Rgb c, float a) {
    for (int py = y; py < y + rh; ++py)
        for (int px = x; px < x + rw; ++px)
            blend(rgba, w, h, px, py, c, a);
}

/** The obsidian gradient with a faint warm glow high in the middle and an ordered dither against banding. */
static void draw_backdrop(uint8_t *rgba, uint32_t w, uint32_t h) {
    static const float bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (uint32_t y = 0; y < h; ++y) {
        const float t = (float)y / (float)(h - 1u);
        const float br = 17.0f + (5.0f - 17.0f) * t;
        const float bg = 15.0f + (5.0f - 15.0f) * t;
        const float bb = 22.0f + (9.0f - 22.0f) * t;
        const float dy = (t - 0.30f) * 1.6f;
        uint8_t *row = rgba + (size_t)y * w * 4u;
        for (uint32_t x = 0; x < w; ++x) {
            const float dx = ((float)x / (float)(w - 1u) - 0.5f) * 2.0f;
            float glow = 1.0f - (dx * dx * 0.5f + dy * dy);
            glow = glow > 0.0f ? glow * glow * 14.0f : 0.0f;
            const float dither = bayer[(y & 3u) * 4u + (x & 3u)] / 16.0f;
            uint8_t *p = row + (size_t)x * 4u;
            p[0] = (uint8_t)(br + glow + dither);
            p[1] = (uint8_t)(bg + glow * 0.75f + dither);
            p[2] = (uint8_t)(bb + glow * 0.45f + dither);
            p[3] = 255;
        }
    }
}

static float sample_atlas(const uint8_t *atlas, float ax, float ay) {
    ax -= 0.5f;
    ay -= 0.5f;
    const float fx = floorf(ax), fy = floorf(ay);
    const float tx = ax - fx, ty = ay - fy;
    int x0 = (int)fx, y0 = (int)fy;
    int x1 = x0 + 1, y1 = y0 + 1;
    const int maxx = (int)MOTECH_FONT_ATLAS_W - 1, maxy = (int)MOTECH_FONT_ATLAS_H - 1;
    x0 = clamp_atlas_index(x0, maxx);
    x1 = clamp_atlas_index(x1, maxx);
    y0 = clamp_atlas_index(y0, maxy);
    y1 = clamp_atlas_index(y1, maxy);
    const float a = atlas[y0 * MOTECH_FONT_ATLAS_W + x0], b = atlas[y0 * MOTECH_FONT_ATLAS_W + x1];
    const float c = atlas[y1 * MOTECH_FONT_ATLAS_W + x0], d = atlas[y1 * MOTECH_FONT_ATLAS_W + x1];
    return (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
}

float Sys_PrepackGlyphCoverage(const MoTechFontQuad *quad, float x, float y, float range) {
    const float w = quad->x1 - quad->x0, h = quad->y1 - quad->y0;
    if (!(w > 0.0f) || !(h > 0.0f))
        return 0.0f;
    const float u = (x - quad->x0) / w, v = (y - quad->y0) / h;
    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
        return 0.0f;
    const float ax = (quad->u0 + (quad->u1 - quad->u0) * u) * (float)MOTECH_FONT_ATLAS_W;
    const float ay = (quad->v0 + (quad->v1 - quad->v0) * v) * (float)MOTECH_FONT_ATLAS_H;
    return Sys_PrepackSdfAlpha(sample_atlas(motech_font_atlas(), ax, ay), range);
}

/** Draws one laid out string with smooth distance field coverage. Returns the quads drawn, or -1 on a font refusal. */
static long draw_text(uint8_t *rgba, uint32_t w, uint32_t h, const char *text, float size, float x, float baseline,
                      Rgb color, float opacity, char *err, size_t err_cap) {
    const size_t cap = strlen(text) + 1u;
    MoTechFontQuad *quads = malloc(cap * sizeof *quads);
    if (!quads) {
        (void)snprintf(err, err_cap, "out of memory laying out text");
        return -1;
    }
    size_t count = 0;
    const int st = motech_font_layout(text, (MoTechFontPen){.size = size, .x = x, .baseline_y = baseline}, quads, cap, &count);
    if (st != MOTECH_OK) {
        (void)snprintf(err, err_cap, "font layout refused \"%.40s\" (status %d)", text, st);
        free(quads);
        return -1;
    }
    const float range = motech_font_sdf_range(size);
    for (size_t i = 0; i < count; ++i) {
        const MoTechFontQuad *q = &quads[i];
        const int px0 = (int)floorf(q->x0), px1 = (int)ceilf(q->x1);
        const int py0 = (int)floorf(q->y0), py1 = (int)ceilf(q->y1);
        for (int py = py0; py < py1; ++py)
            for (int px = px0; px < px1; ++px) {
                const float a = Sys_PrepackGlyphCoverage(q, (float)px + 0.5f, (float)py + 0.5f, range);
                if (a > 0.0f)
                    blend(rgba, w, h, px, py, color, a * opacity);
            }
    }
    free(quads);
    return (long)count;
}

/** Counts the characters of a string that carry ink, and refuses a byte the font lacks. */
static bool count_ink(const char *text, size_t *total, const char *what, char *err, size_t err_cap) {
    if (!text)
        return true;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p == '\n')
            continue;
        if (*p < MOTECH_FONT_FIRST || *p > MOTECH_FONT_LAST) {
            (void)snprintf(err, err_cap, "%s holds byte 0x%02x with no glyph", what, (unsigned)*p);
            return false;
        }
        if (*p != ' ')
            ++*total;
    }
    return true;
}

typedef struct Line {
    const char *text;
    size_t len;
} Line;

typedef struct Lines {
    Line *v;
    size_t n, cap;
} Lines;

static bool lines_push(Lines *l, const char *text, size_t len) {
    if (l->n == l->cap) {
        const size_t cap = l->cap ? l->cap * 2u : 16u;
        Line *v = realloc(l->v, cap * sizeof *v);
        if (!v)
            return false;
        l->v = v;
        l->cap = cap;
    }
    l->v[l->n++] = (Line){text, len};
    return true;
}

/** Measures text[from, to) at a size using the scratch buffer. */
static bool measure_span(const char *text, size_t from, size_t to, float size, char *scratch, float *width) {
    memcpy(scratch, text + from, to - from);
    scratch[to - from] = '\0';
    return motech_font_measure(scratch, size, width) == MOTECH_OK;
}

/**
 * Breaks a string into lines no wider than maxw. A newline ends a paragraph and a blank paragraph leaves an empty
 * line. A word wider than a line breaks between characters.
 */
static bool wrap_text(const char *text, float size, float maxw, Lines *out, char *err, size_t err_cap) {
    const size_t n = strlen(text);
    char *scratch = malloc(n + 1u);
    if (!scratch) {
        (void)snprintf(err, err_cap, "out of memory wrapping text");
        return false;
    }
    bool ok = true;
    size_t pos = 0;
    for (;;) {
        size_t pe = pos;
        while (pe < n && text[pe] != '\n')
            ++pe;
        size_t p = pos;
        bool any = false;
        while (ok && p < pe) {
            while (p < pe && text[p] == ' ')
                ++p;
            if (p >= pe)
                break;
            any = true;
            const size_t ls = p;
            size_t fit = ls, q = ls;
            bool emitted = false;
            while (!emitted) {
                size_t we = q;
                while (we < pe && text[we] != ' ')
                    ++we;
                float width = 0.0f;
                if (!measure_span(text, ls, we, size, scratch, &width)) {
                    (void)snprintf(err, err_cap, "font measure refused a line");
                    ok = false;
                    break;
                }
                if (width <= maxw) {
                    fit = we;
                    q = we;
                    while (q < pe && text[q] == ' ')
                        ++q;
                    if (q >= pe) {
                        ok = lines_push(out, text + ls, fit - ls);
                        p = pe;
                        emitted = true;
                    }
                } else if (fit == ls) {
                    size_t k = 1;
                    while (ls + k < we) {
                        float wk = 0.0f;
                        if (!measure_span(text, ls, ls + k + 1u, size, scratch, &wk) || wk > maxw)
                            break;
                        ++k;
                    }
                    ok = lines_push(out, text + ls, k);
                    p = ls + k;
                    emitted = true;
                } else {
                    ok = lines_push(out, text + ls, fit - ls);
                    p = fit;
                    emitted = true;
                }
            }
            if (!ok && err[0] == '\0')
                (void)snprintf(err, err_cap, "out of memory wrapping text");
        }
        if (ok && !any)
            ok = lines_push(out, text + pos, 0);
        if (!ok || pe >= n)
            break;
        pos = pe + 1u;
    }
    free(scratch);
    return ok;
}

/** Signed distance of a point to a rounded box centered at c. Negative inside. */
static float round_box(float px, float py, float cx, float cy, float hw, float hh, float r) {
    const float qx = fabsf(px - cx) - (hw - r), qy = fabsf(py - cy) - (hh - r);
    const float ox = qx > 0.0f ? qx : 0.0f;
    const float oy = qy > 0.0f ? qy : 0.0f;
    const float inner = qx > qy ? qx : qy;
    return sqrtf(ox * ox + oy * oy) + (inner < 0.0f ? inner : 0.0f) - r;
}

static void draw_button(uint8_t *rgba, uint32_t w, uint32_t h, SysPrepackRect r, float s, bool focused, bool hover) {
    const float cx = (float)r.x + (float)r.w * 0.5f, cy = (float)r.y + (float)r.h * 0.5f;
    const float hw = (float)r.w * 0.5f, hh = (float)r.h * 0.5f, rad = hh * 0.5f;
    const float border = 2.0f * s > 1.5f ? 2.0f * s : 1.5f;
    const Rgb edge = focused || hover ? k_gold : k_gold_dim;
    Rgb fill = k_gold;
    if (!focused)
        fill = hover ? k_button_hover : k_button_fill;
    for (int y = r.y - 2; y < r.y + r.h + 2; ++y) {
        for (int x = r.x - 2; x < r.x + r.w + 2; ++x) {
            const float d = round_box((float)x + 0.5f, (float)y + 0.5f, cx, cy, hw, hh, rad);
            blend(rgba, w, h, x, y, edge, clamp01(0.5f - d));
            blend(rgba, w, h, x, y, fill, clamp01(0.5f - (d + border)));
        }
    }
}

typedef struct Block {
    Lines lines;
    float size;
    Rgb color;
    float gap_before;
} Block;

static float block_height(const Block *b) {
    float hgt = 0.0f;
    for (size_t i = 0; i < b->lines.n; ++i)
        hgt += b->lines.v[i].len ? motech_font_line_height(b->size) : motech_font_line_height(b->size) * 0.5f;
    return hgt;
}

/** Draws wrapped lines from *y down with their left edge at x. */
static bool draw_lines(uint8_t *rgba, uint32_t w, uint32_t h, const Lines *lines, float size, float x, float *y, Rgb color,
                       SysPrepackFrame *frame, char *err, size_t err_cap) {
    const float lh = motech_font_line_height(size), asc = motech_font_ascent(size);
    for (size_t k = 0; k < lines->n; ++k) {
        const Line *ln = &lines->v[k];
        if (!ln->len) {
            *y += lh * 0.5f;
            continue;
        }
        char *buf = malloc(ln->len + 1u);
        if (!buf) {
            (void)snprintf(err, err_cap, "out of memory drawing text");
            return false;
        }
        memcpy(buf, ln->text, ln->len);
        buf[ln->len] = '\0';
        const long drawn = draw_text(rgba, w, h, buf, size, x, *y + asc, color, 1.0f, err, err_cap);
        free(buf);
        if (drawn < 0)
            return false;
        frame->glyphs_drawn += (size_t)drawn;
        *y += lh;
    }
    return true;
}

/** Draws a button label in the middle of its button. */
static bool draw_label(uint8_t *rgba, uint32_t w, uint32_t h, const char *label, float size, SysPrepackRect r, Rgb color,
                       SysPrepackFrame *frame, char *err, size_t err_cap) {
    float lw = 0.0f;
    if (motech_font_measure(label, size, &lw) != MOTECH_OK) {
        (void)snprintf(err, err_cap, "font measure refused a button label");
        return false;
    }
    const float base = (float)r.y + ((float)r.h - motech_font_line_height(size)) * 0.5f + motech_font_ascent(size);
    const long drawn = draw_text(rgba, w, h, label, size, (float)r.x + ((float)r.w - lw) * 0.5f, base, color, 1.0f, err,
                                 err_cap);
    if (drawn < 0)
        return false;
    frame->glyphs_drawn += (size_t)drawn;
    return true;
}

/** The place of a screen's column: the scale from a 1080p layout, the left edge and the width. */
typedef struct Column {
    float s, x, w;
} Column;

static Column column_of(uint32_t width, uint32_t height) {
    const float fw = (float)width, fh = (float)height;
    float s = fw / 1920.0f < fh / 1080.0f ? fw / 1920.0f : fh / 1080.0f;
    if (s < 0.2f)
        s = 0.2f;
    const float margin = 96.0f * s;
    float colw = 1180.0f * s;
    if (colw > fw - 2.0f * margin)
        colw = fw - 2.0f * margin;
    return (Column){s, margin, colw < 64.0f ? 64.0f : colw};
}

/** Draws one text of the install screen with its top `top` base units down, wrapped to `width`. */
static bool install_text(uint8_t *rgba, uint32_t w, uint32_t h, const char *text, float size, float x, float y,
                         float width, Rgb color, SysPrepackFrame *frame, char *err, size_t err_cap) {
    if (!text || !text[0])
        return true;
    Lines lines = {0};
    const bool ok = wrap_text(text, size, width, &lines, err, err_cap) &&
                    draw_lines(rgba, w, h, &lines, size, x, &y, color, frame, err, err_cap);
    free(lines.v);
    return ok;
}

/** Draws the lines of a column, each on its own row `pitch` apart. */
static bool install_column(uint8_t *rgba, uint32_t w, uint32_t h, const char *text, float size, float x, float y,
                           float pitch, SysPrepackFrame *frame, char *err, size_t err_cap) {
    bool ok = true;
    while (ok && text && *text) {
        const size_t length = strcspn(text, "\n");
        char row[128];
        if (length >= sizeof row) {
            (void)snprintf(err, err_cap, "a list line is too long");
            return false;
        }
        memcpy(row, text, length);
        row[length] = '\0';
        const long drawn = draw_text(rgba, w, h, row, size, x, y + motech_font_ascent(size), k_listed, 1.0f, err, err_cap);
        ok = drawn >= 0;
        if (ok)
            frame->glyphs_drawn += (size_t)drawn;
        y += pitch;
        text += length + (text[length] == '\n');
    }
    return ok;
}

/** Fills a rounded button of one flat color. */
static void fill_button(uint8_t *rgba, uint32_t w, uint32_t h, SysPrepackRect r, float radius, Rgb color) {
    const float cx = (float)r.x + (float)r.w * 0.5f, cy = (float)r.y + (float)r.h * 0.5f;
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) {
            const float d = round_box((float)x + 0.5f, (float)y + 0.5f, cx, cy, (float)r.w * 0.5f, (float)r.h * 0.5f, radius);
            blend(rgba, w, h, x, y, color, clamp01(0.5f - d));
        }
}

/** The text of the install screen in a 1080p layout: its capitals are as tall as those of the loading screen that follows
 * (sys_boot_text_height). */
static constexpr float INSTALL_TEXT = 46.5f;

/** The install screen: the game, what to do, the button, the supported versions in two columns and why a ROM was refused.
 * Its places are those of a 1080p layout, all from the one left margin. */
static bool render_install(uint8_t *rgba, uint32_t width, uint32_t height, const SysPrepackScreen *screen,
                           const SysPrepackInput *input, SysPrepackFrame *frame, char *err, size_t err_cap) {
    const char *strings[] = {screen->title, screen->body,  screen->primary, screen->list_title,
                             screen->detail, screen->aside, screen->notice};
    for (size_t i = 0; i < sizeof strings / sizeof strings[0]; ++i)
        if (!count_ink(strings[i], &frame->glyphs_expected, "install screen", err, err_cap))
            return false;
    const Column col = column_of(width, height);
    const float s = col.s, x = col.x, text = INSTALL_TEXT * s;
    float label_w = 0.0f;
    if (motech_font_measure(screen->primary, text, &label_w) != MOTECH_OK) {
        (void)snprintf(err, err_cap, "font measure refused a button label");
        return false;
    }
    for (size_t i = 0; i < (size_t)width * height; ++i) {
        uint8_t *p = rgba + i * 4u;
        p[0] = 20;
        p[1] = 21;
        p[2] = 25;
        p[3] = 255;
    }
    const SysPrepackRect button = {(int)(x + 0.5f), (int)(296.0f * s + 0.5f), (int)(label_w + 72.0f * s + 0.5f),
                                   (int)(88.0f * s + 0.5f)};
    frame->button[0] = button;
    frame->button_count = 1;
    const bool lit = input->focus == 0 || input->hover == 0;
    fill_button(rgba, width, height, button, 12.0f * s, lit ? k_white : k_dim);
    const float wide = (float)width - 2.0f * x;
    return draw_label(rgba, width, height, screen->primary, text, button, k_ground, frame, err, err_cap) &&
           install_text(rgba, width, height, screen->title, 68.0f * s, x, 108.0f * s, wide, k_white, frame, err, err_cap) &&
           install_text(rgba, width, height, screen->body, text, x, 200.0f * s, wide, k_listed, frame, err, err_cap) &&
           install_text(rgba, width, height, screen->list_title, text, x, 440.0f * s, wide, k_white, frame, err,
                        err_cap) &&
           install_column(rgba, width, height, screen->detail, text, x, 520.0f * s, 64.0f * s, frame, err, err_cap) &&
           install_column(rgba, width, height, screen->aside, text, x + 460.0f * s, 520.0f * s, 64.0f * s, frame, err,
                          err_cap) &&
           install_text(rgba, width, height, screen->notice, text, x, 870.0f * s, wide, k_notice, frame, err, err_cap);
}

/** Refuses a frame that lost a glyph. */
static bool all_drawn(const SysPrepackFrame *frame, char *err, size_t err_cap) {
    if (frame->glyphs_drawn == frame->glyphs_expected)
        return true;
    (void)snprintf(err, err_cap, "drew %zu glyphs of %zu: some are missing", frame->glyphs_drawn, frame->glyphs_expected);
    return false;
}

bool Sys_PrepackRender(uint8_t *rgba, uint32_t width, uint32_t height, const SysPrepackScreen *screen,
                       const SysPrepackInput *input, SysPrepackFrame *frame, char *err, size_t err_cap) {
    char fallback[8];
    if (!err || !err_cap) {
        err = fallback;
        err_cap = sizeof fallback;
    }
    err[0] = '\0';
    if (!rgba || !screen || !screen->primary || (!screen->install && !screen->title) || !input || !frame ||
        width < 64u || height < 64u || width > PREPACK_MAX_SIDE || height > PREPACK_MAX_SIDE) {
        (void)snprintf(err, err_cap,
                       "prepack render needs a buffer of 64x64 to %ux%u, a title, a primary button and state",
                       (unsigned)PREPACK_MAX_SIDE, (unsigned)PREPACK_MAX_SIDE);
        return false;
    }
    memset(frame, 0, sizeof *frame);
    if (screen->install) {
        if (!render_install(rgba, width, height, screen, input, frame, err, err_cap))
            return false;
        return all_drawn(frame, err, err_cap);
    }
    const char *strings[] = {screen->title, screen->body, screen->detail, screen->notice,
                             screen->primary, screen->secondary, screen->hint};
    static const char *const names[] = {"title", "body", "detail", "notice", "primary", "secondary", "hint"};
    for (size_t i = 0; i < 7; ++i)
        if (!count_ink(strings[i], &frame->glyphs_expected, names[i], err, err_cap))
            return false;

    const float fh = (float)height;
    const Column col = column_of(width, height);
    const float s = col.s, margin = col.x, colw = col.w, left = col.x;

    const Rgb rule_color = screen->error ? k_ember : k_gold;
    Block blocks[4] = {
        {.size = 60.0f * s, .color = k_text, .gap_before = 0.0f},
        {.size = 30.0f * s, .color = k_text, .gap_before = 44.0f * s},
        {.size = 26.0f * s, .color = k_detail, .gap_before = 24.0f * s},
        {.size = 26.0f * s, .color = k_notice, .gap_before = 24.0f * s},
    };
    const char *block_text[4] = {screen->title, screen->body, screen->detail, screen->notice};
    bool ok = true;
    for (size_t i = 0; ok && i < 4; ++i)
        if (block_text[i] && block_text[i][0])
            ok = wrap_text(block_text[i], blocks[i].size, colw, &blocks[i].lines, err, err_cap);

    const float rule_gap = 28.0f * s, rule_h = 2.0f * s > 1.0f ? 2.0f * s : 1.0f;
    const float button_h = 64.0f * s, button_gap = 32.0f * s, buttons_gap = 56.0f * s;
    const float hint_size = 22.0f * s, hint_gap = 28.0f * s;

    /* Button widths come from the labels. */
    float bw[2] = {0.0f, 0.0f};
    const char *labels[2] = {screen->primary, screen->secondary};
    const size_t nb = screen->secondary ? 2u : 1u;
    for (size_t i = 0; ok && i < nb; ++i) {
        float lw = 0.0f;
        if (motech_font_measure(labels[i], 30.0f * s, &lw) != MOTECH_OK) {
            (void)snprintf(err, err_cap, "font measure refused a button label");
            ok = false;
            break;
        }
        bw[i] = lw + 96.0f * s;
        if (bw[i] < 240.0f * s)
            bw[i] = 240.0f * s;
    }

    if (ok) {
        float total = 0.0f;
        for (size_t i = 0; i < 4; ++i)
            if (blocks[i].lines.n)
                total += (i ? blocks[i].gap_before : 0.0f) + block_height(&blocks[i]);
        total += rule_gap + rule_h;
        total += buttons_gap + button_h;
        if (screen->hint && screen->hint[0])
            total += hint_gap + motech_font_line_height(hint_size);

        draw_backdrop(rgba, width, height);

        /* Corner brackets in thin gold. */
        const int m = (int)(40.0f * s), len = (int)(56.0f * s), th = rule_h > 1.0f ? (int)(rule_h + 0.5f) : 1;
        const int right = (int)width - m, bottom = (int)height - m;
        fill_rect(rgba, width, height, m, m, len, th, k_gold, 0.55f);
        fill_rect(rgba, width, height, m, m, th, len, k_gold, 0.55f);
        fill_rect(rgba, width, height, right - len, m, len, th, k_gold, 0.55f);
        fill_rect(rgba, width, height, right - th, m, th, len, k_gold, 0.55f);
        fill_rect(rgba, width, height, m, bottom - th, len, th, k_gold, 0.55f);
        fill_rect(rgba, width, height, m, bottom - len, th, len, k_gold, 0.55f);
        fill_rect(rgba, width, height, right - len, bottom - th, len, th, k_gold, 0.55f);
        fill_rect(rgba, width, height, right - th, bottom - len, th, len, k_gold, 0.55f);

        float y = (fh - total) * 0.42f;
        if (y < margin * 0.5f)
            y = margin * 0.5f;
        for (size_t i = 0; ok && i < 4; ++i) {
            const Block *b = &blocks[i];
            if (!b->lines.n)
                continue;
            if (i)
                y += b->gap_before;
            ok = draw_lines(rgba, width, height, &b->lines, b->size, left, &y, b->color, frame, err, err_cap);
            if (ok && i == 0) {
                /* Gold rule under the heading, fading to its end. */
                y += rule_gap * 0.5f;
                float rw = 520.0f * s;
                if (rw > colw)
                    rw = colw;
                const int rx = (int)left, rwi = (int)rw, rh = (int)(rule_h + 0.5f);
                for (int dx = 0; dx < rwi; ++dx) {
                    const float u = rwi > 1 ? (float)dx / (float)(rwi - 1) : 0.0f;
                    const float fade = 1.0f - u * u * u;
                    for (int dy = 0; dy < (rh > 0 ? rh : 1); ++dy)
                        blend(rgba, width, height, rx + dx, (int)y + dy, rule_color, fade);
                }
                y += rule_h + rule_gap * 0.5f;
            }
        }

        if (ok) {
            y += buttons_gap;
            float bx = left;
            frame->button_count = nb;
            for (size_t i = 0; i < nb; ++i) {
                const SysPrepackRect r = {(int)(bx + 0.5f), (int)(y + 0.5f), (int)(bw[i] + 0.5f), (int)(button_h + 0.5f)};
                frame->button[i] = r;
                const bool focused = input->focus == (int)i, hover = input->hover == (int)i;
                draw_button(rgba, width, height, r, s, focused, hover);
                if (!draw_label(rgba, width, height, labels[i], 30.0f * s, r, focused ? k_button_ink : k_text, frame, err,
                                err_cap)) {
                    ok = false;
                    break;
                }
                bx += bw[i] + button_gap;
            }
            y += button_h;
        }

        if (ok && screen->hint && screen->hint[0]) {
            y += hint_gap;
            const long drawn = draw_text(rgba, width, height, screen->hint, hint_size, left,
                                         y + motech_font_ascent(hint_size), k_detail, 0.85f, err, err_cap);
            if (drawn < 0)
                ok = false;
            else
                frame->glyphs_drawn += (size_t)drawn;
        }
    }

    for (size_t i = 0; i < 4; ++i)
        free(blocks[i].lines.v);
    return ok && all_drawn(frame, err, err_cap);
}

int Sys_PrepackHit(const SysPrepackFrame *frame, float x, float y) {
    if (!frame)
        return -1;
    for (size_t i = 0; i < frame->button_count && i < 2u; ++i) {
        const SysPrepackRect *r = &frame->button[i];
        if (x >= (float)r->x && x < (float)(r->x + r->w) && y >= (float)r->y && y < (float)(r->y + r->h))
            return (int)i;
    }
    return -1;
}

static SysPrepackAction activate(int focus) { return focus == 1 ? SYS_PREPACK_SECONDARY : SYS_PREPACK_PRIMARY; }

static SysPrepackAction move_focus(const SysPrepackFrame *frame, SysPrepackInput *input) {
    if (frame->button_count < 2)
        return SYS_PREPACK_NONE;
    input->focus = input->focus == 0 ? 1 : 0;
    return SYS_PREPACK_REDRAW;
}

SysPrepackAction Sys_PrepackEvent(const SDL_Event *ev, const SysPrepackFrame *frame, SysPrepackInput *input,
                                  float pixel_scale_x, float pixel_scale_y) {
    if (!ev || !frame || !input)
        return SYS_PREPACK_NONE;
    switch (ev->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return SYS_PREPACK_CANCEL;
    case SDL_EVENT_KEY_DOWN:
        if (ev->key.repeat)
            return SYS_PREPACK_NONE;
        switch (ev->key.key) {
        case SDLK_ESCAPE:
        case SDLK_AC_BACK:
            return SYS_PREPACK_CANCEL;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:
            return activate(input->focus);
        case SDLK_TAB:
        case SDLK_LEFT:
        case SDLK_RIGHT:
        case SDLK_UP:
        case SDLK_DOWN:
            return move_focus(frame, input);
        default:
            return SYS_PREPACK_NONE;
        }
    case SDL_EVENT_MOUSE_MOTION: {
        const int hit = Sys_PrepackHit(frame, ev->motion.x * pixel_scale_x, ev->motion.y * pixel_scale_y);
        if (hit == input->hover)
            return SYS_PREPACK_NONE;
        input->hover = hit;
        if (hit >= 0)
            input->focus = hit;
        return SYS_PREPACK_REDRAW;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (ev->button.button != SDL_BUTTON_LEFT)
            return SYS_PREPACK_NONE;
        const int hit = Sys_PrepackHit(frame, ev->button.x * pixel_scale_x, ev->button.y * pixel_scale_y);
        return hit >= 0 ? activate(hit) : SYS_PREPACK_NONE;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (ev->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_START:
            return activate(input->focus);
        case SDL_GAMEPAD_BUTTON_EAST:
        case SDL_GAMEPAD_BUTTON_BACK:
            return SYS_PREPACK_CANCEL;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return move_focus(frame, input);
        default:
            return SYS_PREPACK_NONE;
        }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (ev->gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && ev->gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY)
            return SYS_PREPACK_NONE;
        if (ev->gaxis.value > 16000 || ev->gaxis.value < -16000) {
            if (input->axis_latched)
                return SYS_PREPACK_NONE;
            input->axis_latched = true;
            return move_focus(frame, input);
        }
        if (ev->gaxis.value < 8000 && ev->gaxis.value > -8000)
            input->axis_latched = false;
        return SYS_PREPACK_NONE;
    default:
        return SYS_PREPACK_NONE;
    }
}

/* ---- Showing the screen ---- */

typedef struct Presenter {
    bool in_game;
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    int tex_w, tex_h;
    bool own_video;
} Presenter;

static bool presenter_open(Presenter *p) {
    memset(p, 0, sizeof *p);
    if (Sys_Window()) {
        p->in_game = true;
        p->window = Sys_Window();
        return true;
    }
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            (void)fprintf(stderr, "prepack: no display: %s\n", SDL_GetError());
            return false;
        }
        p->own_video = true;
    }
    p->window = SDL_CreateWindow("MonkeyWars", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (p->window)
        p->renderer = SDL_CreateRenderer(p->window, nullptr);
    if (!p->window || !p->renderer) {
        (void)fprintf(stderr, "prepack: cannot open a window: %s\n", SDL_GetError());
        if (p->window)
            SDL_DestroyWindow(p->window);
        if (p->own_video)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return false;
    }
    return true;
}

static void presenter_close(Presenter *p) {
    if (p->in_game)
        return;
    if (p->texture)
        SDL_DestroyTexture(p->texture);
    if (p->renderer)
        SDL_DestroyRenderer(p->renderer);
    if (p->window)
        SDL_DestroyWindow(p->window);
    if (p->own_video)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/** Reads the pixel size of the window. False when the window has none to tell. */
static bool presenter_size(const Presenter *p, uint32_t *w, uint32_t *h) {
    uint32_t edge = 0;
    if (p->in_game) {
        Sys_DisplayInfo info;
        if (!Sys_VideoSize(w, h) || !Sys_GetDisplayInfo(&info))
            return false;
        edge = info.max_texture;
    } else {
        int pw = 0, ph = 0;
        if (!SDL_GetWindowSizeInPixels(p->window, &pw, &ph) || pw < 0 || ph < 0)
            return false;
        *w = (uint32_t)pw;
        *h = (uint32_t)ph;
        const Sint64 most = SDL_GetNumberProperty(SDL_GetRendererProperties(p->renderer),
                                                  SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
        edge = most > 0 && most <= UINT32_MAX ? (uint32_t)most : 0u;
    }
    if (*w == 0 || *h == 0)
        return true; /* a minimized window has no shape to keep */
    /* A window past the texture limit takes a smaller frame of its own aspect, scaled up to fill it. */
    MoTechViewportSize cut;
    if (motech_viewport_clamp((MoTechViewportSize){*w, *h}, Sys_TargetLimit(edge), &cut) != MOTECH_OK)
        return false;
    *w = cut.width;
    *h = cut.height;
    return true;
}

static bool presenter_present(Presenter *p, const uint8_t *rgba, uint32_t w, uint32_t h) {
    if (p->in_game)
        return Sys_VideoPresentRgba(rgba, w, h);
    if (!p->texture || p->tex_w != (int)w || p->tex_h != (int)h) {
        if (p->texture)
            SDL_DestroyTexture(p->texture);
        p->texture = SDL_CreateTexture(p->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, (int)w, (int)h);
        if (!p->texture)
            return false;
        SDL_SetTextureScaleMode(p->texture, SDL_SCALEMODE_NEAREST);
        p->tex_w = (int)w;
        p->tex_h = (int)h;
    }
    return SDL_UpdateTexture(p->texture, nullptr, rgba, (int)(w * 4u)) && SDL_RenderTexture(p->renderer, p->texture, nullptr, nullptr) &&
           SDL_RenderPresent(p->renderer);
}

enum { PAD_MAX = 8 };

/** Opens and holds a pad once. SDL announces the pads already connected again when the subsystem starts. */
static void pad_add(SDL_Gamepad *pads[PAD_MAX], size_t *count, SDL_JoystickID id) {
    for (size_t i = 0; i < *count; ++i)
        if (SDL_GetGamepadID(pads[i]) == id)
            return;
    if (*count == PAD_MAX || IN_RunnerRefuses(id))
        return;
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    if (g)
        pads[(*count)++] = g;
}

/** Closes a pulled pad and frees its place for the next one. */
static void pad_remove(SDL_Gamepad *pads[PAD_MAX], size_t *count, SDL_JoystickID id) {
    for (size_t i = 0; i < *count; ++i)
        if (SDL_GetGamepadID(pads[i]) == id) {
            SDL_CloseGamepad(pads[i]);
            pads[i] = pads[--*count];
            return;
        }
}

SysPrepackAction Sys_PrepackShow(const SysPrepackScreen *screen) {
    Presenter pres;
    if (!screen || !presenter_open(&pres))
        return SYS_PREPACK_NONE;

    bool own_gamepad = false;
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        own_gamepad = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    SDL_Gamepad *pads[PAD_MAX] = {nullptr};
    size_t pad_count = 0;
    int ids_n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&ids_n);
    for (int i = 0; ids && i < ids_n; ++i)
        pad_add(pads, &pad_count, ids[i]);
    SDL_free(ids);

    SysPrepackAction result = SYS_PREPACK_NONE;
    SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackFrame frame = {0};
    uint8_t *rgba = nullptr;
    uint32_t cur_w = 0, cur_h = 0;
    bool dirty = true;
    char err[256];

    for (;;) {
        uint32_t w = 0, h = 0;
        if (!presenter_size(&pres, &w, &h)) {
            (void)fprintf(stderr, "prepack: the window has no drawable size\n");
            break;
        }
        /* A window dragged below the smallest frame draws nothing and waits to grow again. */
        const bool drawable = w >= 64u && h >= 64u;
        if (drawable && (w != cur_w || h != cur_h || !rgba)) {
            uint8_t *grown = realloc(rgba, (size_t)w * h * 4u);
            if (!grown) {
                (void)fprintf(stderr, "prepack: out of memory for a %ux%u frame\n", w, h);
                break;
            }
            rgba = grown;
            cur_w = w;
            cur_h = h;
            dirty = true;
        }
        if (drawable && dirty) {
            if (!Sys_PrepackRender(rgba, w, h, screen, &input, &frame, err, sizeof err)) {
                (void)fprintf(stderr, "prepack: %s\n", err);
                break;
            }
            dirty = false;
        }
        if (drawable && !presenter_present(&pres, rgba, w, h)) {
            (void)fprintf(stderr, "prepack: cannot present the frame: %s\n", SDL_GetError());
            break;
        }

        float sx = 1.0f, sy = 1.0f;
        int ww = 0, wh = 0;
        if (pres.window && SDL_GetWindowSize(pres.window, &ww, &wh) && ww > 0 && wh > 0) {
            sx = (float)w / (float)ww;
            sy = (float)h / (float)wh;
        }
        SDL_Event ev;
        bool got = SDL_WaitEventTimeout(&ev, 100);
        bool done = false;
        while (got) {
            if (ev.type == SDL_EVENT_GAMEPAD_ADDED)
                pad_add(pads, &pad_count, ev.gdevice.which);
            else if (ev.type == SDL_EVENT_GAMEPAD_REMOVED)
                pad_remove(pads, &pad_count, ev.gdevice.which);
            /* The game turns off SDL's mouse events for touches, so a tap is handed on as a click. */
            if (ev.type == SDL_EVENT_FINGER_DOWN && !SDL_GetHintBoolean(SDL_HINT_TOUCH_MOUSE_EVENTS, true)) {
                const float tx = ev.tfinger.x * (float)ww, ty = ev.tfinger.y * (float)wh;
                ev = (SDL_Event){.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_LEFT,
                                            .x = tx, .y = ty}};
            }
            const SysPrepackAction act = Sys_PrepackEvent(&ev, &frame, &input, sx, sy);
            if (act == SYS_PREPACK_REDRAW) {
                dirty = true;
            } else if (act != SYS_PREPACK_NONE && (drawable || act == SYS_PREPACK_CANCEL)) {
                /* With nothing on the screen no button is chosen unseen. */
                result = act;
                done = true;
                break;
            }
            got = SDL_PollEvent(&ev);
        }
        if (done)
            break;
    }

    for (size_t i = 0; i < pad_count; ++i)
        SDL_CloseGamepad(pads[i]);
    if (own_gamepad)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    free(rgba);
    presenter_close(&pres);
    return result;
}

bool Sys_PrepackNotice(const char *title, const char *text, bool error) {
    char t[256], body[4096];
    Sys_PrepackAscii(t, sizeof t, title);
    Sys_PrepackAscii(body, sizeof body, text);
    const SysPrepackScreen screen = {
        .title = t,
        .body = body,
        .primary = "Close",
        .hint = "Enter, click or A to close",
        .error = error,
    };
    return Sys_PrepackShow(&screen) != SYS_PREPACK_NONE;
}
