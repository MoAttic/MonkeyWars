/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui_submit.h"
#include "ui_image.h"
#include "renderer/r_glyph.h"
#include "renderer/r_queue.h"
#include "renderer/r_render.h"
#include <stdlib.h>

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
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.combiner_mode = R_COMBINER_MODULATE;
    def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    R_Quad quad = {.x = x, .y = y, .width = w, .height = h, .src_width = (float)width, .src_height = (float)height};
    for (unsigned i = 0; i < 4; ++i)
        quad.color[i] = (float)((rgba >> (24u - i * 8u)) & 255u) / 255.0f;
    if (material != R_MATERIAL_NONE)
        R_QueueUI(R_RenderSubmitQuads(&quad, 1, material, view_w, view_h, NULL));
}
