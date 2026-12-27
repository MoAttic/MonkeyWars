/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_BOOT_BAR_H
#define SYS_BOOT_BAR_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "renderer/r_text_shadow.h"
#include "sys_progress_bar.h"

/* The one loading bar of the start: a single bar from 0 to 100 percent that the whole start fills, with the stages of the
 * start as ranges of it, the percentage text above the bar and the name of the running stage at the middle of the screen.
 * Both texts are set in a boot font, a 16 by 6 atlas of cells of the characters 32 to 127 whose glyphs sit left aligned in
 * their cell: the thin Accessing Controller Pak prompt font (Font 1 of the menu resource archive), or the built in font of
 * the engine before a ROM has given that one (sys_boot_font.h). Everything here is a plain function of the target size, the
 * fraction and the font, so the video start and the menu overlay place the same bar and text, at any size, with no device.
 * Rectangles and boxes are in pixels from the top left. */

enum {
    SYS_BOOT_FONT_COLUMNS = 16,
    SYS_BOOT_FONT_ROWS = 6,
    SYS_BOOT_FONT_FIRST = 32,
    SYS_BOOT_FONT_COUNT = 96,
    SYS_BOOT_FONT_METRICS_BYTES = 200,
    SYS_BOOT_TEXT_MAX = 64
};

/* A boot font over a borrowed RGBA atlas: the cell size, the inked columns of each character and the inked rows of
 * each glyph inside its cell (bottom is one past the last inked row, a blank glyph has top at or past bottom). */
typedef struct SysBootFont {
    const uint8_t *rgba;
    uint32_t width, height;
    uint32_t cell_w, cell_h;
    int letter_spacing; /* the gap after each glyph, in atlas pixels, from the archive's metrics */
    bool smooth;        /* glyphs with soft edges that take any size, where pixel glyphs take whole multiples */
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    uint8_t ink_top[SYS_BOOT_FONT_COUNT];
    uint8_t ink_bottom[SYS_BOOT_FONT_COUNT];
} SysBootFont;

/* Binds a font to an atlas and its widths. False for an atlas that is not a whole number of 16 by 6 cells, no pixels, or a
 * width past the cell. The pixels stay borrowed. */
static inline bool sys_boot_font_init(SysBootFont *font, const uint8_t *rgba, uint32_t width, uint32_t height,
                                      const uint8_t widths[SYS_BOOT_FONT_COUNT], int letter_spacing) {
    if (!font || !rgba || !widths || width == 0 || height == 0 || width % SYS_BOOT_FONT_COLUMNS != 0 ||
        height % SYS_BOOT_FONT_ROWS != 0)
        return false;
    const uint32_t cell_w = width / SYS_BOOT_FONT_COLUMNS, cell_h = height / SYS_BOOT_FONT_ROWS;
    if (cell_h > 255u)
        return false;
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        if (widths[i] > cell_w)
            return false;
    font->rgba = rgba;
    font->width = width;
    font->height = height;
    font->cell_w = cell_w;
    font->cell_h = cell_h;
    font->letter_spacing = letter_spacing;
    font->smooth = false;
    memcpy(font->widths, widths, SYS_BOOT_FONT_COUNT);
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i) {
        const uint32_t x0 = (i % SYS_BOOT_FONT_COLUMNS) * cell_w, y0 = (i / SYS_BOOT_FONT_COLUMNS) * cell_h;
        uint32_t top = cell_h, bottom = 0;
        for (uint32_t y = 0; y < cell_h; ++y)
            for (uint32_t x = 0; x < widths[i]; ++x)
                if (rgba[((size_t)(y0 + y) * width + x0 + x) * 4u + 3u] != 0) {
                    if (y < top)
                        top = y;
                    if (y + 1u > bottom)
                        bottom = y + 1u;
                }
        font->ink_top[i] = (uint8_t)top;
        font->ink_bottom[i] = (uint8_t)bottom;
    }
    return true;
}

/* One glyph quad: where it lands in target pixels and the part of the atlas it shows (0 to 1). */
typedef struct {
    float x, y, w, h;
    float u0, v0, u1, v1;
} SysBootGlyph;

/* A laid out line: its glyphs and the box its ink covers. */
typedef struct {
    SysBootGlyph glyphs[SYS_BOOT_TEXT_MAX];
    uint32_t count;
    float left, top, right, bottom;
} SysBootText;

/* The advance of a glyph in atlas pixels: its width from the archive's metrics plus the font's letter spacing, as the menu
 * text (ui_text.h) lays a line out. */
static inline float sys_boot_advance(const SysBootFont *font, char c) {
    return (float)font->widths[(unsigned char)c - SYS_BOOT_FONT_FIRST] + (float)font->letter_spacing;
}

/* The atlas rows the ink of a line covers, from *top to one past the last. False for a character outside the atlas or a
 * line with no ink. */
static inline bool sys_boot_ink_rows(const SysBootFont *font, const char *text, uint32_t *top, uint32_t *bottom) {
    *top = font->cell_h;
    *bottom = 0;
    for (; *text; ++text) {
        const unsigned char c = (unsigned char)*text;
        if (c < SYS_BOOT_FONT_FIRST || c >= SYS_BOOT_FONT_FIRST + SYS_BOOT_FONT_COUNT)
            return false;
        const unsigned index = c - SYS_BOOT_FONT_FIRST;
        if (c == ' ' || font->widths[index] == 0 || font->ink_top[index] >= font->ink_bottom[index])
            continue;
        if (font->ink_top[index] < *top)
            *top = font->ink_top[index];
        if (font->ink_bottom[index] > *bottom)
            *bottom = font->ink_bottom[index];
    }
    return *bottom > *top;
}

/* Lays a line out so the box its ink covers is centred on (cx, cy), `ink_h` target pixels tall and no wider than `max_w`
 * (the glyphs shrink together when the line is wider). The ink box is whole pixels at its top and left, so it centres to
 * within half a pixel on each axis. False for an empty line, a character outside the atlas, a line past SYS_BOOT_TEXT_MAX,
 * a line with no ink, or a size that is not above zero. */
static inline bool sys_boot_text_layout(const SysBootFont *font, const char *text, float cx, float cy, float max_w,
                                        float ink_h, SysBootText *out) {
    if (!font || !font->rgba || !text || !out || !(ink_h > 0.0f) || !(max_w > 0.0f))
        return false;
    *out = (SysBootText){0};
    const size_t length = strlen(text);
    uint32_t top = 0, bottom = 0;
    if (length == 0 || length > SYS_BOOT_TEXT_MAX || !sys_boot_ink_rows(font, text, &top, &bottom))
        return false;
    float pen = 0.0f, ink_right = 0.0f;
    for (size_t i = 0; i < length; ++i) {
        const unsigned index = (unsigned char)text[i] - SYS_BOOT_FONT_FIRST;
        if (index >= SYS_BOOT_FONT_COUNT)
            return false;
        if (text[i] != ' ' && font->widths[index] > 0 && font->ink_top[index] < font->ink_bottom[index])
            ink_right = pen + (float)font->widths[index];
        pen += sys_boot_advance(font, text[i]);
    }
    if (!(ink_right > 0.0f))
        return false;
    const float ink_rows = (float)(bottom - top);
    float scale = ink_h / ink_rows;
    if (ink_right * scale > max_w)
        scale = max_w / ink_right;
    const float ink_w = ink_right * scale, height = ink_rows * scale;
    const float left = roundf(cx - ink_w * 0.5f), top_y = roundf(cy - height * 0.5f);
    pen = 0.0f;
    for (size_t i = 0; i < length; ++i) {
        const unsigned index = (unsigned char)text[i] - SYS_BOOT_FONT_FIRST;
        if (text[i] != ' ' && font->widths[index] > 0 && font->ink_top[index] < font->ink_bottom[index]) {
            const unsigned column = index % SYS_BOOT_FONT_COLUMNS, row = index / SYS_BOOT_FONT_COLUMNS;
            const float cell_x = (float)(column * font->cell_w);
            const float cell_y = (float)(row * font->cell_h);
            out->glyphs[out->count++] = (SysBootGlyph){
                .x = left + pen * scale,
                .y = top_y,
                .w = (float)font->widths[index] * scale,
                .h = height,
                .u0 = cell_x / (float)font->width,
                .v0 = (cell_y + (float)top) / (float)font->height,
                .u1 = (cell_x + (float)font->widths[index]) / (float)font->width,
                .v1 = (cell_y + (float)bottom) / (float)font->height,
            };
        }
        pen += sys_boot_advance(font, text[i]);
    }
    out->left = left;
    out->top = top_y;
    out->right = left + ink_w;
    out->bottom = top_y + height;
    return true;
}

/* The stages of the start, in order. The unpack stage is empty on a start that finds the packs installed. */
typedef enum {
    SYS_BOOT_STAGE_VERIFY = 0,
    SYS_BOOT_STAGE_UNPACK,
    SYS_BOOT_STAGE_ASSETS,
    SYS_BOOT_STAGE_SHADERS,
    SYS_BOOT_STAGE_COUNT
} SysBootStage;

/* The prompt of the full bar held after a start that unpacked a ROM. */
#define SYS_BOOT_HOLD_PROMPT "PRESS ANY BUTTON"

/* What the stage is doing, in the capitals of the prompt font. */
static inline const char *sys_boot_stage_label(SysBootStage stage) {
    switch (stage) {
    case SYS_BOOT_STAGE_VERIFY: return "VERIFYING ROM PACKS";
    case SYS_BOOT_STAGE_UNPACK: return "UNPACKING ROM PACKS";
    case SYS_BOOT_STAGE_ASSETS: return "LOADING GAME ASSETS";
    case SYS_BOOT_STAGE_SHADERS: return "PREPARING SHADERS";
    default: return nullptr;
    }
}

/* The range of the one bar each stage fills. The ranges follow each other without a gap from 0.0 to 1.0 and the last
 * stage, preparing shaders, ends the bar. */
typedef struct {
    float start[SYS_BOOT_STAGE_COUNT];
    float end[SYS_BOOT_STAGE_COUNT];
} SysBootPlan;

static inline SysBootPlan sys_boot_plan(bool unpack) {
    static const float with_unpack[SYS_BOOT_STAGE_COUNT + 1] = {0.0f, 0.04f, 0.66f, 0.70f, 1.0f};
    static const float installed[SYS_BOOT_STAGE_COUNT + 1] = {0.0f, 0.10f, 0.10f, 0.20f, 1.0f};
    const float *edges = unpack ? with_unpack : installed;
    SysBootPlan plan;
    for (int i = 0; i < SYS_BOOT_STAGE_COUNT; ++i) {
        plan.start[i] = edges[i];
        plan.end[i] = edges[i + 1];
    }
    return plan;
}

/* The place of a stage's own progress (0.0 to 1.0, held to that) on the one bar. */
static inline float sys_boot_fraction(const SysBootPlan *plan, SysBootStage stage, float local) {
    if (!plan || (unsigned)stage >= SYS_BOOT_STAGE_COUNT)
        return 0.0f;
    return plan->start[stage] + sys_progress_clamp(local) * (plan->end[stage] - plan->start[stage]);
}

/* The whole percent the bar shows: 0 to 100, 100 only when the bar is full. */
static inline int sys_boot_percent(float fraction) {
    const float clamped = sys_progress_clamp(fraction);
    if (clamped >= 1.0f)
        return 100;
    const int percent = (int)(clamped * 100.0f);
    return percent > 99 ? 99 : percent;
}

/* The height the ink of the stage text takes on a target, in pixels. */
static inline float sys_boot_text_height(uint32_t height) {
    return fmaxf((float)height * 0.03f, 6.0f);
}

/* Everything one frame of the bar draws. */
typedef struct {
    SysProgressBar bar;
    int percent;
    char percent_text[8];
    SysBootText percent_glyphs; /* above the bar, centred on it */
    SysBarRect percent_patch;   /* the black behind the percentage, wide enough for every percentage */
    SysBootText stage_glyphs;   /* at the middle of the screen */
    bool has_percent, has_stage;
} SysBootScene;

/* Lays out a frame on a target: the bar of sys_progress_boot_track filled to `fraction`, "NN%" centred above the bar and,
 * for a stage text, the stage centred on the target. The percentage is as tall as the stage text, and in a font of pixel
 * glyphs a whole multiple of its atlas rows so every stroke is scaled alike, with half its height clear above the bar. A
 * target with no room above the bar has no percent. False for a target with no track, no font, or a stage text the font
 * cannot set. */
static inline bool sys_boot_scene(const SysBootFont *font, uint32_t width, uint32_t height, float fraction,
                                  const char *stage_text, SysBootScene *out) {
    if (!font || !out)
        return false;
    *out = (SysBootScene){0};
    const SysBarRect track = sys_progress_boot_track(width, height);
    if (track.width == 0 || track.height == 0)
        return false;
    out->bar = sys_progress_bar(track, fraction);
    out->percent = sys_boot_percent(fraction);
    (void)snprintf(out->percent_text, sizeof out->percent_text, "%d%%", out->percent);
    const float text_h = sys_boot_text_height(height);
    uint32_t top = 0, bottom = 0;
    if (!sys_boot_ink_rows(font, out->percent_text, &top, &bottom))
        return false;
    const float rows = (float)(bottom - top);
    const float percent_h = font->smooth ? text_h : rows * fmaxf(1.0f, roundf(text_h / rows));
    if ((float)track.y >= percent_h * 1.5f) {
        const float cx = (float)track.x + (float)track.width * 0.5f;
        out->has_percent = sys_boot_text_layout(font, out->percent_text, cx, (float)track.y - percent_h,
                                                fminf((float)track.width, percent_h * 7.0f), percent_h,
                                                &out->percent_glyphs);
        if (!out->has_percent)
            return false;
        /* Whole pixels taken outward, and never less than the drop shadow falls. */
        const float pad = fmaxf(percent_h * 0.25f, R_TextShadowOffset((float)height));
        const float left = floorf(cx - percent_h * 4.0f), right = ceilf(cx + percent_h * 4.0f);
        const float above = floorf(out->percent_glyphs.top - pad), below = ceilf(out->percent_glyphs.bottom + pad);
        out->percent_patch = (SysBarRect){.x = (int32_t)left, .y = (int32_t)above,
                                          .width = (uint32_t)(right - left), .height = (uint32_t)(below - above)};
    }
    if (stage_text) {
        out->has_stage = sys_boot_text_layout(font, stage_text, (float)width * 0.5f, (float)height * 0.5f,
                                              (float)width * 0.9f, text_h, &out->stage_glyphs);
        if (!out->has_stage)
            return false;
    }
    return true;
}

#endif
