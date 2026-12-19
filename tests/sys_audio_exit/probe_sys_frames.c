/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A probe, not a test: times the GPU path stage by stage on whatever Vulkan device SDL picks (run it on a software device
 * with SDL_VIDEODRIVER=offscreen). It prints the device init, the pipeline prewarm and each frame of a small mesh. */
#include "renderer/r_public.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const Sys_Config config = {.application_id = "probe-sys-frames", .window_title = "probe", .width = 1920, .height = 1080};
    uint64_t t0 = Sys_Nanoseconds();
    if (!Sys_Init(&config))
        return EXIT_FAILURE;
    uint64_t t1 = Sys_Nanoseconds();
    printf("probe: init %llu ms\n", (unsigned long long)((t1 - t0) / 1000000u));
    const uint8_t pixels[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const R_Texture texture = {.width = 2, .height = 2, .rgba8 = pixels};
    const R_Vertex vertices[] = {
        {.position = {-.75f, -.75f, .25f}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
        {.position = {.75f, -.75f, .25f}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
        {.position = {.75f, .75f, .25f}, .color = {1, 1, 1, 1}, .uv = {1, 1}},
        {.position = {-.75f, .75f, .25f}, .color = {1, 1, 1, 1}, .uv = {0, 1}},
    };
    const uint32_t indices[] = {0, 1, 2, 0, 2, 3};
    const R_Material materials[] = {{.texture_index = 0, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP,
                                     .filter = R_FILTER_NEAREST, .alpha_mode = R_ALPHA_OPAQUE}};
    const R_Batch batches[] = {{.first_index = 0, .index_count = 6, .material_index = 0}};
    const R_Mesh mesh = {.vertices = vertices, .vertex_count = 4, .indices = indices, .index_count = 6,
                         .textures = &texture, .texture_count = 1, .materials = materials, .material_count = 1,
                         .batches = batches, .batch_count = 1};
    t0 = Sys_Nanoseconds();
    bool ok = Sys_SetRenderResources(&mesh);
    printf("probe: resources %llu ms\n", (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
    for (unsigned frame = 0; ok && frame < 6; ++frame) {
        R_CommandList commands;
        const float black[] = {0, 0, 0, 1};
        R_Begin(&commands, black);
        t0 = Sys_Nanoseconds();
        ok = R_SubmitMesh(&commands, &mesh) && Sys_Render(&commands);
        printf("probe: frame %u render %llu ms\n", frame, (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
        fflush(stdout);
    }
    t0 = Sys_Nanoseconds();
    const bool warmed = Sys_PrewarmPipelines();
    printf("probe: prewarm %s %llu ms\n", warmed ? "ok" : "failed", (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
    t0 = Sys_Nanoseconds();
    Sys_Shutdown();
    printf("probe: shutdown %llu ms\n", (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
