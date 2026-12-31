/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rules of the OpenGL ES 2.0 device that need no GPU: how a batch is cut into runs of 16 bit indices, which draws
 * share a program, the lines a program is made with, the span of a glyph's texels, and the blocks every device fills.
 */
#include "sys/sys_gles2_state.h"
#include "sys/sys_gpu_index.h"
#include "sys/sys_gpu_material.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

static bool near(float a, float b) { return fabsf(a - b) < 1e-5f; }

static void check_run(const uint32_t *indices, size_t count, bool found, size_t used, uint32_t base, const char *what) {
    Sys_GpuIndexRun run = {0};
    const bool got = Sys_GpuFirstRun(indices, count, &run);
    Test_Check(got == found && run.count == used && (!found || run.base == base), what);
}

static void index_runs(void) {
    const uint32_t small[6] = {5, 6, 7, 7, 6, 9};
    check_run(small, 6, true, 6, 5, "a small batch is one run from its lowest corner");
    const uint32_t widest[3] = {10, 10 + UINT16_MAX, 11};
    check_run(widest, 3, true, 3, 10, "corners 65535 apart fit one run");
    const uint32_t wider[3] = {10, 11 + UINT16_MAX, 11};
    check_run(wider, 3, false, 0, 0, "corners 65536 apart fit none");
    const uint32_t two[9] = {0, 1, 2, 100, 101, 102, 70000, 70001, 70002};
    check_run(two, 9, true, 6, 0, "a run ends before the triangle that would not fit");
    check_run(two + 6, 3, true, 3, 70000, "the next run starts at that triangle");
    const uint32_t down[6] = {70000, 70001, 70002, 10000, 10001, 10002};
    check_run(down, 6, true, 6, 10000, "a run takes a later triangle with lower corners");
    const uint32_t top[3] = {UINT32_MAX - 2, UINT32_MAX - 1, UINT32_MAX};
    check_run(top, 3, true, 3, UINT32_MAX - 2, "the highest indices do not wrap");
}

/** A material block of a plain draw. */
static void plain_block(float *block) {
    memset(block, 0, SYS_MATERIAL_FLOATS * sizeof *block);
    block[26] = block[27] = 1.0f;
}

static bool same(const SysGles2State *a, const SysGles2State *b) { return memcmp(a, b, sizeof *a) == 0; }

static void states(void) {
    float a[SYS_MATERIAL_FLOATS], b[SYS_MATERIAL_FLOATS];
    plain_block(a);
    plain_block(b);
    SysGles2State first = Sys_Gles2StateOf(a);
    Test_Check(first.body == SYS_GLES2_PLAIN && first.combiner == R_COMBINER_MODULATE, "a plain draw takes the plain body");
    /* What a program reads from its uniforms makes no second program. */
    b[0] = 0.5f;                                 /* cutoff of no compare */
    b[4] = b[5] = 0.3f;                          /* fog colour without fog */
    b[24] = (float)R_FOG_MIX_ALPHA;              /* fog mix without fog */
    b[25] = 1.0f;                                /* cycles of no combiner */
    b[36] = 3.0f;                                /* a selector of no combiner */
    b[52] = 1.0f;                                /* a tint colour without an amount */
    SysGles2State other = Sys_Gles2StateOf(b);
    Test_Check(same(&first, &other), "what a draw cannot show makes no program");
    const struct {
        size_t at;
        float value;
        const char *what;
    } shown[] = {{1, 1, "the alpha compare"}, {7, 1, "the fog"},   {9, 1, "the three point filter"}, {55, 0.25f, "a tint"},
                 {26, 0.5f, "a tile shift"},  {27, 2, "a shift"}, {8, R_COMBINER_DECAL, "the combiner"},
                 {SYS_MATERIAL_FADE, 0.25f, "a fade"}, {SYS_MATERIAL_SOFT, 0.02f, "a soft end"}};
    for (size_t i = 0; i < sizeof shown / sizeof *shown; ++i) {
        plain_block(b);
        b[shown[i].at] = shown[i].value;
        other = Sys_Gles2StateOf(b);
        Test_Check(!same(&first, &other), shown[i].what);
    }
    plain_block(a);
    a[8] = (float)R_COMBINER_GUEST;
    for (size_t k = 0; k < R_COMBINE_SLOTS; ++k)
        a[36 + k] = (float)(k % R_CI_COUNT);
    first = Sys_Gles2StateOf(a);
    Test_Check(first.body == SYS_GLES2_PROGRAM && first.combine[7] == 7 && first.combine[8] == 0,
               "one cycle keeps the selectors of the first alone");
    a[25] = 1.0f;
    first = Sys_Gles2StateOf(a);
    Test_Check(first.two_cycle && first.combine[8] == 8 && first.combine[15] == 3, "two cycles keep all of them");
    plain_block(a);
    a[8] = (float)R_COMBINER_GLYPH;
    a[9] = a[7] = 1.0f;
    first = Sys_Gles2StateOf(a);
    Test_Check(first.body == SYS_GLES2_GLYPH && !first.hard && !first.fog, "a glyph has one program");
    a[8] = (float)R_COMBINER_FXAA;
    first = Sys_Gles2StateOf(a);
    Test_Check(first.body == SYS_GLES2_FXAA && first.hard && !first.fog, "the edge smoothing has one for hard pixels");
}

static void lines(void) {
    char text[SYS_GLES2_TEXT_BYTES];
    float block[SYS_MATERIAL_FLOATS];
    plain_block(block);
    SysGles2State state = Sys_Gles2StateOf(block);
    Test_Check(Sys_Gles2StateText(text, sizeof text, &state), "the lines are written");
    Test_Check(strncmp(text, "#version 100\n", 13) == 0, "the version line stands first");
    Test_Check(strstr(text, "RW_STATE_TINT 0.0\n") && strstr(text, "RW_STATE_SHIFT vec2(1.0)\n") &&
                   strstr(text, "RW_STATE_FADE 0.0\n"),
               "a draw without a tint, a shift and a fade reads none");
    Test_Check(strstr(text, "RW_STATE_SOFT 0.0\n") != nullptr, "a draw with a hard end reads no depth of the scene");
    state = (SysGles2State){.tint = 1, .shift = 1, .fade = 1, .soft = 1};
    memset(&state.combine, UINT8_MAX, sizeof state.combine);
    state.body = state.combiner = state.compare = state.hard = state.fog = state.fog_mix = state.two_cycle = UINT8_MAX;
    Test_Check(Sys_Gles2StateText(text, sizeof text, &state), "the longest lines fit the buffer");
    Test_Check(strstr(text, "RW_STATE_TINT material.tint.a\n") && strstr(text, "RW_STATE_SHIFT material.extra.zw\n") &&
                   strstr(text, "RW_STATE_FADE material.fade.x\n") &&
                   strstr(text, "RW_STATE_ALPHA_2 vec4(255.0, 255.0, 255.0, 255.0)\n"),
               "every line is there");
    Test_Check(strstr(text, "RW_STATE_SOFT material.soft.x\n") != nullptr, "the line of the soft end is there");
    Test_Check(!Sys_Gles2StateText(text, 40, &state), "a short buffer is refused");
}

static void glyph_span(void) {
    const R_Vertex corners[3] = {{.position = {-1, 1, 0}, .uv = {0, 0}}, {.position = {0, 1, 0}, .uv = {1, 0}},
                                 {.position = {0, 0, 0}, .uv = {1, 0.5f}}};
    const R_Vertex *const triangle[3] = {&corners[0], &corners[1], &corners[2]};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float span[2];
    Sys_Gles2GlyphSpan(span, triangle, identity, (const float[2]){640, 480}, (const float[2]){32, 48});
    Test_Check(near(span[0], 32.0f / 320.0f) && near(span[1], 24.0f / 240.0f), "the span is texels over pixels");
    const R_Vertex *const flat[3] = {&corners[0], &corners[1], &corners[0]};
    Sys_Gles2GlyphSpan(span, flat, identity, (const float[2]){640, 480}, (const float[2]){32, 48});
    Test_Check(span[1] == 0.0f, "a triangle without a height has no span down");
}

static void blocks(void) {
    static const R_Vertex vertices[3];
    static const uint32_t indices[3] = {0, 1, 2};
    static const uint8_t pixels[4 * 8 * 4];
    const R_Texture table[1] = {{.width = 8, .height = 4, .rgba8 = pixels}};
    const R_Material material = {.texture_index = 0, .filter = R_FILTER_LINEAR};
    const R_Batch batch = {.index_count = 3};
    R_DrawState state = R_DrawStateFromMaterial(&material);
    state.tile_shift_s = 1;
    state.tile_shift_t = 15;
    state.blend_mode = R_BLEND_ADDITIVE;
    R_Pass pass;
    R_PassInit(&pass);
    pass.mesh = (R_Mesh){.vertices = vertices, .vertex_count = 3, .indices = indices, .index_count = 3, .textures = table,
                         .texture_count = 1, .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
    pass.has_mesh = true;
    pass.draw_states = &state;
    pass.draw_state_count = 1;
    Sys_GpuPicture picture = {.noise_seed = 7, .brightness = 0.5f, .texture_filter = SYS_TEXTURE_FILTER_THREE_POINT,
                              .world_width = 40, .world_height = 30};
    float block[SYS_MATERIAL_FLOATS];
    Sys_GpuBatchPlan plan = Sys_GpuPlanBatch(&pass, &batch, &picture);
    Sys_GpuMaterialUniforms(block, &pass, &material, &plan, nullptr, &picture);
    Test_Check(near(block[SYS_MATERIAL_IMAGE], 0), "a change of image alone changes no block of the other devices");
    Sys_Gles2ImageSize(block + SYS_MATERIAL_IMAGE, &pass, plan.images.texture, &plan, &picture);
    Test_Check(plan.sampler_filter == R_FILTER_NEAREST && near(block[9], 1), "the three point filter samples by point");
    Test_Check(near(block[11], 0.5f) && near(block[13], 7) && near(block[19], 1) && near(block[12], 0), "the picture and the blend");
    Test_Check(near(block[26], 0.5f) && near(block[27], 2), "the tile shifts");
    Test_Check(near(block[SYS_MATERIAL_IMAGE], 8) && near(block[SYS_MATERIAL_IMAGE + 1], 4), "the size of the image");
    picture.texture_filter = SYS_TEXTURE_FILTER_HARDWARE;
    plan = Sys_GpuPlanBatch(&pass, &batch, &picture);
    Sys_GpuMaterialUniforms(block, &pass, &material, &plan, nullptr, &picture);
    Sys_Gles2ImageSize(block + SYS_MATERIAL_IMAGE, &pass, plan.images.texture, &plan, &picture);
    Test_Check(plan.sampler_filter == R_FILTER_LINEAR && near(block[SYS_MATERIAL_IMAGE], 0), "a hardware filter needs no size");
    state.combiner_mode = R_COMBINER_FXAA;
    pass.composite = true;
    plan = Sys_GpuPlanBatch(&pass, &batch, &picture);
    Sys_GpuMaterialUniforms(block, &pass, &material, &plan, nullptr, &picture);
    Sys_Gles2ImageSize(block + SYS_MATERIAL_IMAGE, &pass, plan.images.texture, &plan, &picture);
    Test_Check(near(block[SYS_MATERIAL_IMAGE], 40) && near(block[SYS_MATERIAL_IMAGE + 1], 30) && near(block[11], 1),
               "the composite reads the world picture and keeps its brightness");
    float camera[SYS_CAMERA_FLOATS];
    pass.fog.enabled = true;
    pass.fog.mode = R_FOG_ENHANCED;
    Sys_GpuCameraUniforms(camera, &pass, nullptr);
    Test_Check(near(camera[18], 2) && near(camera[19], 1) && near(camera[36], 0) && near(camera[15], pass.projection.matrix[15]),
               "the camera block");
}

int main(void) {
    index_runs();
    states();
    lines();
    glyph_span();
    blocks();
    return EXIT_SUCCESS;
}
