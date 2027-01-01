/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_EXTRACT_PAINT_H
#define SYS_EXTRACT_PAINT_H
#include <math.h>
#include <stdint.h>

#include "motech/extract_screen.h"
#include "motech/font.h"
#include "motech/inset_screen.h"
#include "motech/wordmark.h"
#include "qcommon/com_format.h"
#include "sys_boot_bar.h"

/**
 * @module The picture of the opening extraction screen as textured rectangles: the frame of motech/extract_screen.h with
 * its lines set in a boot font, and the MoTech wordmark and the check mark of a finished row drawn from their distance
 * fields. The check mark comes from the built in font of the engine, whatever font the lines have. The video start and the
 * menu overlay draw the same rectangles. Rectangles are in pixels from the top left.
 */

/* The id of the game's menu font on the screen. The built in font is MOTECH_EXTRACT_BUILTIN_FONT. */
#define SYS_EXTRACT_MENU_FONT 1u
/* The part of the screen's bar that reading the ROM fills; the shader prewarm fills the rest. */
#define SYS_EXTRACT_PREWARM_FROM 0.7f
/* The part of the screen's bar that a look for the ROMs of example mods fills, when it takes long enough to be shown. */
#define SYS_EXTRACT_SCAN_TO 0.1f
/* Nanoseconds of such a look that show nothing. */
#define SYS_EXTRACT_SCAN_QUIET_NS 250000000u
/* Seconds of one step of the pause before the swap. */
#define SYS_EXTRACT_STEP_SECONDS (1.0 / 60.0)
/* The part of the target's width a line may take: a longer one, as of a long file name, shrinks to it. */
#define SYS_EXTRACT_LINE_PART 0.925f

enum {
    SYS_EXTRACT_QUADS = 2048,
    SYS_EXTRACT_WORDMARK_MAX_W = 1024,
    SYS_EXTRACT_WORDMARK_MAX_H =
        (SYS_EXTRACT_WORDMARK_MAX_W * MOTECH_WORDMARK_ATLAS_H + MOTECH_WORDMARK_ATLAS_W - 1) / MOTECH_WORDMARK_ATLAS_W,
    SYS_EXTRACT_CHECK_MAX = 256, /* pixels of a side of the picture of the check mark */
};

/* What a rectangle shows: a flat color, a part of the font's atlas, a part of the wordmark or the check mark. */
typedef enum {
    SYS_EXTRACT_FLAT = 0,
    SYS_EXTRACT_TEXT,
    SYS_EXTRACT_WORDMARK,
    SYS_EXTRACT_CHECK,
    SYS_EXTRACT_SKINS
} SysExtractSkin;

/* A distance field that turns into a picture: w by h texels at (x, y) of rows of pitch texels. */
typedef struct {
    const uint8_t *texels;
    uint32_t pitch, x, y, w, h;
    float spread; /* texels from the edge of the shape to the end of the field */
} SysExtractField;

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

/* The look of this game on the screen: its menu font, which holds capitals only. */
static inline MoTechExtractTheme sys_extract_theme(void) {
    return (MoTechExtractTheme){
        .font = SYS_EXTRACT_MENU_FONT,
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

/* Sets one line in the font: its capitals 0.7 of the size of the line, standing on its baseline, no wider than max_w with its
 * check mark. */
static inline void sys_extract_line(SysExtractPaint *out, const SysBootFont *font, const MoTechExtractLine *line,
                                    float max_w) {
    char text[SYS_BOOT_TEXT_MAX + 1];
    if (strlen(line->text) > SYS_BOOT_TEXT_MAX)
        Com_Text(text, sizeof text, "%.*s...", SYS_BOOT_TEXT_MAX - 3, line->text);
    else
        Com_Text(text, sizeof text, "%s", line->text);
    const float capital = line->size * 0.7f, top = line->baseline_y - capital;
    MoTechExtractPlacement place;
    SysBootText set;
    if (motech_extract_line_place(line, 0.0f, &place) != MOTECH_OK)
        return;
    const float mark = line->checked ? 2.0f * (line->x - place.pen_x) : 0.0f; /* a checked line is centered */
    if (!sys_boot_left_layout(font, text, 0.0f, top, capital, max_w - mark, &set) ||
        motech_extract_line_place(line, set.right - set.left, &place) != MOTECH_OK ||
        !sys_boot_left_layout(font, text, place.pen_x, top, capital, max_w - mark, &set))
        return;
    for (uint32_t i = 0; i < set.count; ++i) {
        const SysBootGlyph *g = &set.glyphs[i];
        sys_extract_add(out, (SysExtractQuad){g->x, g->y, g->w, g->h, g->u0, g->v0, g->u1, g->v1, line->color,
                                              SYS_EXTRACT_TEXT});
    }
    const MoTechFontQuad *check = &place.check;
    sys_extract_add(out, (SysExtractQuad){check->x0, check->y0, check->x1 - check->x0, check->y1 - check->y0, 0.0f, 0.0f,
                                          1.0f, 1.0f, line->color, SYS_EXTRACT_CHECK});
}

/* The two parts of a wordmark. */
static inline void sys_extract_wordmark(SysExtractPaint *out, const MoTechExtractQuad wordmark[MOTECH_EXTRACT_WORDMARK_PARTS]) {
    for (int i = 0; i < MOTECH_EXTRACT_WORDMARK_PARTS; ++i) {
        const MoTechExtractQuad *part = &wordmark[i];
        sys_extract_add(out, (SysExtractQuad){part->dst.x, part->dst.y, part->dst.w, part->dst.h, part->u0, part->v0,
                                              part->u1, part->v1, part->color, SYS_EXTRACT_WORDMARK});
    }
}

/* The rectangles of the inset panel (motech/inset_screen.h), its lines set in the built in font. The one that dims the game comes
 * first. */
static inline void sys_inset_paint(const MoTechInsetFrame *frame, const SysBootFont *font, SysExtractPaint *out) {
    out->count = 0;
    for (size_t i = 0; i < frame->fill_count; ++i)
        sys_extract_flat(out, frame->fills[i].rect, frame->fills[i].color);
    for (size_t i = 0; font && i < frame->line_count; ++i)
        sys_extract_line(out, font, &frame->lines[i], frame->panel.w);
    sys_extract_wordmark(out, frame->wordmark);
}

/* The rectangles of a frame on a width by height target, its lines set in the font of the frame. The black comes first. */
static inline void sys_extract_paint(const MoTechExtractFrame *frame, const SysBootFont *font, uint32_t width,
                                     uint32_t height, SysExtractPaint *out) {
    out->count = 0;
    sys_extract_flat(out, (MoTechRect){0.0f, 0.0f, (float)width, (float)height}, frame->background);
    for (size_t i = 0; font && i < frame->line_count; ++i)
        sys_extract_line(out, font, &frame->lines[i], (float)width * SYS_EXTRACT_LINE_PART);
    sys_extract_flat(out, frame->track, frame->track_color);
    sys_extract_flat(out, frame->fill, frame->fill_color);
    sys_extract_wordmark(out, frame->wordmark);
}

/* The size a wordmark is drawn at, so its edges stay one pixel wide. */
static inline void sys_extract_wordmark_size(const MoTechExtractQuad wordmark[MOTECH_EXTRACT_WORDMARK_PARTS], uint32_t *width,
                                             uint32_t *height) {
    const float wide = wordmark[0].dst.w + wordmark[1].dst.w;
    *width = (uint32_t)(fminf(fmaxf(ceilf(wide), 1.0f), (float)SYS_EXTRACT_WORDMARK_MAX_W));
    *height = (*width * MOTECH_WORDMARK_ATLAS_H + MOTECH_WORDMARK_ATLAS_W - 1u) / MOTECH_WORDMARK_ATLAS_W;
}

/* The check mark in the atlas of the built in font. */
static inline SysExtractField sys_extract_check_field(void) {
    MoTechFontQuad quad = {0};
    const int status = motech_font_check((MoTechFontPen){.size = (float)MOTECH_FONT_BAKE_PX}, &quad);
    const float wide = (float)MOTECH_FONT_ATLAS_W, high = (float)MOTECH_FONT_ATLAS_H;
    if (status != MOTECH_OK)
        return (SysExtractField){0};
    return (SysExtractField){
        .texels = motech_font_atlas(),
        .pitch = MOTECH_FONT_ATLAS_W,
        .x = (uint32_t)(roundf(quad.u0 * wide)),
        .y = (uint32_t)(roundf(quad.v0 * high)),
        .w = (uint32_t)(roundf((quad.u1 - quad.u0) * wide)),
        .h = (uint32_t)(roundf((quad.v1 - quad.v0) * high)),
        .spread = (float)MOTECH_FONT_SDF_SPREAD,
    };
}

/* The size of the picture of the check marks of a frame. Every row has one size, so all share it. One pixel without any. */
static inline void sys_extract_check_size(const MoTechExtractFrame *frame, uint32_t *width, uint32_t *height) {
    *width = *height = 1u;
    for (size_t i = 0; i < frame->line_count; ++i) {
        MoTechFontQuad quad;
        if (!frame->lines[i].checked ||
            motech_font_check((MoTechFontPen){.size = frame->lines[i].size}, &quad) != MOTECH_OK)
            continue;
        *width = (uint32_t)(fminf(fmaxf(ceilf(quad.x1 - quad.x0), 1.0f), (float)SYS_EXTRACT_CHECK_MAX));
        *height = (uint32_t)(fminf(fmaxf(ceilf(quad.y1 - quad.y0), 1.0f), (float)SYS_EXTRACT_CHECK_MAX));
        return;
    }
}

/* Draws a distance field into width by height white pixels whose alpha is the cover of its shape. */
static inline void sys_extract_field_draw(const SysExtractField *from, uint8_t *rgba, uint32_t width, uint32_t height) {
    const float scale = (float)width / (float)from->w;
    const uint32_t last_x = from->w - 1u, last_y = from->h - 1u;
    const uint8_t *field = from->texels + (size_t)from->y * from->pitch + from->x;
    for (uint32_t y = 0; y < height; ++y) {
        const float v = fminf(fmaxf(((float)y + 0.5f) * (float)from->h / (float)height - 0.5f, 0.0f), (float)last_y);
        const uint32_t y0 = (uint32_t)v, y1 = y0 < last_y ? y0 + 1u : y0;
        for (uint32_t x = 0; x < width; ++x) {
            const float u = fminf(fmaxf(((float)x + 0.5f) / scale - 0.5f, 0.0f), (float)last_x);
            const uint32_t x0 = (uint32_t)u, x1 = x0 < last_x ? x0 + 1u : x0;
            const float fx = u - (float)x0, fy = v - (float)y0;
            const uint8_t *top = field + (size_t)y0 * from->pitch;
            const uint8_t *foot = field + (size_t)y1 * from->pitch;
            const float near = (float)top[x0] * (1.0f - fx) + (float)top[x1] * fx;
            const float far = (float)foot[x0] * (1.0f - fx) + (float)foot[x1] * fx;
            const float value = near * (1.0f - fy) + far * fy;
            const float inside = (value - 128.0f) / 127.0f * from->spread * scale;
            const float cover = fminf(fmaxf(0.5f + inside, 0.0f), 1.0f);
            uint8_t *px = rgba + 4u * ((size_t)y * width + x);
            px[0] = px[1] = px[2] = 255;
            px[3] = (uint8_t)(cover * 255.0f + 0.5f);
        }
    }
}

/* Draws the wordmark into a picture of the size that sys_extract_wordmark_size gives. */
static inline void sys_extract_wordmark_draw(uint8_t *rgba, uint32_t width, uint32_t height) {
    const SysExtractField letters = {.texels = motech_wordmark_atlas(),
                                     .pitch = MOTECH_WORDMARK_ATLAS_W,
                                     .w = MOTECH_WORDMARK_ATLAS_W,
                                     .h = MOTECH_WORDMARK_ATLAS_H,
                                     .spread = (float)MOTECH_WORDMARK_SPREAD};
    sys_extract_field_draw(&letters, rgba, width, height);
}

/* Draws the check mark into a picture of the size that sys_extract_check_size gives. */
static inline void sys_extract_check_draw(uint8_t *rgba, uint32_t width, uint32_t height) {
    const SysExtractField mark = sys_extract_check_field();
    if (mark.texels)
        sys_extract_field_draw(&mark, rgba, width, height);
}

#endif
