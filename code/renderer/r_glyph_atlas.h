/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_GLYPH_ATLAS_H
#define R_GLYPH_ATLAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"

/* The atlas of a font whose glyphs are drawn filtered: a grid of cells of one size, each with a gutter of clear texels on
 * all four sides. A filtered sample blends the texels around it, and a smaller level of the image blends more of them, so
 * without the gutter the edge of a glyph shows the glyph of the next cell. The two gutters between a pair of cells keep
 * them apart down to a picture of 1 / gutter of the size of the atlas, when the gutter is a power of two. */

/** The least gutter of a cell in texels: it holds for text drawn at a quarter of its atlas size or larger. */
constexpr uint32_t R_GLYPH_GUTTER = 4;

/** The largest side of an atlas before its gutters. */
constexpr uint32_t R_GLYPH_ATLAS_SIDE_MAX = 16384;

/** The cells of an atlas and the clear texels on each side of a cell. */
typedef struct R_GlyphGrid {
    uint32_t columns, rows;
    uint32_t gutter;
} R_GlyphGrid;

/** An atlas with gutters. The holder frees the pixels. */
typedef struct R_GlyphAtlas {
    uint8_t *rgba;
    uint32_t width, height;
} R_GlyphAtlas;

/**
 * Finds the row or column of the plain atlas that one of the padded atlas shows. One in a gutter shows the nearest of its
 * own cell.
 * @param at The row or column of the padded atlas.
 * @param cell The height or width of a cell.
 * @param gutter The gutter.
 * @param inside Receives whether it is in the cell and not in its gutter.
 * @return The row or column of the plain atlas.
 */
static inline uint32_t R_GlyphAtlasSource(uint32_t at, uint32_t cell, uint32_t gutter, bool *inside) {
    const uint32_t pitch = cell + 2u * gutter, first = at / pitch * cell, within = at % pitch;
    *inside = within >= gutter && within < gutter + cell;
    if (within < gutter)
        return first;
    return first + (*inside ? within - gutter : cell - 1u);
}

/**
 * Tells whether one side of a plain atlas is a whole number of cells.
 * @param side The side in texels.
 * @param cells The cells along it, above 0.
 * @return True for a side from 1 to R_GLYPH_ATLAS_SIDE_MAX that the cells divide.
 */
static inline bool R_GlyphAtlasSideOk(uint32_t side, uint32_t cells) {
    if (side == 0 || side > R_GLYPH_ATLAS_SIDE_MAX)
        return false;
    return side % cells == 0;
}

/**
 * Copies one row of a plain atlas with the gutters of its columns.
 * @param from The row of the plain atlas.
 * @param cell The width of a cell.
 * @param gutter The gutter.
 * @param clear Whether the row itself is one of a gutter.
 * @param to Receives the row.
 * @param width The width of the padded atlas in texels.
 */
static inline void R_GlyphAtlasPadRow(const uint8_t *from, uint32_t cell, uint32_t gutter, bool clear, uint8_t *to,
                                      uint32_t width) {
    for (uint32_t x = 0; x < width; ++x) {
        bool inside;
        const uint8_t *texel = from + (size_t)R_GlyphAtlasSource(x, cell, gutter, &inside) * 4u;
        memcpy(to + (size_t)x * 4u, texel, 4u);
        if (clear || !inside)
            to[(size_t)x * 4u + 3u] = 0;
    }
}

/**
 * Copies a plain atlas into one with a gutter around every cell. A gutter texel is clear and has the colour of the nearest
 * texel of its cell, so a filtered edge gets no dark fringe.
 * @param rgba The plain atlas, a grid of cells side by side.
 * @param width Its width in texels.
 * @param height Its height in texels.
 * @param grid The cells and the gutter, none of them 0.
 * @param out Receives the atlas, whose pixels the caller frees. Nothing is written on failure.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, MOTECH_ERR_FORMAT for a size that is no whole number of
 *         cells or past R_GLYPH_ATLAS_SIDE_MAX, or MOTECH_ERR_NOMEM.
 */
static inline int R_GlyphAtlasPad(const uint8_t *rgba, uint32_t width, uint32_t height, R_GlyphGrid grid,
                                  R_GlyphAtlas *out) {
    if (!rgba || !out)
        return MOTECH_ERR_INVALID;
    if (grid.columns == 0 || grid.rows == 0 || grid.gutter == 0)
        return MOTECH_ERR_INVALID;
    if (!R_GlyphAtlasSideOk(width, grid.columns) || !R_GlyphAtlasSideOk(height, grid.rows))
        return MOTECH_ERR_FORMAT;
    const uint32_t padded_w = width + 2u * grid.gutter * grid.columns, padded_h = height + 2u * grid.gutter * grid.rows;
    uint8_t *pixels = malloc((size_t)padded_w * padded_h * 4u);
    if (!pixels)
        return MOTECH_ERR_NOMEM;
    for (uint32_t y = 0; y < padded_h; ++y) {
        bool inside;
        const size_t from = R_GlyphAtlasSource(y, height / grid.rows, grid.gutter, &inside);
        R_GlyphAtlasPadRow(rgba + from * width * 4u, width / grid.columns, grid.gutter, !inside,
                           pixels + (size_t)y * padded_w * 4u, padded_w);
    }
    *out = (R_GlyphAtlas){.rgba = pixels, .width = padded_w, .height = padded_h};
    return MOTECH_OK;
}

#endif
