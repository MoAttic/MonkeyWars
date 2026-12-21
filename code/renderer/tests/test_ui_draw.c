/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_ui.h"
#include "../test_check.h"
#include <math.h>
#include <stdint.h>

static bool lookup(const void *context, uint32_t codepoint, uint32_t style_index, R_UIGlyph *glyph,
                   uint32_t *image_index) {
    (void)context;
    if (style_index != 2)
        return false;
    *image_index = 0;
    if (codepoint == 'A') {
        *glyph = (R_UIGlyph){.codepoint = codepoint,
                             .atlas_x = 0,
                             .atlas_y = 0,
                             .width = 5,
                             .height = 7,
                             .advance = 5,
                             .bearing_x = 1,
                             .bearing_y = -7};
        return true;
    }
    if (codepoint == 'B') {
        *glyph = (R_UIGlyph){.codepoint = codepoint,
                             .atlas_x = 5,
                             .atlas_y = 0,
                             .width = 4,
                             .height = 7,
                             .advance = 4,
                             .bearing_y = -7};
        return true;
    }
    if (codepoint == 0xe9) {
        *glyph = (R_UIGlyph){.codepoint = codepoint,
                             .atlas_x = 9,
                             .atlas_y = 0,
                             .width = 4,
                             .height = 7,
                             .advance = 4,
                             .bearing_y = -7};
        return true;
    }
    return false;
}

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

    const R_UIFont font = {
        .line_height = 10, .baseline_from_top = 9, .letter_spacing = -2, .lookup = lookup};
    Test_Check(R_UIAddText(&builder, &font, 2, "AB", 10, 20, &paint),
               "text uses exact style glyphs");
    Test_Check(builder.mesh.vertex_count == 12 && builder.mesh.index_count == 18 &&
                   builder.mesh.material_count == 1 && builder.mesh.batch_count == 1 &&
                   batches[0].index_count == 18,
               "matching image and style share material and batch");
    Test_Check(near(vertices[4].position[0], 2.0f * 11.0f / 320.0f - 1.0f) &&
                   near(vertices[4].position[1], 1.0f - 2.0f * 22.0f / 200.0f) &&
                   near(vertices[8].position[0], 2.0f * 13.0f / 320.0f - 1.0f) &&
                   near(vertices[8].uv[0], 5.0f / 16.0f) &&
                   vertices[8].position[2] < vertices[4].position[2] &&
                   vertices[4].position[2] < vertices[0].position[2],
               "baseline bearings spacing and front-to-back UI order are exact");

    const size_t before_vertices = builder.mesh.vertex_count;
    const size_t before_indices = builder.mesh.index_count;
    Test_Check(!R_UIAddText(&builder, &font, 2, "AX", 10, 20, &paint) &&
                   builder.mesh.vertex_count == before_vertices &&
                   builder.mesh.index_count == before_indices && batches[0].index_count == 18,
               "missing glyph fails without partial draw");
    Test_Check(!R_UIAddText(&builder, &font, 2, "\xC0\xAF", 10, 20, &paint) &&
                   builder.mesh.vertex_count == before_vertices,
               "invalid UTF-8 is rejected");
    Test_Check(R_UIAddText(&builder, &font, 2, "\xC3\xA9", 10, 20, &paint),
               "non-ASCII UTF-8 selects its exact codepoint");
    Test_Check(R_UIAddText(&builder, &font, 2, "A\nB", 10, 20, &paint),
               "newline uses source line height");
    Test_Check(near(vertices[20].position[1], 1.0f - 2.0f * 32.0f / 200.0f),
               "second line top includes exact baseline and bearing");

    R_Mesh mesh;
    Test_Check(R_UIFinish(&builder, &mesh) && R_ValidateMesh(&mesh),
               "UI output is a native indexed mesh");
    Test_Check(!R_UIAddQuad(&builder, 0, destination,
                            (R_UIRect){.x = 15, .y = 0, .width = 2, .height = 2}, &paint),
               "atlas rectangle cannot leave image");
    Test_Check(!R_UIAddText(&builder, &font, 2, "ABAB", 10, 20, &paint) &&
                   builder.mesh.vertex_count == 24 && builder.mesh.index_count == 36,
               "capacity preflight preserves builder");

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

    float mw = 0.0f, mh = 0.0f;
    Test_Check(!R_UIMeasureText(&font, 2, "AB", 0.75f, 1.0f, &mw, &mh),
               "measure rejects text width scale below 1.0");
    Test_Check(!R_UIAddTextScaled(&bld2, &font, 2, "AB", 10, 20, 0.99f, 1.0f, &paint),
               "add scaled text rejects width scale below 1.0");
    Test_Check(R_UIMeasureText(&font, 2, "AB", 2.0f, 2.0f, &mw, &mh) && near(mw, 14.0f) &&
                   near(mh, 20.0f),
               "scaled text measurement matches exact metrics");
    Test_Check(R_UIAddTextScaled(&bld2, &font, 2, "AB", 10, 20, 2.0f, 2.0f, &paint),
               "scaled text with scale_x >= 1.0 succeeds");
    Test_Check(R_UIFinish(&bld2, &mesh) && R_ValidateMesh(&mesh),
               "gradient and scaled text mesh validates");
    return 0;
}
