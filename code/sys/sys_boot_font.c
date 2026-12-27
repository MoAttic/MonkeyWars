/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file sys_boot_font.c
 * @brief The prompt font and the default font of the loading bar, held from the first frame of the start, before any pack is
 *        mounted.
 */
#include "sys_boot_font.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/font.h"
#include "motech/status.h"
#include "sys_prepack.h"

static SysBootFont boot_font;
static uint8_t *boot_pixels;
static bool boot_ready;

static SysBootFont default_font;
static uint8_t *default_pixels;
static bool default_ready;

/* The prompt font was shown, so no later frame goes back to the default font. */
static bool prompt_shown;

/** The height of a capital of the default font over its pixel size. */
#define DEFAULT_CAPITAL 0.7f
enum { DEFAULT_INK_MIN = 8, DEFAULT_INK_MAX = 64 };

/** The cells of the default atlas. */
typedef struct DefaultCell {
    float size;        /* the pixel size of the font */
    uint32_t w, h;     /* the size of a cell in pixels */
    uint32_t overhang; /* the most columns of ink outside the advance, on either side */
    float baseline;    /* the row of the baseline in the cell */
} DefaultCell;

bool Sys_BootFontSet(const uint8_t *rgba, uint32_t width, uint32_t height, const uint8_t metrics[SYS_BOOT_FONT_METRICS_BYTES]) {
    if (!rgba || !metrics || width == 0 || height == 0 || width > 4096 || height > 4096)
        return false;
    /* The widths are signed in the archive: a glyph with no width has no ink. */
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        widths[i] = metrics[i] <= INT8_MAX ? metrics[i] : 0;
    const unsigned raw_spacing = (unsigned)metrics[192] | ((unsigned)metrics[193] << 8u);
    const int spacing = (int16_t)(uint16_t)raw_spacing;
    const size_t bytes = (size_t)width * height * 4u;
    uint8_t *copy = malloc(bytes);
    if (!copy)
        return false;
    memcpy(copy, rgba, bytes);
    SysBootFont next;
    if (!sys_boot_font_init(&next, copy, width, height, widths, spacing)) {
        free(copy);
        return false;
    }
    free(boot_pixels);
    boot_pixels = copy;
    boot_font = next;
    boot_ready = true;
    return true;
}

const SysBootFont *Sys_BootFontGet(void) {
    return boot_ready ? &boot_font : nullptr;
}

/**
 * Sizes the cells so the widest glyph has clear columns after it.
 * @param size the pixel size of the font
 * @param out receives the cells
 * @return false when the font refuses a glyph
 */
static bool default_cell(float size, DefaultCell *out) {
    unsigned widest = 0;
    for (uint32_t c = MOTECH_FONT_FIRST; c <= MOTECH_FONT_LAST; ++c) {
        MoTechFontGlyph glyph;
        if (motech_font_glyph(c, &glyph) != MOTECH_OK)
            return false;
        if (glyph.advance > widest)
            widest = glyph.advance;
    }
    const uint32_t overhang = (uint32_t)ceilf(size * 0.1f) + 1u;
    *out = (DefaultCell){.size = size,
                         .w = (uint32_t)ceilf((float)widest * size / (float)MOTECH_FONT_UNITS_PER_EM) + 2u * overhang + 1u,
                         .h = (uint32_t)ceilf(motech_font_line_height(size)) + 2u,
                         .overhang = overhang,
                         .baseline = 1.0f + roundf(motech_font_ascent(size))};
    return true;
}

static int imin(int a, int b) {
    return a < b ? a : b;
}

static int imax(int a, int b) {
    return a > b ? a : b;
}

/** One glyph of the default font before it goes to its cell: its alpha, and the columns it takes. */
typedef struct DefaultGlyph {
    uint8_t alpha[UINT8_MAX][UINT8_MAX];
    int left, right;
} DefaultGlyph;

/**
 * Draws one glyph with its pen past the overhang. Ink left of the pen or past the advance widens the columns it takes.
 * @param cells the cells, no larger than the alpha of a glyph
 * @param c the character
 * @param out receives the glyph
 * @return false when the font refuses the glyph
 */
static bool default_glyph(const DefaultCell *cells, char c, DefaultGlyph *out) {
    const char text[2] = {c, '\0'};
    const MoTechFontPen pen = {.size = cells->size, .x = (float)cells->overhang, .baseline_y = cells->baseline};
    MoTechFontGlyph glyph;
    MoTechFontQuad quad = {0};
    size_t count = 0;
    if (motech_font_glyph((unsigned char)c, &glyph) != MOTECH_OK ||
        motech_font_layout(text, pen, &quad, 1, &count) != MOTECH_OK)
        return false;
    memset(out->alpha, 0, sizeof out->alpha);
    out->left = (int)cells->overhang;
    out->right = out->left + (int)lroundf((float)glyph.advance * cells->size / (float)MOTECH_FONT_UNITS_PER_EM);
    if (count == 0)
        return true; /* a space has no ink */
    const float range = motech_font_sdf_range(cells->size);
    const int x0 = imax(0, (int)floorf(quad.x0)), x1 = imin((int)cells->w - 1, (int)ceilf(quad.x1));
    const int y0 = imax(0, (int)floorf(quad.y0)), y1 = imin((int)cells->h, (int)ceilf(quad.y1));
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const float coverage = Sys_PrepackGlyphCoverage(&quad, (float)x + 0.5f, (float)y + 0.5f, range);
            out->alpha[y][x] = (uint8_t)lroundf(255.0f * coverage);
            if (out->alpha[y][x] > 0) {
                out->left = imin(out->left, x);
                out->right = imax(out->right, x + 1);
            }
        }
    return true;
}

/** A white atlas whose alpha the glyphs fill in. */
typedef struct DefaultAtlas {
    uint8_t *rgba;
    size_t bytes, pitch; /* the size of the atlas in bytes and of one row in pixels */
} DefaultAtlas;

/** Copies the columns a glyph takes to the left edge of the cell that starts at pixel (x0, y0) of the atlas. */
static void default_cell_fill(const DefaultAtlas *atlas, const DefaultCell *cells, const DefaultGlyph *glyph, size_t x0,
                              size_t y0) {
    for (uint32_t y = 0; y < cells->h; ++y)
        for (int x = glyph->left; x < glyph->right; ++x) {
            const size_t at = ((y0 + y) * atlas->pitch + x0 + (size_t)(x - glyph->left)) * 4u + 3u;
            if (at < atlas->bytes)
                atlas->rgba[at] = glyph->alpha[y][x];
        }
}

bool Sys_BootFontDefault(float ink_h) {
    const float ink = fminf(fmaxf(ink_h, (float)DEFAULT_INK_MIN), (float)DEFAULT_INK_MAX);
    DefaultCell cells;
    if (!default_cell(ink / DEFAULT_CAPITAL, &cells) || cells.w > UINT8_MAX || cells.h > UINT8_MAX)
        return false;
    const uint32_t width = cells.w * SYS_BOOT_FONT_COLUMNS, height = cells.h * SYS_BOOT_FONT_ROWS;
    const size_t bytes = (size_t)width * height * 4u;
    uint8_t *atlas = malloc(bytes);
    if (!atlas)
        return false;
    /* White under the clear pixels too, so a filtered edge has no dark fringe. */
    memset(atlas, 255, bytes);
    for (size_t at = 3; at < bytes; at += 4)
        atlas[at] = 0;
    const DefaultAtlas target = {.rgba = atlas, .bytes = bytes, .pitch = width};
    static DefaultGlyph glyph;
    uint8_t widths[SYS_BOOT_FONT_COUNT] = {0};
    bool ok = true;
    for (unsigned i = 0; ok && i < MOTECH_FONT_GLYPH_COUNT; ++i) {
        ok = default_glyph(&cells, (char)(MOTECH_FONT_FIRST + i), &glyph);
        if (ok) {
            widths[i] = (uint8_t)(glyph.right - glyph.left);
            default_cell_fill(&target, &cells, &glyph, (size_t)(i % SYS_BOOT_FONT_COLUMNS) * cells.w,
                              (size_t)(i / SYS_BOOT_FONT_COLUMNS) * cells.h);
        }
    }
    SysBootFont next;
    if (!ok || !sys_boot_font_init(&next, atlas, width, height, widths, 0)) {
        free(atlas);
        return false;
    }
    next.smooth = true;
    free(default_pixels);
    default_pixels = atlas;
    default_font = next;
    default_ready = true;
    return true;
}

const SysBootFont *Sys_BootFontAt(float fraction) {
    if (boot_ready && (prompt_shown || !default_ready || fraction >= SYS_BOOT_FONT_SWAP)) {
        prompt_shown = true;
        return &boot_font;
    }
    return default_ready ? &default_font : nullptr;
}

void Sys_BootFontRelease(void) {
    free(default_pixels);
    default_pixels = nullptr;
    default_font = (SysBootFont){0};
    default_ready = false;
    prompt_shown = false;
    free(boot_pixels);
    boot_pixels = nullptr;
    boot_font = (SysBootFont){0};
    boot_ready = false;
}
