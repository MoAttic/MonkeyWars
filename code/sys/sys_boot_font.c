/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file sys_boot_font.c
 * @brief The menu font of the ROM and the default font of the loading bar, held from the first frame of the start, before any pack is
 *        mounted.
 */
#include "sys_boot_font.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/font.h"
#include "motech/status.h"
#include "renderer/r_glyph_atlas.h"
#include "sys_prepack.h"

static SysBootFont boot_font;
static uint8_t *boot_pixels;
static bool boot_ready;

static SysBootFont default_font;
static uint8_t *default_pixels;
static bool default_ready;

/** The height of a capital of the default font over its pixel size. */
#define DEFAULT_CAPITAL 0.7f
enum { DEFAULT_INK_MIN = 8, DEFAULT_INK_MAX = 64 };
/** The rows of a cell of the default atlas are a multiple of this, so its smaller levels halve to whole rows. */
enum { DEFAULT_ROW_STEP = 8 };

/** The cells of the default atlas. */
typedef struct DefaultCell {
    float size;        /* the pixel size of the font */
    uint32_t w, h;     /* the size of a cell in pixels */
    uint32_t gutter;   /* the clear pixels on each side of a cell */
    uint32_t overhang; /* the most columns of ink outside the advance, on either side */
    float baseline;    /* the row of the baseline in the cell */
} DefaultCell;

/**
 * Finds the gutter that keeps two cells apart at the least size the loading text is drawn at.
 * @param capital The height of a capital in the atlas, in pixels.
 * @return The clear pixels on each side of a cell, a power of two.
 */
static uint32_t gutter_for(float capital) {
    uint32_t gutter = R_GLYPH_GUTTER;
    while ((float)(gutter * SYS_BOOT_CAPITAL_LEAST) < capital)
        gutter *= 2u;
    return gutter;
}

bool Sys_BootFontSet(const uint8_t *rgba, uint32_t width, uint32_t height, const uint8_t widths[SYS_BOOT_FONT_COUNT]) {
    if (!rgba || !widths)
        return false;
    if (width == 0 || height == 0)
        return false;
    if (width > 4096 || height > 4096)
        return false;
    uint8_t spaced[SYS_BOOT_FONT_COUNT];
    memcpy(spaced, widths, SYS_BOOT_FONT_COUNT);
    spaced[0] = SYS_BOOT_HUD_SPACE;
    /* No capital is taller than its cell. */
    const R_GlyphGrid grid = {.columns = SYS_BOOT_FONT_COLUMNS, .rows = SYS_BOOT_FONT_ROWS,
                              .gutter = gutter_for((float)height / (float)SYS_BOOT_FONT_ROWS)};
    R_GlyphAtlas atlas;
    if (R_GlyphAtlasPad(rgba, width, height, grid, &atlas) != MOTECH_OK)
        return false;
    sys_boot_font_neutral(atlas.rgba, (size_t)atlas.width * atlas.height);
    SysBootFont next;
    if (!sys_boot_font_init(&next, atlas.rgba, atlas.width, atlas.height, grid.gutter, spaced, SYS_BOOT_HUD_SPACING)) {
        free(atlas.rgba);
        return false;
    }
    next.smooth = true;
    free(boot_pixels);
    boot_pixels = atlas.rgba;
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
    const uint32_t overhang = (uint32_t)(ceilf(size * 0.1f)) + 1u;
    const uint32_t rows = (uint32_t)(ceilf(motech_font_line_height(size))) + 2u;
    *out = (DefaultCell){.size = size,
                         .w = (uint32_t)(ceilf((float)widest * size / (float)MOTECH_FONT_UNITS_PER_EM)) + 2u * overhang + 1u,
                         .h = (rows + DEFAULT_ROW_STEP - 1u) / DEFAULT_ROW_STEP * DEFAULT_ROW_STEP,
                         .gutter = gutter_for(size * DEFAULT_CAPITAL),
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
    const int x0 = imax(0, (int)(floorf(quad.x0))), x1 = imin((int)cells->w - 1, (int)(ceilf(quad.x1)));
    const int y0 = imax(0, (int)(floorf(quad.y0))), y1 = imin((int)cells->h, (int)(ceilf(quad.y1)));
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
    const uint32_t pitch_w = cells.w + 2u * cells.gutter, pitch_h = cells.h + 2u * cells.gutter;
    const uint32_t width = pitch_w * SYS_BOOT_FONT_COLUMNS, height = pitch_h * SYS_BOOT_FONT_ROWS;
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
            default_cell_fill(&target, &cells, &glyph, (size_t)(i % SYS_BOOT_FONT_COLUMNS) * pitch_w + cells.gutter,
                              (size_t)(i / SYS_BOOT_FONT_COLUMNS) * pitch_h + cells.gutter);
        }
    }
    SysBootFont next;
    if (!ok || !sys_boot_font_init(&next, atlas, width, height, cells.gutter, widths, 0)) {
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

const SysBootFont *Sys_BootFontBuiltin(void) {
    return default_ready ? &default_font : nullptr;
}

const SysBootFont *Sys_BootFontNow(void) {
    if (boot_ready)
        return &boot_font;
    return default_ready ? &default_font : nullptr;
}

void Sys_BootFontRelease(void) {
    free(default_pixels);
    default_pixels = nullptr;
    default_font = (SysBootFont){0};
    default_ready = false;
    free(boot_pixels);
    boot_pixels = nullptr;
    boot_font = (SysBootFont){0};
    boot_ready = false;
}
