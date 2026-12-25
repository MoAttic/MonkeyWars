/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_public.h"
#include "renderer/r_public.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Tests only: fixed native values exercise upload, depth, presentation and
 * readback. There are no game resources, controls or simulation steps. */
int main(int argc, char **argv) {
    if (argc != 2) {
        (void)fprintf(stderr, "usage: test_gpu OUTPUT.ppm\n");
        return EXIT_FAILURE;
    }
    const Sys_Config config = {.application_id = "rage-renderer-test",
                               .window_title = "Renderer device test",
                               .width = 256,
                               .height = 256};
    if (!Sys_Init(&config))
        return EXIT_FAILURE;
    const uint8_t pixels[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const R_Texture texture = {.width = 2, .height = 2, .rgba8 = pixels};
    const R_Vertex vertices[] = {
        {.position = {-.75f, -.75f, .25f}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
        {.position = {.75f, -.75f, .25f}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
        {.position = {.75f, .75f, .25f}, .color = {1, 1, 1, 1}, .uv = {1, 1}},
        {.position = {-.75f, .75f, .25f}, .color = {1, 1, 1, 1}, .uv = {0, 1}},
        {.position = {-.75f, -.75f, .75f}, .color = {1, 0, 1, 1}},
        {.position = {.75f, -.75f, .75f}, .color = {1, 0, 1, 1}},
        {.position = {.75f, .75f, .75f}, .color = {1, 0, 1, 1}},
        {.position = {-.75f, .75f, .75f}, .color = {1, 0, 1, 1}},
    };
    const uint32_t indices[] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    const R_Material materials[] = {
        {.texture_index = 0,
         .wrap_u = R_WRAP_CLAMP,
         .wrap_v = R_WRAP_CLAMP,
         .filter = R_FILTER_NEAREST,
         .alpha_mode = R_ALPHA_OPAQUE},
        {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE},
    };
    const R_Batch batches[] = {{.first_index = 0, .index_count = 6, .material_index = 0},
                               {.first_index = 6, .index_count = 6, .material_index = 1}};
    const R_Mesh mesh = {.vertices = vertices,
                         .vertex_count = 8,
                         .indices = indices,
                         .index_count = 12,
                         .textures = &texture,
                         .texture_count = 1,
                         .materials = materials,
                         .material_count = 2,
                         .batches = batches,
                         .batch_count = 2};
    bool ok = Sys_SetRenderResources(&mesh);
    for (unsigned frame = 0; ok && frame < 2; ++frame) {
        R_CommandList commands;
        const float black[] = {0, 0, 0, 1};
        R_Begin(&commands, black);
        R_Pass pass;
        R_PassInit(&pass);
        pass.clear_flags = R_CLEAR_ALL;
        memcpy(pass.clear_color, black, sizeof pass.clear_color);
        pass.mesh = mesh;
        pass.has_mesh = true;
        ok = R_SubmitPass(&commands, &pass) && Sys_Render(&commands);
        R_Free(&commands);
    }
    if (ok)
        ok = Sys_CaptureFrame(argv[1]);
    Sys_Shutdown();
    if (!ok) {
        (void)fprintf(stderr, "renderer device test failed\n");
        return EXIT_FAILURE;
    }
    puts("renderer device test: two frames captured; shutdown complete");
    return EXIT_SUCCESS;
}
