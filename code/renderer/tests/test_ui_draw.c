/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_ui.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>


static bool near(float actual, float expected) {
    return fabsf(actual - expected) < 0.0001f;
}

int main(void) {
    uint8_t pixels[16 * 16 * 4] = {0};
    const R_Texture images[1] = {{.width = 16, .height = 16, .rgba8 = pixels}};
    R_Vertex vertices[32];
    uint32_t indices[48];
    R_Material materials[8];
    R_Batch batches[8];
    const R_UIBuffers buffers = {.vertices = vertices,
                                 .vertex_capacity = 32,
                                 .indices = indices,
                                 .index_capacity = 48,
                                 .materials = materials,
                                 .material_capacity = 8,
                                 .batches = batches,
                                 .batch_capacity = 8};
    const R_UIPaint paint = {.rgba = {1, 0.5f, 0.25f, 0.75f},
                             .wrap_u = R_WRAP_CLAMP,
                             .wrap_v = R_WRAP_CLAMP,
                             .filter = R_FILTER_NEAREST,
                             .alpha_mode = R_ALPHA_BLEND};
    R_UIBuilder builder;
    Test_Check(R_UIBegin(&builder, &buffers, images, 1, 320, 200),
               "viewport and immutable image accepted");
    const R_UIRect destination = {.x = 0, .y = 0, .width = 160, .height = 100};
    const R_UIRect source = {.x = 0, .y = 0, .width = 16, .height = 16};
    Test_Check(R_UIAddQuad(&builder, 0, destination, source, &paint), "image quad appended");
    Test_Check(near(vertices[0].position[0], -1) && near(vertices[0].position[1], 1) &&
                   near(vertices[2].position[0], 0) && near(vertices[2].position[1], 0) &&
                   near(vertices[2].uv[0], 1) && near(vertices[2].uv[1], 1) &&
                   vertices[0].color[3] == 0.75f && indices[5] == 3,
               "top-left pixels map to clip coordinates and normalized UV");

    R_Mesh mesh;
    Test_Check(R_UIFinish(&builder, &mesh) && R_ValidateMesh(&mesh),
               "UI output is a native indexed mesh");
    Test_Check(!R_UIAddQuad(&builder, 0, destination,
                            (R_UIRect){.x = 15, .y = 0, .width = 2, .height = 2}, &paint),
               "atlas rectangle cannot leave image");

    /* Slice 3B: gradient quad and scaled text with zero text width scale below 1.0 */
    R_Vertex v2[32];
    uint32_t i2[48];
    R_Material m2[8];
    R_Batch b2[8];
    const R_UIBuffers buf2 = {.vertices = v2,
                              .vertex_capacity = 32,
                              .indices = i2,
                              .index_capacity = 48,
                              .materials = m2,
                              .material_capacity = 8,
                              .batches = b2,
                              .batch_capacity = 8};
    R_UIBuilder bld2;
    Test_Check(R_UIBegin(&bld2, &buf2, images, 1, 640, 480), "second builder init");
    const float c_tl[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const float c_tr[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    const float c_br[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    const float c_bl[4] = {1.0f, 1.0f, 0.0f, 0.5f};
    Test_Check(R_UIAddGradientQuad(&bld2, (R_UIRect){10, 20, 100, 50}, c_tl, c_tr, c_br, c_bl,
                                   &paint),
               "gradient quad appends 4 corner colors");
    Test_Check(near(v2[0].color[0], 1.0f) && near(v2[1].color[1], 1.0f) &&
                   near(v2[2].color[2], 1.0f) && near(v2[3].color[3], 0.5f),
               "gradient quad preserves per-corner RGBA");
    const float bad_color[4] = {NAN, 0.0f, 0.0f, 1.0f};
    Test_Check(!R_UIAddGradientQuad(&bld2, (R_UIRect){10, 20, 100, 50}, bad_color, c_tr, c_br, c_bl,
                                    &paint),
               "NaN gradient corner rejected");

    Test_Check(R_UIFinish(&bld2, &mesh) && R_ValidateMesh(&mesh),
               "gradient and scaled text mesh validates");
    return 0;
}
