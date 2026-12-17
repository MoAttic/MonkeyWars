/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_UI_H
#define R_UI_H
#include "r_public.h"

/* Pixel coordinates start at the top-left of the viewport. Quads use the
 * identity view-projection matrix: this builder produces a standalone UI mesh.
 * Later quads receive closer depth, so draw order works with opaque paints. */
typedef struct {
    float x, y, width, height;
} R_UIRect;
typedef struct {
    float rgba[4];
    uint32_t wrap_u, wrap_v, filter, alpha_mode;
    float alpha_cutoff;
} R_UIPaint;
typedef struct {
    uint32_t codepoint;
    uint32_t atlas_x, atlas_y, width, height;
    float advance, bearing_x, bearing_y;
} R_UIGlyph;
/* Lookup must be pure for an immutable font. It returns the exact glyph and
 * atlas image chosen by style_index; missing glyphs return false. */
typedef bool (*R_UIGlyphLookup)(const void *context, uint32_t codepoint, uint32_t style_index,
                                R_UIGlyph *glyph, uint32_t *image_index);
typedef struct {
    float line_height, baseline_from_top, letter_spacing;
    const void *context;
    R_UIGlyphLookup lookup;
} R_UIFont;
typedef struct {
    R_Vertex *vertices;
    size_t vertex_capacity;
    uint32_t *indices;
    size_t index_capacity;
    R_Material *materials;
    size_t material_capacity;
    R_Batch *batches;
    size_t batch_capacity;
} R_UIBuffers;
typedef struct {
    R_Mesh mesh;
    R_UIBuffers buffers;
    float viewport_width, viewport_height;
} R_UIBuilder;

/* Caller owns all output arrays and immutable RGBA8 images. A failed append
 * leaves the builder counts and existing batches unchanged. */
bool R_UIBegin(R_UIBuilder *builder, const R_UIBuffers *buffers, const R_Texture *images,
               size_t image_count, float viewport_width, float viewport_height);
bool R_UIAddQuad(R_UIBuilder *builder, uint32_t image_index, R_UIRect destination,
                 R_UIRect source_pixels, const R_UIPaint *paint);
bool R_UIAddGradientQuad(R_UIBuilder *builder, R_UIRect destination, const float rgba_tl[4],
                         const float rgba_tr[4], const float rgba_br[4], const float rgba_bl[4],
                         const R_UIPaint *paint);
bool R_UIMeasureText(const R_UIFont *font, uint32_t style_index, const char *utf8, float scale_x,
                     float scale_y, float *out_width, float *out_height);
bool R_UIAddTextScaled(R_UIBuilder *builder, const R_UIFont *font, uint32_t style_index,
                       const char *utf8, float x, float top, float scale_x, float scale_y,
                       const R_UIPaint *paint);
bool R_UIAddText(R_UIBuilder *builder, const R_UIFont *font, uint32_t style_index, const char *utf8,
                 float x, float top, const R_UIPaint *paint);
bool R_UIFinish(const R_UIBuilder *builder, R_Mesh *mesh);
#endif
