/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_public.h"
#include "renderer/r_frame.h"
#include "../test_check.h"
#include <math.h>
#include <stdint.h>

int main(void) {
    R_CommandList list;
    const float clear[4] = {0.1f, 0.2f, 0.3f, 1.0f};
    R_Begin(&list, clear);
    Test_Check(!list.has_mesh && list.clear[2] == 0.3f && list.view_projection[0] == 1.0f &&
                   list.view_projection[15] == 1.0f,
               "begin resets mesh and camera");
    float matrix[16] = {0};
    matrix[0] = 2.0f;
    matrix[5] = 3.0f;
    matrix[10] = 0.5f;
    matrix[15] = 1.0f;
    Test_Check(R_SetViewProjection(&list, matrix) && list.view_projection[5] == 3.0f,
               "column-major camera matrix accepted");
    matrix[3] = NAN;
    Test_Check(!R_SetViewProjection(&list, matrix) && list.view_projection[3] == 0.0f,
               "invalid camera leaves previous matrix");

    R_Vertex vertices[3] = {{.position = {-1.0f, 0.0f, 0.25f}, .color = {1, 0, 0, 1}, .uv = {0, 0}},
                            {.position = {1.0f, 0.0f, 0.25f}, .color = {0, 1, 0, 1}, .uv = {1, 0}},
                            {.position = {0.0f, 1.0f, 0.25f}, .color = {0, 0, 1, 1}, .uv = {0, 1}}};
    uint32_t indices[6] = {0, 1, 2, 2, 1, 0};
    const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
    R_Texture textures[1] = {{.width = 2, .height = 2, .rgba8 = texels}};
    R_Material materials[2] = {{.texture_index = 0,
                                .wrap_u = R_WRAP_REPEAT,
                                .wrap_v = R_WRAP_CLAMP,
                                .filter = R_FILTER_LINEAR,
                                .alpha_mode = R_ALPHA_OPAQUE},
                               {.texture_index = R_TEXTURE_NONE,
                                .wrap_u = R_WRAP_REPEAT,
                                .wrap_v = R_WRAP_REPEAT,
                                .filter = R_FILTER_NEAREST,
                                .alpha_mode = R_ALPHA_BLEND}};
    R_Batch batches[2] = {{.first_index = 0, .index_count = 3, .material_index = 0},
                          {.first_index = 3, .index_count = 3, .material_index = 1}};
    R_Mesh mesh = {.vertices = vertices,
                   .vertex_count = 3,
                   .indices = indices,
                   .index_count = 6,
                   .textures = textures,
                   .texture_count = 1,
                   .materials = materials,
                   .material_count = 2,
                   .batches = batches,
                   .batch_count = 2};
    Test_Check(sizeof(R_Vertex) == 36 && R_ValidateMesh(&mesh),
               "textured and explicit untextured batches accepted");
    Test_Check(R_SubmitMesh(&list, &mesh) && R_Validate(&list), "valid mesh submitted");
    Test_Check(!R_SubmitMesh(&list, &mesh), "only one mesh per frame");

    R_Begin(&list, clear);
    indices[5] = 3;
    Test_Check(!R_ValidateMesh(&mesh), "out-of-range index rejected");
    indices[5] = 0;
    batches[1].first_index = 2;
    Test_Check(!R_ValidateMesh(&mesh), "overlapping batches rejected");
    batches[1].first_index = 3;
    batches[1].index_count = 0;
    Test_Check(!R_ValidateMesh(&mesh), "empty feedback batch rejected");
    batches[1].index_count = 3;
    mesh.material_count = 0;
    Test_Check(!R_ValidateMesh(&mesh), "materials cannot be omitted");
    mesh.material_count = 2;
    materials[0].texture_index = 1;
    Test_Check(!R_ValidateMesh(&mesh), "invalid texture reference rejected");
    materials[0].texture_index = 0;
    materials[0].alpha_cutoff = NAN;
    Test_Check(!R_ValidateMesh(&mesh), "nonfinite alpha cutoff rejected");
    materials[0].alpha_cutoff = 0;
    vertices[0].uv[0] = INFINITY;
    Test_Check(!R_ValidateMesh(&mesh), "nonfinite UV rejected");
    vertices[0].uv[0] = 0;
    textures[0].height = 4097;
    textures[0].width = 4096;
    Test_Check(R_ValidateMesh(&mesh), "large textures have no aggregate budget");
    textures[0].height = 2;
    textures[0].width = 2;
    Test_Check(R_SubmitMesh(&list, &mesh), "failed submissions leave list usable");
    list.clear[0] = INFINITY;
    Test_Check(!R_Validate(&list), "tampered clear rejected at render boundary");

    /* Multi-pass R_CommandList, R_DrawState, fog, viewport, scissor, and R_RenderStats tests. */
    R_Begin(&list, clear);
    R_DrawState states[2] = {
        R_DrawStateFromMaterial(&materials[0]),
        {.depth_test = false,
         .depth_write = false,
         .cull_mode = R_CULL_BACK,
         .blend_mode = R_BLEND_ALPHA,
         .alpha_compare = R_ALPHA_COMPARE_THRESHOLD,
         .alpha_cutoff = 0.5f,
         .sampler = {.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_MIRROR, .filter = R_FILTER_LINEAR}},
    };
    batches[0].draw_state_index = 0;
    batches[1].draw_state_index = 1;

    R_Pass pass0;
    R_PassInit(&pass0);
    pass0.clear_flags = R_CLEAR_ALL;
    pass0.clear_color[0] = 0.2f;
    pass0.clear_color[3] = 1.0f;
    pass0.viewport = (R_Viewport){
        .x = 0.0f, .y = 0.0f, .width = 960.0f, .height = 540.0f, .min_depth = 0.0f, .max_depth = 1.0f, .enabled = true};
    pass0.scissor = (R_Scissor){.x = 0, .y = 0, .width = 960, .height = 540, .enabled = true};
    pass0.fog = (R_FogState){
        .enabled = true, .color = {0.1f, 0.2f, 0.3f, 1.0f}, .near_plane = 0.2f, .far_plane = 0.9f};
    pass0.mesh = mesh;
    pass0.has_mesh = true;
    pass0.draw_states = states;
    pass0.draw_state_count = 2;
    Test_Check(R_ValidatePass(&pass0), "valid pass0 accepted");
    Test_Check(R_SubmitPass(&list, &pass0), "pass0 submitted");

    R_Pass pass1;
    R_PassInit(&pass1);
    pass1.clear_flags = R_CLEAR_NONE;
    pass1.viewport = (R_Viewport){
        .x = 960.0f, .y = 0.0f, .width = 960.0f, .height = 540.0f, .min_depth = 0.0f, .max_depth = 1.0f, .enabled = true};
    pass1.mesh = mesh;
    pass1.has_mesh = true;
    pass1.draw_states = states;
    pass1.draw_state_count = 2;
    Test_Check(R_SubmitPass(&list, &pass1) && R_Validate(&list), "multi-pass list accepted");
    Test_Check(!R_SubmitMesh(&list, &mesh), "cannot mix legacy mesh with multi-pass list");

    R_RenderStats stats;
    R_ComputeStats(&list, &stats);
    Test_Check(stats.pass_count == 2 && stats.batch_count == 4 && stats.triangle_count == 4 &&
                   stats.texture_bytes == 16 && stats.retired_gbi_commands == 0,
               "multi-pass stats deduplicate shared textures and sum batches/triangles");

    /* Malformed pass rejections. */
    R_Pass bad = pass0;
    bad.clear_flags = 0x80u;
    Test_Check(!R_ValidatePass(&bad), "unknown clear flags rejected");
    bad = pass0;
    bad.clear_depth = 1.5f;
    Test_Check(!R_ValidatePass(&bad), "out-of-range clear depth rejected");
    bad = pass0;
    bad.viewport.width = 0.0f;
    Test_Check(!R_ValidatePass(&bad), "zero-width viewport rejected");
    bad = pass0;
    bad.viewport.min_depth = 0.8f;
    bad.viewport.max_depth = 0.2f;
    Test_Check(!R_ValidatePass(&bad), "inverted viewport depth rejected");
    bad = pass0;
    bad.scissor.x = -1;
    Test_Check(!R_ValidatePass(&bad), "negative scissor x rejected");
    bad = pass0;
    bad.fog.far_plane = bad.fog.near_plane;
    Test_Check(!R_ValidatePass(&bad), "degenerate fog range rejected");
    bad = pass0;
    bad.fog.color[0] = NAN;
    Test_Check(!R_ValidatePass(&bad), "NaN fog color rejected");
    R_DrawState bad_state = states[0];
    bad_state.cull_mode = 99;
    Test_Check(!R_ValidateDrawState(&bad_state), "invalid cull mode rejected");
    bad_state = states[0];
    bad_state.blend_mode = 99;
    Test_Check(!R_ValidateDrawState(&bad_state), "invalid blend mode rejected");
    bad_state = states[0];
    bad_state.alpha_cutoff = -0.1f;
    Test_Check(!R_ValidateDrawState(&bad_state), "negative draw state alpha cutoff rejected");
    batches[1].draw_state_index = 2;
    Test_Check(!R_ValidatePass(&pass0), "out-of-range batch draw_state_index rejected");
    batches[1].draw_state_index = 0;

    /* R_PassFromFrameSetup bridge test. */
    R_FrameSetup setup = {.width = 640,
                          .height = 480,
                          .viewport_scale = {320.0f, 240.0f, 0.5f},
                          .viewport_offset = {320.0f, 240.0f, 0.5f},
                          .scissor = {0.0f, 0.0f, 640.0f, 480.0f},
                          .geometry = R_GEOMETRY_DEPTH | R_GEOMETRY_LIGHTING,
                          .ambient = {0.2f, 0.25f, 0.3f},
                          .light_color = {0.8f, 0.75f, 0.7f},
                          .light_direction = {0.0f, 1.0f, 0.0f},
                          .filter = R_TEXEL_POINT,
                          .detail = R_DETAIL_CLAMP};
    R_Pass from_setup;
    Test_Check(R_PassFromFrameSetup(&setup, &from_setup) && from_setup.viewport.enabled &&
                   from_setup.viewport.width == 640.0f && from_setup.scissor.enabled &&
                   from_setup.scissor.height == 480 && from_setup.lighting.enabled &&
                   from_setup.lighting.ambient[0] == 0.2f,
               "frame setup converts cleanly to pass with lighting");

    /* Combiner, fog mode, and light state validation. */
    bad_state = states[0];
    bad_state.combiner_mode = R_COMBINER_DECAL + 1u;
    Test_Check(!R_ValidateDrawState(&bad_state), "invalid combiner mode rejected");
    bad = pass0;
    bad.fog.mode = R_FOG_VERTEX_FACTOR;
    Test_Check(R_ValidatePass(&bad), "vertex factor fog mode accepted");
    bad.fog.mode = R_FOG_VERTEX_FACTOR + 1u;
    Test_Check(!R_ValidatePass(&bad), "invalid fog mode rejected");
    bad = pass0;
    bad.lighting = (R_LightState){.enabled = true,
                                  .ambient = {0.2f, 0.2f, 0.2f},
                                  .diffuse_color = {0.8f, 0.8f, 0.8f},
                                  .diffuse_direction = {0.0f, 1.0f, 0.0f}};
    Test_Check(R_ValidatePass(&bad), "valid lighting state accepted");
    bad.lighting.ambient[0] = 1.5f;
    Test_Check(!R_ValidatePass(&bad), "out-of-range ambient light rejected");

    /* Split-screen viewport/scissor partitioning for 1P, 2P, and 4P. */
    R_Viewport vp;
    R_Scissor sc;
    Test_Check(R_PartitionSplitScreen(1920, 1080, 1, 0, &vp, &sc) && vp.x == 0.0f &&
                   vp.y == 0.0f && vp.width == 1920.0f && vp.height == 1080.0f &&
                   sc.width == 1920 && sc.height == 1080,
               "1P split screen covers full target");
    R_Viewport vp2[2];
    R_Scissor sc2[2];
    Test_Check(R_PartitionSplitScreen(640, 481, 2, 0, &vp2[0], &sc2[0]) &&
                   R_PartitionSplitScreen(640, 481, 2, 1, &vp2[1], &sc2[1]) &&
                   sc2[0].y == 0 && sc2[0].height == 240 && sc2[1].y == 240 &&
                   sc2[1].height == 241,
               "2P split screen partitions odd height without gap or overlap");
    R_Viewport vp4[4];
    R_Scissor sc4[4];
    uint64_t area = 0;
    for (uint32_t i = 0; i < 4; ++i) {
        Test_Check(R_PartitionSplitScreen(1921, 1081, 4, i, &vp4[i], &sc4[i]),
                   "4P quadrant valid");
        area += (uint64_t)sc4[i].width * (uint64_t)sc4[i].height;
    }
    Test_Check(area == 1921ull * 1081ull && sc4[0].x == 0 && sc4[0].y == 0 &&
                   sc4[1].x == (int32_t)sc4[0].width && sc4[2].y == (int32_t)sc4[0].height &&
                   sc4[3].x == (int32_t)sc4[0].width && sc4[3].y == (int32_t)sc4[0].height,
               "4P split screen partitions full area cleanly");
    Test_Check(!R_PartitionSplitScreen(640, 480, 3, 0, &vp, &sc) &&
                   !R_PartitionSplitScreen(640, 480, 2, 2, &vp, &sc) &&
                   !R_PartitionSplitScreen(1, 1, 4, 0, &vp, &sc),
               "malformed split screen arguments rejected");

    /* Vertex lighting evaluation and depth/fog encoding. */
    const R_LightState light = {.enabled = true,
                                .ambient = {0.2f, 0.2f, 0.2f},
                                .diffuse_color = {0.8f, 0.6f, 0.4f},
                                .diffuse_direction = {0.0f, 1.0f, 0.0f}};
    const float base[4] = {1.0f, 1.0f, 1.0f, 0.75f};
    const float up[3] = {0.0f, 1.0f, 0.0f};
    const float down[3] = {0.0f, -1.0f, 0.0f};
    float lit_up[4], lit_down[4];
    R_EvaluateVertexLight(&light, up, base, lit_up);
    R_EvaluateVertexLight(&light, down, base, lit_down);
    Test_Check(fabsf(lit_up[0] - 1.0f) < 1e-4f && fabsf(lit_up[1] - 0.8f) < 1e-4f &&
                   fabsf(lit_up[2] - 0.6f) < 1e-4f && fabsf(lit_up[3] - 0.75f) < 1e-4f,
               "lit front-facing normal combines ambient and diffuse");
    Test_Check(fabsf(lit_down[0] - 0.2f) < 1e-4f && fabsf(lit_down[1] - 0.2f) < 1e-4f &&
                   fabsf(lit_down[2] - 0.2f) < 1e-4f,
               "back-facing normal receives ambient only");

    Test_Check(R_EncodePerspectiveDepth(1.0f, 1.0f, 100.0f) == 0.0f &&
                   R_EncodePerspectiveDepth(100.0f, 1.0f, 100.0f) == 1.0f &&
                   R_EncodePerspectiveDepth(10.0f, 1.0f, 100.0f) > 0.8f,
               "perspective depth encodes near=0 far=1 monotonically");
    const R_FogState fog = {.enabled = true,
                            .mode = R_FOG_VERTEX_FACTOR,
                            .color = {0.5f, 0.5f, 0.6f, 1.0f},
                            .near_plane = 0.2f,
                            .far_plane = 0.8f};
    Test_Check(R_EncodeLinearFog(&fog, 0.1f) == 0.0f &&
                   fabsf(R_EncodeLinearFog(&fog, 0.5f) - 0.5f) < 1e-5f &&
                   R_EncodeLinearFog(&fog, 0.95f) == 1.0f,
               "linear fog factor clamps and interpolates across near..far");
    /* No pass, vertex or batch bound: a list grows past any fixed size and R_Free releases it. */
    R_Free(&list);
    R_Begin(&list, clear);
    R_Pass many;
    R_PassInit(&many);
    bool all_submitted = true;
    for (size_t i = 0; i < 1000; ++i)
        all_submitted = all_submitted && R_SubmitPass(&list, &many);
    Test_Check(all_submitted && list.pass_count == 1000 && R_Validate(&list), "a thousand passes in one list");
    R_Free(&list);
    Test_Check(list.passes == NULL && list.pass_count == 0, "R_Free zeroes the list");
    return 0;
}
