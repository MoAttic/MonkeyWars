/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_submit.h"
#include "ui_image.h"
#include "renderer/r_glyph.h"
#include "renderer/r_queue.h"
#include "renderer/r_render.h"
#include <stdlib.h>

static void submit_tile(R_TextureHandle texture, R_Quad quad, uint32_t rgba, float view_w, float view_h) {
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.combiner_mode = R_COMBINER_MODULATE;
    def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        abort();
    for (unsigned i = 0; i < 4; ++i)
        quad.color[i] = (float)((rgba >> (24u - i * 8u)) & 255u) / 255.0f;
    R_QueueUI(R_RenderSubmitQuads(&quad, 1, material, view_w, view_h, NULL));
}

/* Sprite 520 supplies coverage only. Keep the texture independent of the player's
 * tint and fade, and crop both geometry and samples at the panel boundary. */
void UI_DrawFlashTile(const uint8_t *coverage, int width, int height, float x, float y,
                      const HudCorner *corner, uint32_t tint, float ref_w, float ref_h) {
    if (!coverage || !corner || width <= 0 || height <= 0 || !(corner->sx > 0 && corner->sy > 0) ||
        !(ref_w > 0 && ref_h > 0) || (size_t)width > SIZE_MAX / 4 / (size_t)height)
        abort();
    const float left = x < corner->left ? corner->left : x;
    const float top = y < corner->top ? corner->top : y;
    float right = x + (float)width * corner->sx, bottom = y + (float)height * corner->sy;
    if (right > corner->right)
        right = corner->right;
    if (bottom > corner->bottom)
        bottom = corner->bottom;
    if (right <= left || bottom <= top || !(tint & 255u))
        return;

    const size_t count = (size_t)width * (size_t)height;
    uint8_t *data = malloc(count * 4);
    if (!data)
        abort();
    for (size_t i = 0; i < count; ++i) {
        const unsigned pair = coverage[i / 2];
        data[4 * i] = data[4 * i + 1] = data[4 * i + 2] = 255;
        data[4 * i + 3] = (uint8_t)((i & 1u ? pair & 15u : pair >> 4u) * 17u);
    }
    const R_TextureHandle texture = R_RegisterTexture((uint32_t)width, (uint32_t)height, data);
    free(data);
    if (texture == R_TEXTURE_NONE)
        abort();
    R_Quad quad = {.x = left, .y = top, .width = right - left, .height = bottom - top,
                   .src_x = (left - x) / corner->sx, .src_y = (top - y) / corner->sy,
                   .src_width = (right - left) / corner->sx, .src_height = (bottom - top) / corner->sy};
    submit_tile(texture, quad, tint, ref_w, ref_h);
}

/* Registration copies the pixels before the caller releases the resource. The frame owns only draw ids. */
void UI_DrawTile(const uint8_t *pixels, const uint8_t *opacity, int width, int height,
                 float x, float y, float w, float h, uint32_t rgba, float view_w, float view_h) {
    if (!pixels || width <= 0 || height <= 0 || w <= 0 || h <= 0 || !(rgba & 255u))
        return;
    if (!opacity) {
        const R_Glyph glyph = {.texels = pixels, .width = width, .height = height,
                               .x = x, .y = y, .w = w, .h = h, .rgba = rgba,
                               .ref_width = view_w, .ref_height = view_h};
        R_QueueUI(R_GlyphSubmit(&glyph));
        return;
    }
    uint8_t *data = UI_ImageComposeMasked(pixels, opacity, width, height);
    if (!data)
        return;
    const R_TextureHandle texture = R_RegisterTexture((uint32_t)width, (uint32_t)height, data);
    free(data);
    if (texture == R_TEXTURE_NONE)
        return;
    R_Quad quad = {.x = x, .y = y, .width = w, .height = h, .src_width = (float)width, .src_height = (float)height};
    submit_tile(texture, quad, rgba, view_w, view_h);
}
