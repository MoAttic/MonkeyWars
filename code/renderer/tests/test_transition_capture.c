/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_public.h"
#include "renderer/r_ui.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>

static bool render_transition_capture(int width, int height, const char *path) {
    const Sys_Config config = {.application_id = "rage-transition-capture",
                               .window_title = "Transition capture",
                               .width = width,
                               .height = height};
    if (!Sys_Init(&config))
        return false;

    /* Pass 0: scene background quad in blue-gray (0, 64, 192) with explicit viewport/scissor. */
    const R_Vertex bg_verts[4] = {
        {.position = {-1.0f, 1.0f, 0.5f}, .color = {0.0f, 0.25f, 0.75f, 1.0f}, .uv = {0.0f, 0.0f}},
        {.position = {1.0f, 1.0f, 0.5f}, .color = {0.0f, 0.25f, 0.75f, 1.0f}, .uv = {1.0f, 0.0f}},
        {.position = {1.0f, -1.0f, 0.5f}, .color = {0.0f, 0.25f, 0.75f, 1.0f}, .uv = {1.0f, 1.0f}},
        {.position = {-1.0f, -1.0f, 0.5f}, .color = {0.0f, 0.25f, 0.75f, 1.0f}, .uv = {0.0f, 1.0f}},
    };
    const uint32_t bg_indices[6] = {0, 1, 2, 0, 2, 3};
    const R_Material bg_mat[1] = {{.texture_index = R_TEXTURE_NONE,
                                   .wrap_u = R_WRAP_CLAMP,
                                   .wrap_v = R_WRAP_CLAMP,
                                   .filter = R_FILTER_NEAREST,
                                   .alpha_mode = R_ALPHA_OPAQUE}};
    const R_Batch bg_batch[1] = {{.first_index = 0, .index_count = 6, .material_index = 0}};
    const R_Mesh bg_mesh = {.vertices = bg_verts,
                            .vertex_count = 4,
                            .indices = bg_indices,
                            .index_count = 6,
                            .materials = bg_mat,
                            .material_count = 1,
                            .batches = bg_batch,
                            .batch_count = 1};

    /* Pass 1: native full-screen transition color overlay (red 50% alpha) built via R_UIBuilder. */
    R_Vertex ui_verts[4];
    uint32_t ui_indices[6];
    R_Material ui_mats[1];
    R_Batch ui_batches[1];
    const R_UIBuffers ui_buf = {.vertices = ui_verts,
                                .vertex_capacity = 4,
                                .indices = ui_indices,
                                .index_capacity = 6,
                                .materials = ui_mats,
                                .material_capacity = 1,
                                .batches = ui_batches,
                                .batch_capacity = 1};
    R_UIBuilder ui;
    const R_UIRect full = {.x = 0.0f, .y = 0.0f, .width = (float)width, .height = (float)height};
    const R_UIRect unit = {.x = 0.0f, .y = 0.0f, .width = 1.0f, .height = 1.0f};
    const R_UIPaint fade = {.rgba = {1.0f, 0.0f, 0.0f, 0.5f},
                            .wrap_u = R_WRAP_CLAMP,
                            .wrap_v = R_WRAP_CLAMP,
                            .filter = R_FILTER_NEAREST,
                            .alpha_mode = R_ALPHA_BLEND};
    R_Mesh ui_mesh = {.vertices = NULL};
    bool ok = R_UIBegin(&ui, &ui_buf, NULL, 0, (float)width, (float)height) &&
              R_UIAddQuad(&ui, R_TEXTURE_NONE, full, unit, &fade) && R_UIFinish(&ui, &ui_mesh);

    R_CommandList commands;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    R_Begin(&commands, black);

    R_Pass pass0;
    R_PassInit(&pass0);
    pass0.clear_flags = R_CLEAR_ALL;
    pass0.clear_color[3] = 1.0f;
    pass0.viewport = (R_Viewport){.x = 0.0f,
                                  .y = 0.0f,
                                  .width = (float)width,
                                  .height = (float)height,
                                  .min_depth = 0.0f,
                                  .max_depth = 1.0f,
                                  .enabled = true};
    pass0.scissor =
        (R_Scissor){.x = 0, .y = 0, .width = (uint32_t)width, .height = (uint32_t)height, .enabled = true};
    pass0.mesh = bg_mesh;
    pass0.has_mesh = true;

    const R_DrawState overlay_state[1] = {{.depth_test = false,
                                           .depth_write = false,
                                           .cull_mode = R_CULL_NONE,
                                           .blend_mode = R_BLEND_ALPHA,
                                           .alpha_compare = R_ALPHA_COMPARE_NONE,
                                           .alpha_cutoff = 0.0f,
                                           .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                       .wrap_v = R_WRAP_CLAMP,
                                                       .filter = R_FILTER_NEAREST}}};
    R_Pass pass1;
    R_PassInit(&pass1);
    pass1.clear_flags = R_CLEAR_NONE;
    pass1.viewport = pass0.viewport;
    pass1.scissor = pass0.scissor;
    pass1.mesh = ui_mesh;
    pass1.has_mesh = true;
    pass1.draw_states = overlay_state;
    pass1.draw_state_count = 1;

    if (ok)
        ok = R_SubmitPass(&commands, &pass0) && R_SubmitPass(&commands, &pass1) &&
             Sys_Render(&commands);
    R_RenderStats stats = {0};
    if (ok)
        ok = Sys_GetRenderStats(&stats) && stats.pass_count == 2 && stats.batch_count == 2 &&
             stats.triangle_count == 4 && stats.retired_gbi_commands == 0;
    if (ok)
        ok = Sys_CaptureFrame(path);
    if (ok) {
        printf("transition_capture %dx%d: frame_us=%llu passes=%u batches=%u tris=%u tex_bytes=%llu retired_gbi=%llu\n",
               width, height, (unsigned long long)stats.frame_us, stats.pass_count,
               stats.batch_count, stats.triangle_count, (unsigned long long)stats.texture_bytes,
               (unsigned long long)stats.retired_gbi_commands);
    }
    R_Free(&commands);
    Sys_Shutdown();
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: test_transition_capture OUT_1920x1080.ppm OUT_640x480.ppm\n");
        return EXIT_FAILURE;
    }
    if (!render_transition_capture(1920, 1080, argv[1]) ||
        !render_transition_capture(640, 480, argv[2])) {
        fprintf(stderr, "transition capture failed\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
