/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_EXTRACT_PAINT_H
#define SYS_EXTRACT_PAINT_H
#include <math.h>
#include <stdint.h>

#include "motech/extract_screen.h"
#include "motech/wordmark.h"
#include "qcommon/com_format.h"
#include "sys_boot_bar.h"

/**
 * @module The picture of the opening extraction screen as textured rectangles: the frame of motech/extract_screen.h with
 * its lines set in a boot font, its check marks and the MoTech wordmark drawn from its distance field. The video start and
 * the menu overlay draw the same rectangles. Rectangles are in pixels from the top left.
 */

/* The id of the game's menu font on the screen. The built in font is MOTECH_EXTRACT_BUILTIN_FONT. */
#define SYS_EXTRACT_MENU_FONT 1u
/* The part of the screen's bar that reading the ROM fills; the shader prewarm fills the rest. */
#define SYS_EXTRACT_PREWARM_FROM 0.7f
/* Seconds of one step of the pause before the swap. */
#define SYS_EXTRACT_STEP_SECONDS (1.0 / 60.0)

enum {
    SYS_EXTRACT_QUADS = 2048,
    SYS_EXTRACT_WORDMARK_MAX_W = 1024,
    SYS_EXTRACT_WORDMARK_MAX_H =
        (SYS_EXTRACT_WORDMARK_MAX_W * MOTECH_WORDMARK_ATLAS_H + MOTECH_WORDMARK_ATLAS_W - 1) / MOTECH_WORDMARK_ATLAS_W,
};

/* What a rectangle shows: a flat color, a part of the font's atlas or a part of the wordmark. */
typedef enum { SYS_EXTRACT_FLAT = 0, SYS_EXTRACT_TEXT, SYS_EXTRACT_WORDMARK, SYS_EXTRACT_SKINS } SysExtractSkin;

typedef struct {
    float x, y, w, h;
    float u0, v0, u1, v1;
    MoTechExtractColor color;
    SysExtractSkin skin;
} SysExtractQuad;

typedef struct {
    uint32_t count;
    SysExtractQuad quad[SYS_EXTRACT_QUADS];
} SysExtractPaint;

/* The look of this game on the screen: its menu font, which holds capitals only, and its amber. */
static inline MoTechExtractTheme sys_extract_theme(void) {
    return (MoTechExtractTheme){
        .font = SYS_EXTRACT_MENU_FONT,
        .accent = {1.0f, 0.714f, 0.251f, 1.0f},
        .capitals_only = true,
    };
}

static inline void sys_extract_add(SysExtractPaint *out, SysExtractQuad quad) {
    const bool sized = quad.w > 0.0f && quad.h > 0.0f;
    const bool seen = sized && quad.color.a > 0.0f;
    if (seen && out->count < SYS_EXTRACT_QUADS)
        out->quad[out->count++] = quad;
}

static inline void sys_extract_flat(SysExtractPaint *out, MoTechRect at, MoTechExtractColor color) {
    sys_extract_add(out, (SysExtractQuad){.x = at.x, .y = at.y, .w = at.w, .h = at.h, .color = color});
}

/* Sets one line in the font: its capitals 0.7 of the size of the line, standing on its baseline. */
static inline void sys_extract_line(SysExtractPaint *out, const SysBootFont *font, const MoTechExtractLine *line) {
    char text[SYS_BOOT_TEXT_MAX + 1];
    if (strlen(line->text) > SYS_BOOT_TEXT_MAX)
        Com_Text(text, sizeof text, "%.*s...", SYS_BOOT_TEXT_MAX - 3, line->text);
    else
        Com_Text(text, sizeof text, "%s", line->text);
    const float capital = line->size * 0.7f, top = line->baseline_y - capital;
    SysBootText set;
    const bool laid = line->centered ? sys_boot_capital_layout(font, text, line->x, top, capital, INFINITY, &set)
                                     : sys_boot_left_layout(font, text, line->x, top, capital, INFINITY, &set);
    for (uint32_t i = 0; laid && i < set.count; ++i) {
        const SysBootGlyph *g = &set.glyphs[i];
        sys_extract_add(out, (SysExtractQuad){g->x, g->y, g->w, g->h, g->u0, g->v0, g->u1, g->v1, line->color,
                                              SYS_EXTRACT_TEXT});
    }
}

/* One stroke of a check mark as squares close enough to read as a line. */
static inline void sys_extract_stroke(SysExtractPaint *out, const MoTechExtractMark *mark, int from) {
    const float dx = mark->x[from + 1] - mark->x[from], dy = mark->y[from + 1] - mark->y[from];
    const float side = mark->width;
    if (!(side > 0.0f))
        return;
    const int steps = (int)fminf(ceilf(hypotf(dx, dy) / (side * 0.35f)), 64.0f);
    for (int i = 0; i <= steps; ++i) {
        const float part = steps ? (float)i / (float)steps : 0.0f;
        sys_extract_flat(out,
                         (MoTechRect){mark->x[from] + dx * part - side * 0.5f, mark->y[from] + dy * part - side * 0.5f,
                                      side, side},
                         mark->color);
    }
}

/* The rectangles of a frame on a width by height target, its lines set in the font of the frame. The black comes first. */
static inline void sys_extract_paint(const MoTechExtractFrame *frame, const SysBootFont *font, uint32_t width,
                                     uint32_t height, SysExtractPaint *out) {
    out->count = 0;
    sys_extract_flat(out, (MoTechRect){0.0f, 0.0f, (float)width, (float)height}, frame->background);
    for (size_t i = 0; i < frame->mark_count; ++i) {
        sys_extract_stroke(out, &frame->marks[i], 0);
        sys_extract_stroke(out, &frame->marks[i], 1);
    }
    for (size_t i = 0; font && i < frame->line_count; ++i)
        sys_extract_line(out, font, &frame->lines[i]);
    sys_extract_flat(out, frame->track, frame->track_color);
    sys_extract_flat(out, frame->fill, frame->fill_color);
    for (int i = 0; i < MOTECH_EXTRACT_WORDMARK_PARTS; ++i) {
        const MoTechExtractQuad *part = &frame->wordmark[i];
        sys_extract_add(out, (SysExtractQuad){part->dst.x, part->dst.y, part->dst.w, part->dst.h, part->u0, part->v0,
                                              part->u1, part->v1, part->color, SYS_EXTRACT_WORDMARK});
    }
}

/* The size the wordmark of a frame is drawn at, so its edges stay one pixel wide. */
static inline void sys_extract_wordmark_size(const MoTechExtractFrame *frame, uint32_t *width, uint32_t *height) {
    const float wide = frame->wordmark[0].dst.w + frame->wordmark[1].dst.w;
    *width = (uint32_t)fminf(fmaxf(ceilf(wide), 1.0f), (float)SYS_EXTRACT_WORDMARK_MAX_W);
    *height = (*width * MOTECH_WORDMARK_ATLAS_H + MOTECH_WORDMARK_ATLAS_W - 1u) / MOTECH_WORDMARK_ATLAS_W;
}

/* Draws the wordmark into width by height white pixels whose alpha is the cover of the letters. */
static inline void sys_extract_wordmark_draw(uint8_t *rgba, uint32_t width, uint32_t height) {
    const uint8_t *field = motech_wordmark_atlas();
    const float scale = (float)width / (float)MOTECH_WORDMARK_ATLAS_W;
    const uint32_t last_x = MOTECH_WORDMARK_ATLAS_W - 1u, last_y = MOTECH_WORDMARK_ATLAS_H - 1u;
    for (uint32_t y = 0; y < height; ++y) {
        const float v = fminf(fmaxf(((float)y + 0.5f) * (float)MOTECH_WORDMARK_ATLAS_H / (float)height - 0.5f, 0.0f),
                              (float)last_y);
        const uint32_t y0 = (uint32_t)v, y1 = y0 < last_y ? y0 + 1u : y0;
        for (uint32_t x = 0; x < width; ++x) {
            const float u = fminf(fmaxf(((float)x + 0.5f) / scale - 0.5f, 0.0f), (float)last_x);
            const uint32_t x0 = (uint32_t)u, x1 = x0 < last_x ? x0 + 1u : x0;
            const float fx = u - (float)x0, fy = v - (float)y0;
            const uint8_t *top = field + (size_t)y0 * MOTECH_WORDMARK_ATLAS_W;
            const uint8_t *foot = field + (size_t)y1 * MOTECH_WORDMARK_ATLAS_W;
            const float near = (float)top[x0] * (1.0f - fx) + (float)top[x1] * fx;
            const float far = (float)foot[x0] * (1.0f - fx) + (float)foot[x1] * fx;
            const float value = near * (1.0f - fy) + far * fy;
            const float inside = (value - 128.0f) / 127.0f * (float)MOTECH_WORDMARK_SPREAD * scale;
            const float cover = fminf(fmaxf(0.5f + inside, 0.0f), 1.0f);
            uint8_t *px = rgba + 4u * ((size_t)y * width + x);
            px[0] = px[1] = px[2] = 255;
            px[3] = (uint8_t)(cover * 255.0f + 0.5f);
        }
    }
}

#endif
