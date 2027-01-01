/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GPU path on whatever Vulkan device SDL picks (a software one with SDL_VIDEODRIVER=offscreen), started with an empty
 * shader cache as on a player's first start: it makes an empty home and cache under the folder it is given, anew for
 * every run, so a warm cache never hides a slow first start. The init prepares its pipeline states, so drawing each of them
 * afterwards must make no new pipeline. The engine's clock stands still during the init and the process's memory is not
 * reported, so neither the time budget nor the memory bound of the prewarm cuts it short on a loaded or small host. The
 * stage times it prints decide nothing. It skips when no device opens. */
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "sys/sys_pipeline_states.h"
#include "sys/sys_progress_bar.h"
#include "sys/sys_public.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The linker sends every call of the engine to the __wrap_ names (cmake/sys_tests.cmake). */
uint64_t real_nanoseconds(void) __asm__("__real_Sys_Nanoseconds");
uint64_t wrap_nanoseconds(void) __asm__("__wrap_Sys_Nanoseconds");
SDL_GPUGraphicsPipeline *real_create_pipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *info)
    __asm__("__real_SDL_CreateGPUGraphicsPipeline");
SDL_GPUGraphicsPipeline *wrap_create_pipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *info)
    __asm__("__wrap_SDL_CreateGPUGraphicsPipeline");
FILE *real_fopen(const char *path, const char *mode) __asm__("__real_fopen");
FILE *wrap_fopen(const char *path, const char *mode) __asm__("__wrap_fopen");
/* What fopen is called on a 32 bit build, which has 64 bit file offsets. */
FILE *wrap_fopen64(const char *path, const char *mode) __asm__("__wrap_fopen64");

/** The time the engine's clock stands at, or 0 while it runs. */
static uint64_t frozen_ns;
/** The graphics pipelines made so far. */
static unsigned pipelines_made;

uint64_t wrap_nanoseconds(void) { return frozen_ns ? frozen_ns : real_nanoseconds(); }

/* The prewarm also stops on the memory it takes, which depends on the room the host leaves this test. With no report of
 * the memory it holds, that bound never cuts it short either. */
FILE *wrap_fopen(const char *path, const char *mode) {
    return strcmp(path, "/proc/self/status") ? real_fopen(path, mode) : NULL;
}

FILE *wrap_fopen64(const char *path, const char *mode) { return wrap_fopen(path, mode); }

SDL_GPUGraphicsPipeline *wrap_create_pipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *info) {
    ++pipelines_made;
    return real_create_pipeline(device, info);
}

/** What one draw of every pipeline state took. */
typedef struct Round {
    uint64_t total, worst; /* nanoseconds */
    unsigned drawn;
} Round;

/** The longest side and the largest sample value a capture header may name. */
enum { PPM_MAX = 16384 };

/** The white space of a PPM header. */
static bool ppm_space(int c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/**
 * Reads one number of a PPM header and the white space that ends it.
 * @param file The capture, at or before the number.
 * @param out Receives the number.
 * @return True for a number from 1 to PPM_MAX.
 */
static bool ppm_number(FILE *file, unsigned *out) {
    int c = fgetc(file);
    while (ppm_space(c))
        c = fgetc(file);
    unsigned value = 0;
    while (c >= '0' && c <= '9' && value <= PPM_MAX) {
        value = value * 10u + (unsigned)(c - '0');
        c = fgetc(file);
    }
    *out = value;
    return value > 0 && value <= PPM_MAX && ppm_space(c);
}

/**
 * Draws one frame in each pipeline state.
 * @param mesh The quad every frame draws, of four vertices.
 * @param round Receives the times.
 * @return True when every frame was drawn.
 */
static bool draw_states(const R_Mesh *mesh, Round *round) {
    static const float black[] = {0, 0, 0, 1};
    static const float normals[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}}; /* one for each corner of the quad */
    static const R_LightSet no_lights = {.shadow_quality = R_SHADOW_HIGH};
    bool ok = true;
    *round = (Round){0};
    for (unsigned index = 0; ok && index < SYS_PIPELINE_STATES; ++index) {
        SysPipelineState wanted;
        (void)sys_pipeline_state(index, &wanted);
        R_DrawState state = R_DrawStateFromMaterial(&mesh->materials[0]);
        state.combiner_mode = wanted.combiner;
        state.depth_test = wanted.depth_test;
        state.depth_write = wanted.depth_write;
        state.cull_mode = wanted.cull;
        state.blend_mode = wanted.blend;
        state.sampler.filter = wanted.filtered ? R_FILTER_LINEAR : R_FILTER_NEAREST;
        R_CommandList commands;
        R_Begin(&commands, black);
        R_Pass pass;
        R_PassInit(&pass);
        pass.clear_flags = R_CLEAR_ALL;
        memcpy(pass.clear_color, black, sizeof black);
        pass.mesh = *mesh;
        pass.has_mesh = true;
        pass.draw_states = &state;
        pass.draw_state_count = 1;
        if (wanted.lit) {
            pass.lit = true;
            pass.lights = &no_lights;
            pass.mesh.normals = normals;
        }
        ok = R_SubmitPass(&commands, &pass);
        if (ok) {
            const uint64_t start = Sys_Nanoseconds();
            ok = Sys_Render(&commands);
            const uint64_t took = Sys_Nanoseconds() - start;
            round->total += took;
            ++round->drawn;
            if (took > round->worst)
                round->worst = took;
        }
        R_Free(&commands);
    }
    return ok;
}

/**
 * Draws the quad with one texture and reads the middle of the frame.
 * @param quad The quad, with the texture set it draws from.
 * @param texture The index of the texture to draw.
 * @param color The colour that texture is, as red, green and blue.
 * @return True when the middle of the frame has that colour.
 */
static bool draws_color(const R_Mesh *quad, uint32_t texture, const uint8_t color[3]) {
    static const float black[] = {0, 0, 0, 1};
    const R_Material material = {.texture_index = texture, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP,
                                 .filter = R_FILTER_LINEAR, .alpha_mode = R_ALPHA_OPAQUE};
    R_Mesh mesh = *quad;
    mesh.materials = &material;
    R_CommandList commands;
    R_Begin(&commands, black);
    R_Pass pass;
    R_PassInit(&pass);
    pass.clear_flags = R_CLEAR_ALL;
    memcpy(pass.clear_color, black, sizeof black);
    pass.mesh = mesh;
    pass.has_mesh = true;
    bool ok = R_SubmitPass(&commands, &pass) && Sys_Render(&commands);
    R_Free(&commands);
    unsigned char *rgb = NULL;
    uint32_t w = 0, h = 0;
    ok = ok && Sys_CaptureFrameToMemory(&rgb, &w, &h);
    if (ok) {
        const unsigned char *middle = rgb + ((size_t)(h / 2u) * w + w / 2u) * 3u;
        for (int c = 0; ok && c < 3; ++c)
            ok = color[c] ? middle[c] > 200 : middle[c] < 40;
        if (!ok)
            printf("probe: texture %u at %u samples shows %u %u %u on %ux%u\n", (unsigned)texture,
                   (unsigned)Sys_GetMsaa(), middle[0], middle[1], middle[2], (unsigned)w, (unsigned)h);
    } else {
        printf("probe: texture %u at %u samples was not drawn or read back\n", (unsigned)texture,
               (unsigned)Sys_GetMsaa());
    }
    Sys_FreeCapture(rgb);
    return ok;
}

/**
 * Uploads a texture set too large for one staging run, and draws from each texture at one and at four samples, so every
 * run arrived and the pipelines were built again for the new sample count.
 * @param quad The quad to draw.
 * @return True when every draw showed its texture.
 */
static bool textures_upload_in_runs(const R_Mesh *quad) {
    static const uint8_t colors[3][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
    static const uint32_t sizes[3][2] = {{1337, 777}, {419, 1999}, {1337, 777}};
    uint8_t *texels[3] = {NULL, NULL, NULL};
    R_Texture textures[3];
    bool ok = true;
    for (int t = 0; ok && t < 3; ++t) {
        const size_t pixels = (size_t)sizes[t][0] * sizes[t][1];
        texels[t] = malloc(pixels * 4u);
        ok = texels[t] != NULL;
        for (size_t i = 0; ok && i < pixels; ++i) {
            memcpy(texels[t] + i * 4u, colors[t], 3u);
            texels[t][i * 4u + 3u] = 255;
        }
        textures[t] = (R_Texture){.width = sizes[t][0], .height = sizes[t][1], .rgba8 = texels[t]};
    }
    R_Mesh set = *quad;
    set.textures = textures;
    set.texture_count = 3;
    ok = ok && Sys_SetRenderResources(&set);
    for (uint32_t samples = 1; ok && samples <= 4; samples *= 4) {
        ok = Sys_SetMsaa(samples);
        for (uint32_t t = 0; ok && t < 3; ++t)
            ok = draws_color(&set, t, colors[t]);
    }
    ok = Sys_SetMsaa(1) && ok;
    for (int t = 0; t < 3; ++t)
        free(texels[t]);
    if (!ok)
        (void)puts("probe: FAIL, a texture uploaded in runs did not draw");
    return ok;
}

static bool remove_tree(const char *path);

static SDL_EnumerationResult remove_entry(void *failed, const char *folder, const char *name) {
    char path[4096];
    if (SDL_snprintf(path, sizeof path, "%s%s", folder, name) >= (int)sizeof path || !remove_tree(path)) {
        *(bool *)failed = true;
        return SDL_ENUM_FAILURE;
    }
    return SDL_ENUM_CONTINUE;
}

/** Removes a file or a folder with all it holds. A path that is not there is removed already. */
static bool remove_tree(const char *path) {
    SDL_PathInfo found;
    if (!SDL_GetPathInfo(path, &found))
        return true;
    bool failed = false;
    if (found.type == SDL_PATHTYPE_DIRECTORY && !SDL_EnumerateDirectory(path, remove_entry, &failed))
        return false;
    return !failed && SDL_RemovePath(path);
}

/** Points the home and every shader cache at empty folders under work. */
static bool cold_start(const char *work) {
    /* Mesa reads its own folder variable before the XDG one, so both name the empty folder. */
    static const char *const variables[][2] = {
        {"HOME", "home"}, {"XDG_CACHE_HOME", "cache"}, {"XDG_DATA_HOME", "data"}, {"MESA_SHADER_CACHE_DIR", "cache"}};
    if (!remove_tree(work) || !SDL_CreateDirectory(work))
        return false;
    for (size_t i = 0; i < sizeof variables / sizeof variables[0]; ++i) {
        char path[4096];
        if (SDL_snprintf(path, sizeof path, "%s/%s", work, variables[i][1]) >= (int)sizeof path ||
            !SDL_CreateDirectory(path) || SDL_setenv_unsafe(variables[i][0], path, 1) != 0)
            return false;
    }
    return true;
}

/** True when a captured pixel is a band of the bar's fill, give or take the rounding of the target. */
static bool filled(const unsigned char *pixel) {
    const uint8_t *const bands[] = {sys_progress_gold, sys_progress_orange};
    for (size_t band = 0; band < sizeof bands / sizeof bands[0]; band++) {
        int near = 0;
        for (int channel = 0; channel < 3; channel++)
            near += SDL_abs((int)pixel[channel] - (int)bands[band][channel]) <= 2;
        if (near == 3)
            return true;
    }
    return false;
}

int main(int argc, char **argv) {
    if (argc != 2 || !cold_start(argv[1])) {
        puts("probe: FAIL, give a folder for the empty home and cache");
        return EXIT_FAILURE;
    }
    const Sys_Config config = {.application_id = "probe-sys-frames", .window_title = "probe", .width = 1920, .height = 1080};
    uint64_t t0 = Sys_Nanoseconds();
    frozen_ns = t0;
    const bool started = Sys_Init(&config);
    frozen_ns = 0;
    if (!started) {
        puts("probe: no Vulkan device, skipped");
        (void)remove_tree(argv[1]);
        return 77; /* ctest skips on 77 */
    }
    uint64_t t1 = Sys_Nanoseconds();
    printf("probe: init %llu ms\n", (unsigned long long)((t1 - t0) / 1000000u));
    /* The last frame of the prewarm is a full bar on black: its fill in the bar, black above it. */
    bool bar_ok = false;
    if (Sys_CaptureFrame("sys_prewarm_bar.ppm")) {
        FILE *file = fopen("sys_prewarm_bar.ppm", "rb");
        unsigned w = 0, h = 0, top = 0;
        if (file && fgetc(file) == 'P' && fgetc(file) == '6' && ppm_number(file, &w) && ppm_number(file, &h) &&
            ppm_number(file, &top)) {
            unsigned char *rgb = malloc((size_t)w * h * 3u);
            if (rgb && fread(rgb, 3, (size_t)w * h, file) == (size_t)w * h) {
                /* A quarter along the boot bar's track, clear of the percent on its middle. */
                const SysBarRect track = sys_progress_boot_track(w, h);
                const unsigned char *bar = rgb + ((size_t)(track.y + (int32_t)(track.height / 2u)) * w + (size_t)track.x + track.width / 4u) * 3u;
                const unsigned char *backdrop = rgb + ((size_t)(h / 4) * w + w / 2) * 3u;
                const bool black = !backdrop[0] && !backdrop[1] && !backdrop[2];
                bar_ok = filled(bar) && black;
                printf("probe: bar pixel %u %u %u, backdrop %u %u %u\n", bar[0], bar[1], bar[2], backdrop[0], backdrop[1],
                       backdrop[2]);
            }
            free(rgb);
        }
        if (file && fclose(file) != 0)
            puts("probe: cannot close sys_prewarm_bar.ppm");
        if (remove("sys_prewarm_bar.ppm") != 0 && errno != ENOENT)
            puts("probe: cannot remove sys_prewarm_bar.ppm");
    }
    if (!bar_ok)
        puts("probe: FAIL, the prewarm did not leave a full bar on black");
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
    bool ok = bar_ok && Sys_SetRenderResources(&mesh); /* init prewarmed every state: see the log line */
    printf("probe: resources %llu ms\n", (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
    for (unsigned frame = 0; ok && frame < 6; ++frame) {
        R_CommandList commands;
        const float black[] = {0, 0, 0, 1};
        R_Begin(&commands, black);
        t0 = Sys_Nanoseconds();
        R_Pass pass;
        R_PassInit(&pass);
        pass.clear_flags = R_CLEAR_ALL;
        memcpy(pass.clear_color, black, sizeof pass.clear_color);
        pass.mesh = mesh;
        pass.has_mesh = true;
        ok = R_SubmitPass(&commands, &pass) && Sys_Render(&commands);
        R_Free(&commands);
        printf("probe: frame %u render %llu ms\n", frame, (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
        if (fflush(stdout) != 0)
            (void)fputs("probe: stdout was not written\n", stderr);
    }
    /* Init drew every state once, so drawing them all again makes no pipeline. */
    Round round = {0};
    const unsigned made_at_init = pipelines_made;
    ok = ok && draw_states(&mesh, &round);
    printf("probe: %u states drawn, total %llu ms, worst %llu ms, %u pipelines made at init\n", round.drawn,
           (unsigned long long)(round.total / 1000000u), (unsigned long long)(round.worst / 1000000u), made_at_init);
    if (ok && (made_at_init == 0 || pipelines_made != made_at_init)) {
        printf("probe: FAIL, %u pipelines made at init and %u more by the draws: init did not prepare them\n",
               made_at_init, pipelines_made - made_at_init);
        ok = false;
    }
    ok = ok && textures_upload_in_runs(&mesh);
    t0 = Sys_Nanoseconds();
    const bool warmed = Sys_PrewarmPipelines();
    printf("probe: prewarm %s %llu ms\n", warmed ? "ok" : "failed", (unsigned long long)((Sys_Nanoseconds() - t0) / 1000000u));
    Sys_Shutdown();
    ok = remove_tree(argv[1]) && ok;
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
