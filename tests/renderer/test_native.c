/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_native.h"
#include "../test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void fill(uint8_t *texels, uint32_t width, uint32_t height, uint8_t seed) {
    for (size_t i = 0; i < (size_t)width * height * 4u; ++i)
        texels[i] = (uint8_t)(seed + i * 7u);
}

int main(void) {
    R_RegistryClear();
    uint8_t a[4 * 4 * 4];
    uint8_t b[4 * 4 * 4];
    fill(a, 4, 4, 1);
    fill(b, 4, 4, 2);
    const R_TextureHandle ta = R_RegisterTexture(4, 4, a);
    const R_TextureHandle tb = R_RegisterTexture(4, 4, b);
    Test_Check(ta != R_TEXTURE_NONE && tb != R_TEXTURE_NONE && ta != tb, "distinct content, distinct handles");
    uint8_t copy[sizeof(a)];
    memcpy(copy, a, sizeof(a));
    Test_Check(R_RegisterTexture(4, 4, copy) == ta, "equal content registers once");
    Test_Check(R_RegisterTexture(2, 8, copy) != ta, "same bytes with another size is another texture");
    Test_Check(R_RegisterTexture(0, 4, a) == R_TEXTURE_NONE && R_RegisterTexture(4, 4, NULL) == R_TEXTURE_NONE,
               "empty textures refused");
    {
        /* No fixed edge cap (ruling 2143): a strip wider than the old 16384 size class registers. A byte size that
         * overflows size_t is refused before any texel is read. */
        const uint32_t wide = 20000;
        uint8_t *strip = calloc((size_t)wide * 4u, 1);
        Test_Check(strip && R_RegisterTexture(wide, 1, strip) != R_TEXTURE_NONE, "a texture wider than 16384 registers");
        free(strip);
        Test_Check(R_RegisterTexture(UINT32_MAX, UINT32_MAX, a) == R_TEXTURE_NONE, "a size that overflows is refused");
        const R_Scissor wide_scissor = {.enabled = true, .x = 0, .y = 0, .width = 20000, .height = 20000};
        const R_Scissor huge_scissor = {.enabled = true, .x = 8, .y = 0, .width = (uint32_t)INT32_MAX, .height = 4};
        Test_Check(R_ValidateScissor(&wide_scissor), "a scissor larger than 16384 is valid");
        Test_Check(!R_ValidateScissor(&huge_scissor), "a scissor the signed pixel type cannot hold is refused");
    }
    const R_Texture *held = R_TextureFromHandle(ta);
    Test_Check(held && held->width == 4 && held->height == 4 && held->rgba8 != a &&
                   !memcmp(held->rgba8, a, sizeof(a)),
               "registry keeps its own copy of the texels");

    /* No count bound: thousands of textures, each found again by content. */
    enum { MANY = 6000 };
    R_TextureHandle *handles = malloc(MANY * sizeof(*handles));
    Test_Check(handles != NULL, "allocate handle list");
    for (uint32_t i = 0; i < MANY; ++i) {
        uint8_t texels[2 * 2 * 4];
        memset(texels, 0, sizeof(texels));
        memcpy(texels, &i, sizeof(i));
        handles[i] = R_RegisterTexture(2, 2, texels);
        Test_Check(handles[i] != R_TEXTURE_NONE, "register one of many");
    }
    for (uint32_t i = 0; i < MANY; ++i) {
        uint8_t texels[2 * 2 * 4];
        memset(texels, 0, sizeof(texels));
        memcpy(texels, &i, sizeof(i));
        Test_Check(R_RegisterTexture(2, 2, texels) == handles[i], "many textures found again");
    }
    Test_Check(R_RegistryTextureCount() == MANY + 4, "only distinct content is stored");
    free(handles);

    R_MaterialDef def = R_MaterialDefault(ta);
    const R_MaterialHandle m0 = R_RegisterMaterial(&def);
    Test_Check(m0 != R_MATERIAL_NONE && R_RegisterMaterial(&def) == m0, "equal materials register once");
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.depth_write = false;
    const R_MaterialHandle m1 = R_RegisterMaterial(&def);
    Test_Check(m1 != m0 && m1 != R_MATERIAL_NONE, "another blend is another material");
    R_MaterialDef back;
    Test_Check(R_MaterialFromHandle(m1, &back) && back.texture == ta && back.state.blend_mode == R_BLEND_ALPHA &&
                   !back.state.depth_write,
               "material reads back");
    def.state.cull_mode = 9;
    Test_Check(R_RegisterMaterial(&def) == R_MATERIAL_NONE, "bad draw state refused");
    def = R_MaterialDefault(9999999);
    Test_Check(R_RegisterMaterial(&def) == R_MATERIAL_NONE, "unknown texture refused");
    for (uint32_t i = 0; i < 5000; ++i) {
        def = R_MaterialDefault(R_TEXTURE_NONE);
        def.state.alpha_compare = R_ALPHA_COMPARE_THRESHOLD;
        def.state.alpha_cutoff = (float)i / 5000.0f;
        Test_Check(R_RegisterMaterial(&def) != R_MATERIAL_NONE, "register one of many materials");
    }
    Test_Check(R_RegistryMaterialCount() == 5002, "many materials stored");

    /* A draw is validated, deep copied and freed. */
    const R_Vertex vertices[3] = {{{0, 0, 0}, {1, 0, 0, 1}, {0, 0}},
                                  {{1, 0, 0}, {0, 1, 0, 1}, {1, 0}},
                                  {{0, 1, 0}, {0, 0, 1, 1}, {0, 1}}};
    const uint32_t indices[3] = {0, 1, 2};
    R_NativeDraw draw;
    R_NativeDrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = 3;
    draw.indices = indices;
    draw.index_count = 3;
    Test_Check(!R_ValidateNativeDraw(&draw), "a draw without a material is refused");
    draw.material = m0;
    Test_Check(R_ValidateNativeDraw(&draw), "valid draw accepted");
    draw.lit = true;
    Test_Check(!R_ValidateNativeDraw(&draw), "a lit draw needs normals");
    draw.lit = false;
    uint32_t bad_indices[3] = {0, 1, 3};
    draw.indices = bad_indices;
    Test_Check(!R_ValidateNativeDraw(&draw), "index past the vertices refused");
    draw.indices = indices;
    R_NativeDraw *owned = R_NativeDrawClone(&draw);
    Test_Check(owned && owned->vertices != vertices && owned->indices != indices &&
                   !memcmp(owned->vertices, vertices, sizeof(vertices)),
               "clone owns its arrays");
    R_NativeDrawFree(owned);

    /* Quads: one draw, two triangles each, pixel to clip mapping, top left origin. */
    const R_Quad quads[2] = {{.x = 0, .y = 0, .width = 160, .height = 120, .src_x = 0, .src_y = 0, .src_width = 4,
                              .src_height = 4, .color = {1, 1, 1, 1}},
                             {.x = 160, .y = 120, .width = 160, .height = 120, .src_x = 2, .src_y = 2,
                              .src_width = 2, .src_height = 2, .color = {1, 0, 0, 1}}};
    R_NativeDraw *q = R_NativeDrawFromQuads(quads, 2, m0, 320.0f, 240.0f, &(R_Scissor){0, 0, 100, 100, true});
    Test_Check(q && q->vertex_count == 8 && q->index_count == 12 && q->scissor.enabled && q->ref_width == 320.0f,
               "quads build one draw");
    Test_Check(fabsf(q->vertices[0].position[0] + 1.0f) < 1e-6f && fabsf(q->vertices[0].position[1] - 1.0f) < 1e-6f &&
                   fabsf(q->vertices[2].position[0]) < 1e-6f && fabsf(q->vertices[2].position[1]) < 1e-6f,
               "quad corners map to clip space");
    Test_Check(fabsf(q->vertices[4].uv[0] - 0.5f) < 1e-6f && fabsf(q->vertices[6].uv[1] - 1.0f) < 1e-6f,
               "quad source texels map to uv");
    Test_Check(R_ValidateNativeDraw(q), "quad draw is valid");
    R_NativeDrawFree(q);
    Test_Check(R_NativeDrawFromQuads(quads, 0, m0, 320.0f, 240.0f, NULL) == NULL, "no quads is refused");

    float x[16], y[16], out[16];
    R_MatrixIdentity(x);
    R_MatrixIdentity(y);
    x[12] = 3.0f;
    y[0] = 2.0f;
    R_MatrixMultiply(out, x, y);
    Test_Check(out[0] == 2.0f && out[12] == 3.0f, "matrices multiply column major");

    R_RegistryClear();
    Test_Check(R_RegistryTextureCount() == 0 && R_TextureFromHandle(ta) == NULL, "clear drops the registry");
    return 0;
}
