/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_public.h"
#include "renderer/r_composite.h"
#include "renderer/r_public.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The column of the one pixel wide UI line: an odd one, which the world's half resolution cannot draw alone, away from
 * the colour edges of the world's quad, which the filter to the target blends. */
enum { LINE_COLUMN = 161 };

/* Draws the world at half the target's size with a one pixel wide UI line over it, and checks on the device that the line
 * is one target pixel wide and that the world lies where the pass drawn straight into the target put it. With fxaa the
 * composite smooths the edges of the world, which leaves the middle of a flat area and the line as they are. */
static bool world_under_ui(const R_Mesh *world_mesh, const unsigned char *straight, uint32_t width, uint32_t height,
                           bool fxaa) {
    const float left = (float)LINE_COLUMN * 2.0f / (float)width - 1.0f;
    const float right = (float)(LINE_COLUMN + 1) * 2.0f / (float)width - 1.0f;
    const R_Vertex line[] = {
        {.position = {left, -1.0f, 0.0f}, .color = {1, 1, 1, 1}},
        {.position = {right, -1.0f, 0.0f}, .color = {1, 1, 1, 1}},
        {.position = {right, 1.0f, 0.0f}, .color = {1, 1, 1, 1}},
        {.position = {left, 1.0f, 0.0f}, .color = {1, 1, 1, 1}},
    };
    const uint32_t order[] = {0, 1, 2, 0, 2, 3};
    const R_Material flat = {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE};
    const R_Batch batch = {.first_index = 0, .index_count = 6, .material_index = 0};
    const float black[] = {0, 0, 0, 1};
    R_CommandList built;
    R_Begin(&built, black);
    R_Pass world;
    R_PassInit(&world);
    world.clear_flags = R_CLEAR_ALL;
    memcpy(world.clear_color, black, sizeof world.clear_color);
    world.mesh = *world_mesh;
    world.has_mesh = true;
    R_Pass ui;
    R_PassInit(&ui);
    ui.ui = true;
    ui.mesh = (R_Mesh){.vertices = line,
                       .vertex_count = 4,
                       .indices = order,
                       .index_count = 6,
                       .materials = &flat,
                       .material_count = 1,
                       .batches = &batch,
                       .batch_count = 1};
    ui.has_mesh = true;
    R_Composite composite = {0};
    bool ok = R_SubmitPass(&built, &world) && R_SubmitPass(&built, &ui) &&
              R_CompositeStage(&composite, &built, width, height, fxaa) == 0;
    composite.list.world_width = width / 2u;
    composite.list.world_height = height / 2u;
    unsigned char *shown = NULL;
    uint32_t shown_w = 0, shown_h = 0;
    ok = ok && Sys_Render(&composite.list) && Sys_CaptureFrameToMemory(&shown, &shown_w, &shown_h) &&
         shown_w == width && shown_h == height;
    if (!ok)
        (void)fprintf(stderr, "composite: the staged frame was not drawn and read back\n");
    /* One sample from each quadrant of the world's quad, then the line and its two neighbours. */
    const uint32_t quarter = width / 4u, half = width / 2u, row = height / 4u;
    const uint32_t places[7][2] = {{quarter, row},        {quarter + half, row},        {quarter, row + half},
                                   {quarter + half, row + half}, {LINE_COLUMN - 1, row}, {LINE_COLUMN, row},
                                   {LINE_COLUMN + 1, row}};
    for (size_t i = 0; ok && i < 7; ++i) {
        const size_t at = ((size_t)places[i][1] * width + places[i][0]) * 3u;
        const unsigned char white[3] = {255, 255, 255};
        const unsigned char *wanted = places[i][0] == LINE_COLUMN ? white : straight + at;
        if (memcmp(shown + at, wanted, 3u) != 0) {
            (void)fprintf(stderr, "composite: pixel %u,%u is %u %u %u, wanted %u %u %u\n", places[i][0], places[i][1],
                          shown[at], shown[at + 1], shown[at + 2], wanted[0], wanted[1], wanted[2]);
            ok = false;
        }
    }
    Sys_FreeCapture(shown);
    R_CompositeFree(&composite);
    R_Free(&built);
    return ok;
}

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
    unsigned char *straight = NULL;
    uint32_t width = 0, height = 0;
    ok = ok && Sys_CaptureFrameToMemory(&straight, &width, &height);
    if (ok)
        (void)fprintf(stderr, "composite: one sample over a %ux%u target\n", width, height);
    ok = ok && world_under_ui(&mesh, straight, width, height, false);
    if (ok)
        (void)fprintf(stderr, "composite: smoothed edges, hard and smooth\n");
    for (int smooth = 0; ok && smooth < 2; ++smooth) {
        Sys_SetWorldSmooth(smooth != 0);
        ok = world_under_ui(&mesh, straight, width, height, true);
    }
    if (ok)
        (void)fprintf(stderr, "composite: four samples\n");
    /* The same with four samples, which both sets of targets take. */
    ok = ok && Sys_MsaaSupported(4) && Sys_SetMsaa(4) && world_under_ui(&mesh, straight, width, height, false);
    Sys_FreeCapture(straight);
    Sys_Shutdown();
    if (!ok) {
        (void)fprintf(stderr, "renderer device test failed\n");
        return EXIT_FAILURE;
    }
    puts("renderer device test: two frames captured; shutdown complete");
    return EXIT_SUCCESS;
}
