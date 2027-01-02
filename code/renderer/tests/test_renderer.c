/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_public.h"
#include "test_check.h"
#include "test_matrix.h"
#include <math.h>
#include <stdint.h>

int main(void) {
    R_CommandList list;
    const float clear[4] = {0.1f, 0.2f, 0.3f, 1.0f};
    R_Begin(&list, clear);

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
    materials[0].normal_map = 2;
    Test_Check(!R_ValidateMesh(&mesh), "a normal map past the table is rejected");
    materials[0].normal_map = 1;
    Test_Check(R_ValidateMesh(&mesh), "a normal map counts the textures from one");
    materials[0].normal_map = 0;
    materials[0].later_texture[0] = 1;
    Test_Check(!R_ValidateMesh(&mesh), "a fade with one later image is rejected");
    materials[0].later_texture[1] = 2;
    Test_Check(!R_ValidateMesh(&mesh), "a later image past the table is rejected");
    materials[0].later_texture[1] = 1;
    Test_Check(R_ValidateMesh(&mesh), "a fade counts its later images from one");
    materials[0].normal_map = 1;
    Test_Check(!R_ValidateMesh(&mesh), "a fade with a normal map on one image alone is rejected");
    materials[0].later_normal[0] = materials[0].later_normal[1] = 1;
    Test_Check(R_ValidateMesh(&mesh), "a fade with a normal map on each image is accepted");
    materials[0].clock_rate = NAN;
    Test_Check(!R_ValidateMesh(&mesh), "a rate that is no number is rejected");
    materials[0].clock_rate = R_PLAY_RATE_MAX;
    materials[0].clock_place = -R_PLAY_RATE_MAX;
    Test_Check(R_ValidateMesh(&mesh), "a fade may start after the clock of the frame and run two images a frame");
    materials[0].clock_rate = R_PLAY_RATE_MAX + 0.1f;
    Test_Check(!R_ValidateMesh(&mesh), "a faster fade is rejected");
    materials[0].clock_rate = 0;
    materials[0].clock_place = 1.1f;
    Test_Check(!R_ValidateMesh(&mesh), "a place past the first image is rejected");
    materials[0].clock_place = 0;
    materials[0].clock_rate = 0;
    materials[0].normal_map = materials[0].later_normal[0] = materials[0].later_normal[1] = 0;
    materials[0].later_texture[0] = materials[0].later_texture[1] = 0;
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

    /* Combiner, fog mode, and light state validation. */
    bad_state = states[0];
    bad_state.combiner_mode = R_COMBINER_FXAA + 1u;
    Test_Check(!R_ValidateDrawState(&bad_state), "invalid combiner mode rejected");
    bad = pass0;
    bad.fog.mode = R_FOG_VERTEX_FACTOR;
    Test_Check(R_ValidatePass(&bad), "vertex factor fog mode accepted");
    bad.fog.mode = R_FOG_ENHANCED + 1u;
    Test_Check(!R_ValidatePass(&bad), "invalid fog mode rejected");
    bad = pass0;
    bad.lighting = (R_LightState){.enabled = true,
                                  .ambient = {0.2f, 0.2f, 0.2f},
                                  .diffuse_color = {0.8f, 0.8f, 0.8f},
                                  .diffuse_direction = {0.0f, 1.0f, 0.0f}};
    Test_Check(R_ValidatePass(&bad), "valid lighting state accepted");
    bad.lighting.ambient[0] = 1.5f;
    Test_Check(!R_ValidatePass(&bad), "out-of-range ambient light rejected");

    /* A pass beside a checked one is checked only where its bytes differ, and every other number still counts. */
    R_Pass sound = pass0;
    Test_Check(R_CheckPass(&sound, false, NULL), "a sound pass is marked");
    R_Pass beside = pass0;
    Test_Check(R_CheckPass(&beside, false, &sound) && beside.checked == R_CHECKED_ALL, "the same view and light are sound again");
    beside = pass0;
    beside.lighting.enabled = true;
    beside.lighting.ambient[0] = 1.5f;
    Test_Check(!R_CheckPass(&beside, false, &sound), "another light is checked");
    beside = pass0;
    beside.projection.matrix[5] = NAN;
    Test_Check(!R_CheckPass(&beside, false, &sound), "another projection is checked");
    beside = pass0;
    beside.viewport = (R_Viewport){.width = -1.0f, .height = 1.0f, .max_depth = 1.0f, .enabled = true};
    Test_Check(!R_CheckPass(&beside, false, &sound), "another viewport is checked");
    beside = pass0;
    beside.step[1] = INFINITY;
    Test_Check(!R_CheckPass(&beside, false, &sound), "a step is always checked");

    /* The names of the materials are read again only for a table shorter than the one they were checked against. */
    R_Pass marked = pass0;
    Test_Check(R_CheckPass(&marked, false, NULL) && marked.checked_textures == marked.mesh.texture_count,
               "a mark holds the length of its table");
    R_Material named = pass0.mesh.materials[0];
    marked.mesh.materials = &named;
    marked.mesh.material_count = 1;
    named.texture_index = (uint32_t)marked.mesh.texture_count;
    Test_Check(R_CheckPass(&marked, false, NULL), "the names of a checked pass are not read again");
    marked.checked_textures = (uint32_t)marked.mesh.texture_count + 1u;
    Test_Check(!R_CheckPass(&marked, false, NULL), "a shorter table has every name read again");

    /* The light set that the pass before names is not read again, and another one is. */
    static const float up[3][3] = {{0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    R_LightSet lights = {0}, others = {.exposure = NAN};
    R_Pass lit = pass0;
    lit.lit = true;
    lit.lights = &lights;
    lit.mesh.normals = up;
    for (int i = 0; i < 4; ++i)
        lit.model[i * 5] = 1.0f;
    Test_Check(lit.mesh.vertex_count == 3 && R_CheckPass(&lit, false, NULL), "a lit pass is marked");
    R_Pass beside_lit = lit;
    lights.exposure = NAN;
    Test_Check(R_CheckPass(&beside_lit, false, &lit), "the set of the pass before is known");
    Test_Check(!R_CheckPass(&beside_lit, false, NULL), "a set is read beside no pass");
    R_Pass unlit = pass0;
    unlit.lights = &lights;
    Test_Check(!R_CheckPass(&beside_lit, false, &unlit), "a pass that is not lit vouches for no set");
    lights.exposure = 0.0f;
    beside_lit.lights = &others;
    Test_Check(!R_CheckPass(&beside_lit, false, &lit), "another set is read");

    /* Viewport and scissor over every surface size of the matrix. */
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const uint32_t w = test_matrix_sizes[i].width, h = test_matrix_sizes[i].height;
        bad = pass0;
        bad.viewport = (R_Viewport){.width = (float)w, .height = (float)h, .max_depth = 1.0f, .enabled = true};
        bad.scissor = (R_Scissor){.width = w, .height = h, .enabled = true};
        Test_Check(R_ValidatePass(&bad), "a full surface viewport and scissor are accepted");
    }

    /* Missing arguments and numbers that are not finite. */
    Test_Check(!R_ValidateMesh(NULL) && !R_ValidatePass(NULL) && !R_ValidateViewport(NULL) &&
                   !R_ValidateScissor(NULL) && !R_ValidateFog(NULL) && !R_ValidateLight(NULL),
               "missing state is rejected");
    static const float hostile[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; ++i) {
        const float x = hostile[i];
        bad = pass0;
        bad.clear_color[0] = x;
        Test_Check(!R_ValidatePass(&bad), "a nonfinite clear color is rejected");
        bad = pass0;
        bad.clear_depth = x;
        Test_Check(!R_ValidatePass(&bad), "a nonfinite clear depth is rejected");
        bad = pass0;
        bad.viewport.width = x;
        Test_Check(!R_ValidatePass(&bad), "a nonfinite viewport is rejected");
        bad = pass0;
        bad.projection.matrix[5] = x;
        Test_Check(!R_ValidatePass(&bad), "a nonfinite projection is rejected");
        vertices[2].position[1] = x;
        Test_Check(!R_ValidateMesh(&mesh), "a nonfinite position is rejected");
        vertices[2].position[1] = 1.0f;
        vertices[2].color[3] = x;
        Test_Check(!R_ValidateMesh(&mesh), "a nonfinite vertex color is rejected");
        vertices[2].color[3] = 1.0f;
    }
    bad = pass0;
    bad.scissor = (R_Scissor){.x = 1, .width = INT32_MAX, .height = 1, .enabled = true};
    Test_Check(!R_ValidatePass(&bad), "a scissor past the signed range is rejected");
    bad.scissor = (R_Scissor){.width = 1, .height = 0, .enabled = true};
    Test_Check(!R_ValidatePass(&bad), "a zero height scissor is rejected");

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
