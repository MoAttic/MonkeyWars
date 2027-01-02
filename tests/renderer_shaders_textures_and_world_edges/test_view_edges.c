/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pass, mesh, viewport, scissor, fog and light validators, the present target, camera math and
 * interpolation. */
#include "renderer/r_draw.h"
#include "renderer/r_interp.h"
#include "renderer/r_present.h"
#include "sys/sys_gpu_light.h"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <string.h>

static const float bad_values[] = {NAN, INFINITY, -INFINITY};
static const uint32_t sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
enum {
    SIZE_COUNT = sizeof sizes / sizeof sizes[0],
    BAD_COUNT = sizeof bad_values / sizeof bad_values[0]
};

static const R_Vertex triangle[3] = {{.position = {0.0f, 0.0f, 0.0f}},
                                     {.position = {1.0f, 0.0f, 0.0f}},
                                     {.position = {0.0f, 1.0f, 0.0f}}};
static const uint32_t corners[3] = {0, 1, 2};
static const R_Material material = {.texture_index = R_TEXTURE_NONE};
static const R_Batch batch = {.index_count = 3};

static R_Pass mesh_pass(void) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = triangle,
                         .vertex_count = 3,
                         .indices = corners,
                         .index_count = 3,
                         .materials = &material,
                         .material_count = 1,
                         .batches = &batch,
                         .batch_count = 1};
    return pass;
}

static void viewport_validation(void) {
    R_Viewport v = {.width = 1.0f, .height = 1.0f, .max_depth = 1.0f, .enabled = true};
    Test_Check(R_ValidateViewport(&v) && !R_ValidateViewport(NULL), "a plain viewport");
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        v.width = (float)sizes[i][0];
        v.height = (float)sizes[i][1];
        Test_Check(R_ValidateViewport(&v), "every odd size");
    }
    float *const fields[] = {&v.x, &v.y, &v.width, &v.height, &v.min_depth, &v.max_depth};
    for (size_t f = 0; f < 6; ++f)
        for (size_t b = 0; b < BAD_COUNT; ++b) {
            const float kept = *fields[f];
            *fields[f] = bad_values[b];
            Test_Check(!R_ValidateViewport(&v), "a non finite viewport field");
            *fields[f] = kept;
        }
    v.width = 0.0f;
    Test_Check(!R_ValidateViewport(&v), "zero width");
    v.width = -1.0f;
    Test_Check(!R_ValidateViewport(&v), "negative width");
    v.width = FLT_TRUE_MIN;
    Test_Check(R_ValidateViewport(&v), "a subnormal width is above zero");
    v.x = -1.0f;
    Test_Check(!R_ValidateViewport(&v), "negative origin");
    v.enabled = false;
    Test_Check(R_ValidateViewport(&v), "a disabled viewport is not read");
}

static void scissor_validation(void) {
    R_Scissor s = {.width = 1, .height = 1, .enabled = true};
    Test_Check(R_ValidateScissor(&s) && !R_ValidateScissor(NULL), "a plain scissor");
    s.width = 0;
    Test_Check(!R_ValidateScissor(&s), "zero width");
    s.width = UINT32_MAX;
    Test_Check(!R_ValidateScissor(&s), "a width past the signed pixel type");
    s.width = INT32_MAX;
    Test_Check(R_ValidateScissor(&s), "the widest scissor");
    s.x = 1;
    Test_Check(!R_ValidateScissor(&s), "an edge past the signed pixel type");
    s.x = INT32_MIN;
    Test_Check(!R_ValidateScissor(&s), "a negative origin");
}

static void fog_levels_and_validation(void) {
    R_FogState fog = {.enabled = true, .near_plane = 0.0f, .far_plane = 1.0f};
    Test_Check(R_ValidateFog(&fog) && !R_ValidateFog(NULL), "plain fog");
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        R_FogState poisoned = fog;
        poisoned.near_plane = bad_values[b];
        Test_Check(!R_ValidateFog(&poisoned), "non finite near plane");
        poisoned = fog;
        poisoned.color[2] = bad_values[b];
        Test_Check(!R_ValidateFog(&poisoned), "non finite colour");
    }
    fog.far_plane = 0.0f;
    Test_Check(!R_ValidateFog(&fog), "an empty linear range");
    fog.far_plane = 1.0f;
    fog.mode = R_FOG_ENHANCED + 1;
    Test_Check(!R_ValidateFog(&fog), "unknown mode");
    fog.mode = R_FOG_LINEAR_DEPTH;
    Test_Check(!R_FogSetLevel(-1) && !R_FogSetLevel(3) && !R_FogSetLevel(INT32_MIN),
               "levels outside the three");
    Test_Check(R_FogGetLevel() == R_FOG_LEVEL_OFF && !R_FogResolve(&fog).enabled,
               "off draws no fog");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_ENHANCED), "enhanced");
    const R_FogState resolved = R_FogResolve(&fog);
    Test_Check(resolved.mode == R_FOG_ENHANCED && R_ValidateFog(&resolved),
               "enhanced resolves to a valid fog");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR) && !R_FogResolve(&resolved).enabled,
               "linear drops enhanced");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "restore");
}

static void light_validation_and_shading(void) {
    R_LightState light = {.enabled = true,
                          .ambient = {0.25f, 0.25f, 0.25f},
                          .diffuse_color = {1.0f, 1.0f, 1.0f},
                          .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    Test_Check(R_ValidateLight(&light) && !R_ValidateLight(NULL), "a plain light");
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        R_LightState poisoned = light;
        poisoned.diffuse_direction[1] = bad_values[b];
        Test_Check(!R_ValidateLight(&poisoned), "a non finite direction");
    }
    const float dark[][3] = {
        {0.0f, 0.0f, 0.0f}, {NAN, 0.0f, 0.0f}, {0.0f, 0.0f, FLT_TRUE_MIN}, {0.0f, 0.0f, -1.0f}};
    for (size_t i = 0; i < 4; ++i) {
        float color[4] = {1.0f, 1.0f, 1.0f, 0.5f};
        R_LightShadeVertex(&light, dark[i], color);
        Test_Check(color[0] == 0.25f && color[2] == 0.25f && color[3] == 0.5f,
                   "only the ambient term");
    }
    float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_LightShadeVertex(&light, (const float[3]){0.0f, 0.0f, 100.0f}, color);
    Test_Check(color[0] == 1.0f, "a long normal saturates at one");

    /* A light behind is no part of a vertex colour, which is held at one: the shader draws it. */
    R_LightState bay = light;
    bay.rim = 0.5f;
    bay.rim_direction[2] = -1.0f;
    float back[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_LightShadeVertex(&bay, (const float[3]){0.0f, 0.0f, -2.0f}, back);
    Test_Check(R_ValidateLight(&bay) && back[0] == 0.25f, "the light behind stays out of the vertex colour");
    bay.rim = -0.1f;
    Test_Check(!R_ValidateLight(&bay), "a light behind below zero");
    bay.rim = 0.5f;
    bay.rim_direction[1] = NAN;
    Test_Check(!R_ValidateLight(&bay), "a light behind with no direction");
}

/** A menu and its previews take no light of the level behind them, the level takes those of the world and the weapon all of them. */
static void lights_of_a_pass(void) {
    const R_LightSet set = {.light_count = 5, .world_light_count = 3, .preview_count = 1, .outline_count = 2};
    R_Pass pass;
    R_PassInit(&pass);
    pass.lit = true;
    Test_Check(Sys_GpuLightsUsed(&set, &pass) == 3 && Sys_GpuLightsUsed(NULL, &pass) == 0, "the lights of the world shine on the level");
    pass.weapon_pass = true;
    Test_Check(Sys_GpuLightsUsed(&set, &pass) == 5, "the weapon in the hand takes its own ones too");
    pass.weapon_pass = false;
    pass.ui = true;
    Test_Check(Sys_GpuLightsUsed(&set, &pass) == 0 && Sys_GpuLightRows(&set) == 6 + 2 * R_OUTLINE_ROWS,
               "a preview takes none and keeps the row of its shadow and its outline");
}

/** The shadow tiles look through the passes that cast alone, in the order they were drawn. */
static void casters_of_a_frame(void) {
    enum { PASSES = 6 };
    R_Pass passes[PASSES];
    uint32_t casters[PASSES] = {0};
    for (size_t p = 0; p < PASSES; ++p) {
        R_PassInit(&passes[p]);
        passes[p].has_mesh = p != 3;
        passes[p].shadow_caster = p % 2 == 1 ? 7u : 0u;
    }
    Test_Check(Sys_GpuCasters(passes, PASSES, casters) == 2 && casters[0] == 1 && casters[1] == 5,
               "a pass with no body and one with no mesh cast nothing");
    Test_Check(Sys_GpuCasters(passes, 1, casters) == 0, "a frame may cast nothing");
}

/** The shader gets the light behind a preview and the eye of its bay. Any other pass keeps the camera of the level. */
static void light_behind_a_pass(void) {
    float block[SYS_MATERIAL_FLOATS] = {[16] = 7.0f};
    const R_LightSet set = {.light_count = 2, .world_light_count = 2, .preview_count = 1, .outline_count = 2};
    R_Pass pass;
    R_PassInit(&pass);
    pass.lit = true;
    pass.eye[0] = 3.0f;
    pass.lighting = (R_LightState){.enabled = true, .rim_direction = {0.6f, 0.0f, -0.8f}};
    Sys_GpuBehindUniforms(block, &set, &pass);
    Test_Check(block[16] == 7.0f && block[SYS_MATERIAL_BEHIND + 3] == 0.0f, "a pass with no light behind it keeps the camera");
    pass.lighting.rim = 0.5f;
    pass.outline = 2;
    Sys_GpuBehindUniforms(block, &set, &pass);
    Test_Check(block[16] == 3.0f && block[SYS_MATERIAL_BEHIND] == 0.6f && block[SYS_MATERIAL_BEHIND + 2] == -0.8f &&
                   block[SYS_MATERIAL_BEHIND + 3] == 0.5f,
               "one with it is seen from the eye of its bay");
    Test_Check(block[SYS_MATERIAL_FADE + 1] == 3.0f + (float)R_OUTLINE_ROWS, "and names the first row of its outline");
}

static void pass_validation(void) {
    R_Pass pass = mesh_pass();
    Test_Check(R_ValidatePass(&pass) && !R_ValidatePass(NULL) && !R_ValidateMesh(NULL),
               "a plain pass");
    R_PassInit(NULL);
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        pass = mesh_pass();
        pass.projection.matrix[9] = bad_values[b];
        Test_Check(!R_ValidatePass(&pass), "non finite projection");
        pass = mesh_pass();
        pass.clear_color[1] = bad_values[b];
        Test_Check(!R_ValidatePass(&pass), "non finite clear colour");
        pass = mesh_pass();
        pass.clear_depth = bad_values[b];
        Test_Check(!R_ValidatePass(&pass), "non finite clear depth");
    }
    pass = mesh_pass();
    pass.clear_flags = 4;
    Test_Check(!R_ValidatePass(&pass), "unknown clear flag");
    pass = mesh_pass();
    pass.draw_state_count = 1;
    Test_Check(!R_ValidatePass(&pass), "a state count with no states");
    pass = mesh_pass();
    pass.lit = true;
    Test_Check(!R_ValidatePass(&pass), "lit with no lights");
    R_Batch wrong = batch;
    wrong.draw_state_index = 1;
    pass = mesh_pass();
    pass.mesh.batches = &wrong;
    Test_Check(!R_ValidatePass(&pass), "a batch naming a missing state");
}

static void mesh_validation(void) {
    R_Mesh mesh = mesh_pass().mesh;
    mesh.vertex_count = 0;
    Test_Check(!R_ValidateMesh(&mesh), "zero vertices");
    mesh = mesh_pass().mesh;
    mesh.batch_count = 0;
    Test_Check(!R_ValidateMesh(&mesh), "zero batches");
    mesh = mesh_pass().mesh;
    mesh.material_count = 0;
    Test_Check(!R_ValidateMesh(&mesh), "zero materials");
    mesh = mesh_pass().mesh;
    mesh.texture_count = 1;
    Test_Check(!R_ValidateMesh(&mesh), "a texture count with no table");
    const uint8_t texel[4] = {0};
    R_Texture texture = {.width = 20000, .height = 10984, .rgba8 = texel};
    mesh.textures = &texture;
    Test_Check(R_ValidateMesh(&mesh), "a huge texture is checked by size alone");
    texture.width = 0;
    Test_Check(!R_ValidateMesh(&mesh), "an empty texture");
    texture = (R_Texture){.width = UINT32_MAX, .height = UINT32_MAX, .rgba8 = texel};
    Test_Check(!R_ValidateMesh(&mesh), "a byte size past size_t");
    mesh = mesh_pass().mesh;
    mesh.vertex_count = 2;
    Test_Check(!R_ValidateMesh(&mesh), "an index past the vertices");
}

static void batch_limits_and_stats(void) {
    enum { BATCHES = 10000 };
    uint32_t *indices = calloc((size_t)BATCHES * 3, sizeof *indices);
    R_Batch *batches = calloc(BATCHES, sizeof *batches);
    Test_Check(indices && batches, "memory");
    for (uint32_t i = 0; i < BATCHES; ++i)
        batches[i] = (R_Batch){.first_index = i * 3, .index_count = 3};
    const uint8_t texel[4] = {0};
    const R_Texture texture = {.width = 20000, .height = 10984, .rgba8 = texel};
    R_Pass pass = mesh_pass();
    pass.mesh.indices = indices;
    pass.mesh.index_count = (size_t)BATCHES * 3;
    pass.mesh.batches = batches;
    pass.mesh.batch_count = BATCHES;
    pass.mesh.textures = &texture;
    pass.mesh.texture_count = 1;
    R_CommandList list = {0};
    Test_Check(R_SubmitPass(&list, &pass) && R_Validate(&list), "ten thousand batches");
    R_RenderStats stats;
    R_ComputeStats(&list, &stats);
    Test_Check(stats.batch_count == BATCHES && stats.triangle_count == BATCHES,
               "every batch counts");
    Test_Check(stats.texture_bytes == UINT64_C(878720000), "the size of a 20000 by 10984 texture");
    batches[BATCHES - 1].first_index = 0;
    Test_Check(!R_ValidateMesh(&pass.mesh), "batches must cover the indices in order");
    R_Free(&list);
    free(indices);
    free(batches);
}

static void list_edges(void) {
    Test_Check(!R_SubmitPass(NULL, NULL) && !R_Validate(NULL), "NULL list");
    R_Begin(NULL, NULL);
    R_BeginKeep(NULL, NULL);
    R_Free(NULL);
    R_ComputeStats(NULL, NULL);
    R_RenderStats stats = {.pass_count = 9};
    R_ComputeStats(NULL, &stats);
    Test_Check(stats.pass_count == 0, "stats of no list are zero");
    R_CommandList list;
    R_Begin(&list, (const float[4]){NAN, 0.0f, 0.0f, 0.0f});
    Test_Check(!R_Validate(&list), "a NaN clear colour");
    R_Begin(&list, NULL);
    Test_Check(R_Validate(&list), "an empty list");
    const R_Pass pass = mesh_pass();
    Test_Check(R_SubmitPass(&list, &pass), "submit");
    const R_ListMark mark = R_ListMarkGet(&list);
    for (size_t i = 0; i < 100; ++i)
        Test_Check(R_SubmitPass(&list, &pass), "submit more");
    R_ListRewind(&list, &mark);
    R_ComputeStats(&list, &stats);
    Test_Check(stats.triangle_count == 1 && R_Validate(&list), "a rewind takes joined passes back");
    R_BeginKeep(&list, NULL);
    Test_Check(list.pass_count == 0 && R_SubmitPass(&list, &pass), "a kept list is reused");
    R_Free(&list);
}

static void present_targets_on_every_size(void) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.scissor = (R_Scissor){
        .x = INT32_MIN, .y = INT32_MAX, .width = UINT32_MAX, .height = UINT32_MAX, .enabled = true};
    pass.viewport = (R_Viewport){.x = NAN, .width = 1.0f, .height = 1.0f, .enabled = true};
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        R_PassTarget target;
        R_ResolvePassTarget(&pass, i, sizes[i][0], sizes[i][1], &target);
        Test_Check(target.viewport_x == 0.0f && target.viewport_w == (float)sizes[i][0],
                   "a NaN viewport is replaced");
        Test_Check(target.scissor_w == 0 && target.scissor_h == 0,
                   "a scissor off the target is empty");
    }
    R_PassTarget target;
    pass.scissor =
        (R_Scissor){.x = -5, .y = -5, .width = UINT32_MAX, .height = UINT32_MAX, .enabled = true};
    R_ResolvePassTarget(&pass, 0, 419, 1999, &target);
    Test_Check(target.scissor_x == 0 && target.scissor_w == 419 && target.scissor_h == 1999,
               "clamped to the target");
    R_ResolvePassTarget(&pass, 0, 0, 0, &target);
    Test_Check(target.scissor_w == 0 && target.clear_color && target.clear_depth, "a zero target");
    R_ResolvePassTarget(NULL, 0, 1, 1, &target);
    Test_Check(!target.clear_color, "no pass, a zeroed target");
    R_ResolvePassTarget(&pass, 0, 1, 1, NULL);
}

static void viewport_cover(void) {
    R_Scissor out = {0};
    R_Viewport v = {.x = 0.5f, .y = 0.5f, .width = 1.0f, .height = 1.0f, .enabled = true};
    Test_Check(R_ViewportCover(&v, &out) && out.x == 0 && out.width == 1 && out.height == 1,
               "a view one pixel wide and tall covers one pixel");
    Test_Check(!R_ViewportCover(NULL, &out) && !R_ViewportCover(&v, NULL), "NULL");
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        R_Viewport poisoned = v;
        poisoned.width = bad_values[b];
        Test_Check(!R_ViewportCover(&poisoned, &out), "non finite width");
    }
    v.width = FLT_MAX;
    Test_Check(!R_ViewportCover(&v, &out), "past the scissor range");
    v.width = 0.0f;
    Test_Check(!R_ViewportCover(&v, &out), "empty");
}

static bool same_matrix(const float a[16], const float b[16]) {
    for (size_t i = 0; i < 16; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

static void matrices_and_aspect(void) {
    float identity[16], out[16], perspective[16] = {0};
    R_MatrixIdentity(identity);
    perspective[0] = perspective[5] = 1.0f;
    perspective[11] = -1.0f;
    R_MatrixMultiply(out, identity, perspective);
    Test_Check(same_matrix(out, perspective), "identity times a matrix");
    Test_Check(!R_IsPerspective(NULL) && !R_IsPerspective(identity) && R_IsPerspective(perspective),
               "perspective");
    float nan_matrix[16];
    for (size_t i = 0; i < 16; ++i)
        nan_matrix[i] = NAN;
    Test_Check(!R_IsPerspective(nan_matrix), "a NaN matrix is not perspective");
    const float bad_aspects[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < 5; ++i) {
        Test_Check(!R_AspectCorrection(out, perspective, bad_aspects[i], 1.0f) && out[0] == 1.0f,
                   "bad reference");
        Test_Check(!R_WeaponAnchor(out, perspective, 1.0f, bad_aspects[i]) && out[12] == 0.0f,
                   "bad viewport aspect");
    }
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const float aspect = (float)sizes[i][0] / (float)sizes[i][1];
        Test_Check(R_WeaponAnchor(out, perspective, 4.0f / 3.0f, aspect), "anchored");
        Test_Check(fabsf(out[0] + out[12] - 1.0f) < 1e-6f, "the right edge stays");
        Test_Check(fabsf(-out[5] + out[13] + 1.0f) < 1e-6f, "the bottom edge stays");
    }
    Test_Check(R_ReferenceAspect(NULL) == 0.0f, "no draw, no aspect");
    R_Draw draw;
    R_DrawInit(&draw);
    Test_Check(R_ReferenceAspect(&draw) == 0.0f, "no design surface, no aspect");
    R_DrawInit(NULL);
}

static void translation(float m[16], float x) {
    R_MatrixIdentity(m);
    m[12] = x;
}

static void interp_at_odd_rates(void) {
    float prev[16], curr[16], out[16];
    translation(prev, 0.0f);
    translation(curr, 10.0f);
    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < 3; ++r)
        for (int i = 0; i < rates[r]; ++i) {
            const float alpha = (float)fmod((double)i * 30.0 / rates[r], 1.0);
            R_InterpEvalMatrix(prev, curr, alpha, R_INTERP_SIMPLE, out);
            Test_Check(fabsf(out[12] - 10.0f * alpha) < 1e-4f && out[0] == 1.0f && out[15] == 1.0f,
                       "a linear move");
        }
    const float early[] = {NAN, -INFINITY, -1.0f, 0.0f};
    for (size_t i = 0; i < 4; ++i) {
        R_InterpEvalMatrix(prev, curr, early[i], R_INTERP_SIMPLE, out);
        Test_Check(out[12] == 0.0f, "a NaN or low alpha draws the earlier pose");
    }
    R_InterpEvalMatrix(prev, curr, INFINITY, R_INTERP_SIMPLE, out);
    Test_Check(out[12] == 10.0f, "a high alpha draws the newer pose");
    float zero[16] = {0};
    for (uint32_t kind = 0; kind <= R_INTERP_KIND_COUNT; ++kind) {
        R_InterpEvalMatrix(zero, zero, 0.5f, kind, out);
        for (size_t i = 0; i < 16; ++i)
            Test_Check(out[i] == 0.0f, "a zero matrix blends to zero with no NaN");
    }
    R_InterpEvalMatrix(NULL, curr, 0.5f, 0, out);
    R_InterpEvalMatrix(prev, NULL, 0.5f, 0, out);
    R_InterpEvalMatrix(prev, curr, 0.5f, 0, NULL);
}

static void interp_records_refuse_hostile_input(void) {
    R_InterpState *state = R_InterpCreate();
    Test_Check(state != NULL, "a state");
    float m[16];
    translation(m, 1.0f);
    for (size_t b = 0; b < BAD_COUNT; ++b) {
        float poisoned[16];
        memcpy(poisoned, m, sizeof m);
        poisoned[13] = bad_values[b];
        R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 64, poisoned, 0);
    }
    R_InterpRecord(state, 0, R_INTERP_SIMPLE, 0, 0, 64, m, 0);
    R_InterpRecord(state, 1, R_INTERP_KIND_COUNT, 0, 0, 64, m, 0);
    R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 64, NULL, 0);
    R_InterpRecord(NULL, 1, R_INTERP_SIMPLE, 0, 0, 64, m, 0);
    R_InterpRecordPackedFixed(state, 1, R_INTERP_SIMPLE, 0, 0, 64, NULL, 0);
    R_InterpSample sample;
    Test_Check(!R_InterpLookupOwner(state, 1, R_INTERP_SIMPLE, 0, &sample),
               "nothing was published");
    for (uint32_t i = 0; i < 2000; ++i)
        R_InterpRecord(state, (uint64_t)i + 1, R_INTERP_SIMPLE, i, 0, (uintptr_t)(i + 1) * 64, m,
                       0);
    Test_Check(R_InterpLookupOwner(state, 2000, R_INTERP_SIMPLE, 1999, &sample) &&
                   sample.curr[12] == 1.0f,
               "two thousand owners survive table growth");
    int32_t words[16];
    memset(words, 0xff, sizeof words);
    R_InterpRecordPackedFixed(state, 7000, R_INTERP_SIMPLE, 0, 0, 0, words, 0);
    Test_Check(R_InterpLookupOwner(state, 7000, R_INTERP_SIMPLE, 0, &sample) &&
                   isfinite(sample.curr[0]),
               "an all ones fixed matrix decodes finite");
    float out[16];
    Test_Check(!R_InterpApplyViewTurn(m, NAN, 0.0f, out) && same_matrix(out, m),
               "a NaN turn copies");
    Test_Check(!R_InterpApplyViewTurn(NULL, 0.0f, 0.0f, out) &&
                   !R_InterpApplyViewTurn(m, 0.0f, 0.0f, NULL),
               "NULL");
    R_InterpDestroy(state);
    R_InterpDestroy(NULL);
}

int main(void) {
    void (*const cases[])(void) = {
        viewport_validation,
        scissor_validation,
        fog_levels_and_validation,
        light_validation_and_shading,
        lights_of_a_pass,
        casters_of_a_frame,
        light_behind_a_pass,
        pass_validation,
        mesh_validation,
        batch_limits_and_stats,
        list_edges,
        present_targets_on_every_size,
        viewport_cover,
        matrices_and_aspect,
        interp_at_odd_rates,
        interp_records_refuse_hostile_input,
    };
    const size_t count = sizeof cases / sizeof cases[0];
    for (size_t i = 0; i < count; ++i)
        cases[i]();
    printf("renderer view edges: %zu cases passed\n", count);
    return 0;
}
