/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Frame time of the native GPU backend for one to four players. Each player draws a grid of textured, depth tested,
 * fogged quads into its own viewport of the frame, as a split screen does. It prints the frame rate over the run, at the
 * 99th percentile and at the slowest frame (the p100 minimum), for the CPU cost of building and submitting a frame and
 * for the whole run with the GPU drained at the end, also as a mean frame time, and names the adapter that drew. It is a
 * measurement, not a pass or fail test.
 * usage: bench_draw_frames WIDTH HEIGHT RENDER_LINES PLAYERS QUADS_PER_PLAYER FRAMES
 * WIDTH and HEIGHT size the window. RENDER_LINES is r_renderLines: 0 draws at the window's lines, any other count draws
 * that many lines at the window's shape. */
#include "renderer/r_draw.h"
#include "sys/sys_public.h"
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define USAGE "usage: bench_draw_frames WIDTH HEIGHT RENDER_LINES PLAYERS QUADS_PER_PLAYER FRAMES\n"

typedef struct {
    uint32_t width, height, lines;
    unsigned players;
    size_t quads, frames;
} BenchArgs;

/* A decimal count from least to most, with nothing before or after it. */
static bool parse_count(const char *text, uint64_t least, uint64_t most, uint64_t *out) {
    if (text[0] < '0' || text[0] > '9')
        return false;
    char *end = NULL;
    errno = 0;
    const unsigned long long value = strtoull(text, &end, 10);
    if (errno || *end || value < least || value > most)
        return false;
    *out = value;
    return true;
}

static bool parse_args(int argc, char **argv, BenchArgs *args) {
    /* The bounds of WIDTH, HEIGHT, RENDER_LINES, PLAYERS, QUADS_PER_PLAYER and FRAMES. */
    static const uint64_t least[6] = {1, 1, 0, 1, 1, 10};
    static const uint64_t most[6] = {32768, 32768, 32768, 4, 1000000, 1000000};
    uint64_t value[6];
    if (argc != 7)
        return false;
    for (int i = 0; i < 6; ++i)
        if (!parse_count(argv[i + 1], least[i], most[i], &value[i]))
            return false;
    *args = (BenchArgs){.width = (uint32_t)value[0], .height = (uint32_t)value[1], .lines = (uint32_t)value[2],
                        .players = (unsigned)value[3], .quads = (size_t)value[4], .frames = (size_t)value[5]};
    return true;
}

/* SDL_GPU 3.2 has no call for the adapter's name. Its Vulkan driver logs it as it makes the device. */
static char adapter[256];

static void SDLCALL keep_adapter(void *user, int category, SDL_LogPriority priority, const char *message) {
    static const char prefix[] = "Vulkan Device: ";
    if (category == SDL_LOG_CATEGORY_GPU && strncmp(message, prefix, sizeof prefix - 1u) == 0) {
        const int length = snprintf(adapter, sizeof adapter, "%s", message + sizeof prefix - 1u);
        if (length < 0 || (size_t)length >= sizeof adapter)
            adapter[0] = '\0'; /* a failed or cut name counts as none, so open_target fails */
    }
    SDL_GetDefaultLogOutputFunction()(user, category, priority, message);
}

/* Opens the window at the size asked for, sets the render lines and reports the size of the target. A size the platform
 * or the device cuts is a failure, so no number stands under the wrong size. */
static bool open_target(const BenchArgs *args, uint32_t *width, uint32_t *height) {
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO);
    SDL_SetLogOutputFunction(keep_adapter, NULL);
    const Sys_Config config = {.application_id = "rage-renderer-bench", .window_title = "Native frame bench",
                               .width = (int)args->width, .height = (int)args->height}; /* at most 32768 */
    if (!Sys_Init(&config))
        return false;
    if (!adapter[0]) {
        (void)fprintf(stderr, "the device named no adapter\n");
        return false;
    }
    uint32_t window_w = 0, window_h = 0;
    if (!Sys_VideoSize(&window_w, &window_h))
        return false;
    if (window_w != args->width || window_h != args->height) {
        (void)fprintf(stderr, "the window is %ux%u, not %ux%u\n", window_w, window_h, args->width, args->height);
        return false;
    }
    uint32_t want_w = args->width, want_h = args->height;
    if (args->lines) {
        want_w = (uint32_t)(((uint64_t)args->width * args->lines + args->height / 2u) / args->height);
        want_h = args->lines;
        if (!Sys_SetRenderSize(want_w, want_h))
            return false;
    }
    if (!Sys_RenderTargetSize(width, height))
        return false;
    if (*width != want_w || *height != want_h) {
        (void)fprintf(stderr, "the target is %ux%u, not %ux%u\n", *width, *height, want_w, want_h);
        return false;
    }
    return true;
}

static int compare_u64(const void *a, const void *b) {
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

/* Times Sys_UpdateRenderResources with the first keep textures of mesh kept, and prints the median and the slowest call.
 * A capture after each call, outside the timing, waits for the GPU so the uploads do not pile up. */
static bool time_uploads(const R_Mesh *mesh, size_t keep, const char *what) {
    enum { REPEATS = 7 };
    uint64_t ns[REPEATS];
    for (size_t i = 0; i < REPEATS; ++i) {
        const uint64_t start = Sys_Nanoseconds();
        if (!Sys_UpdateRenderResources(mesh, keep))
            return false;
        ns[i] = Sys_Nanoseconds() - start;
        unsigned char *rgb = NULL;
        uint32_t w = 0, h = 0;
        if (!Sys_CaptureFrameToMemory(&rgb, &w, &h))
            return false;
        Sys_FreeCapture(rgb);
    }
    qsort(ns, REPEATS, sizeof(ns[0]), compare_u64);
    const size_t middle = REPEATS / 2;
    printf("upload %s: median %.3f ms, slowest %.3f ms\n", what, (double)ns[middle] / 1e6,
           (double)ns[REPEATS - 1] / 1e6);
    return true;
}

/* The time of one upload of a new texture of each size, then of an upload with nothing new. */
static bool time_texture_uploads(R_Build *build, R_CommandList *list, const R_Draw *const *draws, size_t count,
                                 uint32_t width, uint32_t height) {
    const struct {
        uint32_t width, height;
    } sizes[] = {{1337, 777}, {419, 1999}, {20000, 10984}};
    const float clear[4] = {0, 0, 0, 1};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        uint8_t *texels = calloc((size_t)sizes[s].width * sizes[s].height, 4u);
        const bool registered =
            texels && R_RegisterTexture(sizes[s].width, sizes[s].height, texels) != R_TEXTURE_NONE;
        free(texels);
        R_BeginKeep(list, clear);
        if (!registered || !R_BuildPasses(list, build, draws, count, width, height, clear, R_TEXFILTER_HARDWARE))
            return false;
        const R_Mesh mesh = R_BuildResources(build);
        char label[64];
        const int length =
            snprintf(label, sizeof(label), "of a new %ux%u texture", sizes[s].width, sizes[s].height);
        if (length < 0 || (size_t)length >= sizeof(label))
            return false;
        if (!time_uploads(&mesh, mesh.texture_count - 1u, label) ||
            !time_uploads(&mesh, mesh.texture_count, "with nothing new"))
            return false;
    }
    return true;
}

int main(int argc, char **argv) {
    BenchArgs args;
    if (!parse_args(argc, argv, &args)) {
        (void)fprintf(stderr, USAGE);
        return EXIT_FAILURE;
    }
    const unsigned players = args.players;
    const size_t quads = args.quads, frames = args.frames;
    uint32_t w = 0, h = 0;
    if (!open_target(&args, &w, &h))
        return EXIT_FAILURE;
    R_RegistryClear();
    uint8_t texels[64 * 64 * 4];
    for (size_t i = 0; i < sizeof(texels); i += 4) {
        texels[i] = (uint8_t)(i * 7u);
        texels[i + 1] = (uint8_t)(i * 3u);
        texels[i + 2] = (uint8_t)(i / 5u);
        texels[i + 3] = 255;
    }
    const R_TextureHandle texture = R_RegisterTexture(64, 64, texels);
    R_MaterialSpec def = R_MaterialDefault(texture);
    def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    /* One grid of quads shared by every player. Quad i covers a cell of a square grid, its depth stepping with i. */
    R_Vertex *vertices = malloc(quads * 4u * sizeof(*vertices));
    uint32_t *indices = malloc(quads * 6u * sizeof(*indices));
    if (!vertices || !indices || texture == R_TEXTURE_NONE || material == R_MATERIAL_NONE)
        return EXIT_FAILURE;
    size_t side = 1;
    while (side * side < quads)
        ++side;
    const float cell = 2.0f / (float)side;
    for (size_t i = 0; i < quads; ++i) {
        const size_t column = i % side, row = i / side;
        const float x = -1.0f + (float)column * cell, y = -1.0f + (float)row * cell;
        const float z = -0.9f + 1.8f * (float)(i % 97u) / 97.0f;
        const float px[4][2] = {{x, y + cell}, {x + cell, y + cell}, {x + cell, y}, {x, y}};
        const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for (int k = 0; k < 4; ++k)
            vertices[i * 4u + (size_t)k] = (R_Vertex){.position = {px[k][0], px[k][1], z},
                                                      .color = {1, 1, 1, 1}, .uv = {uv[k][0], uv[k][1]}};
        const uint32_t base = (uint32_t)(i * 4u), order[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; ++k)
            indices[i * 6u + (size_t)k] = base + order[k];
    }
    R_Draw draws[4];
    const R_Draw *list_draws[4];
    if (!R_FogSetLevel(R_FOG_LEVEL_LINEAR))
        return EXIT_FAILURE;
    for (unsigned p = 0; p < players; ++p) {
        R_DrawInit(&draws[p]);
        draws[p].vertices = vertices;
        draws[p].vertex_count = quads * 4u;
        draws[p].indices = indices;
        draws[p].index_count = quads * 6u;
        draws[p].material = material;
        draws[p].fog = (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0.3f, 0.3f, 0.4f, 1.0f},
                                    .near_plane = 0.2f, .far_plane = 1.0f};
        /* A player's share of the frame: the whole of it, halves or quarters, in design space so it scales. */
        draws[p].ref_width = 2.0f;
        draws[p].ref_height = 2.0f;
        const float cols = players > 1 ? 2.0f : 1.0f, rows = players > 2 ? 2.0f : 1.0f;
        const float vw = 2.0f / cols, vh = 2.0f / rows;
        const unsigned column = p % 2u, row = p / 2u;
        draws[p].viewport = (R_Viewport){.x = (float)column * vw, .y = (float)row * vh, .width = vw, .height = vh,
                                         .min_depth = 0.0f, .max_depth = 1.0f, .enabled = true};
        list_draws[p] = &draws[p];
    }
    R_Build build = {0};
    uint64_t *cpu_ns = malloc(frames * sizeof(*cpu_ns));
    uint64_t *render_ns = malloc(frames * sizeof(*render_ns)), *build_ns = malloc(frames * sizeof(*build_ns));
    if (!cpu_ns || !render_ns || !build_ns)
        return EXIT_FAILURE;
    const float clear[4] = {0, 0, 0, 1};
    uint64_t run_start = 0;
    R_CommandList list = {0}; /* kept across frames, as a game keeps it, so a frame allocates nothing */
    for (size_t f = 0; f < frames + 5u; ++f) {
        if (f == 5u)
            run_start = Sys_Nanoseconds(); /* five warm up frames build pipelines and upload the texture */
        const uint64_t start = Sys_Nanoseconds();
        R_BeginKeep(&list, clear);
        bool ok = R_BuildPasses(&list, &build, list_draws, players, w, h, clear, R_TEXFILTER_HARDWARE);
        if (ok && build.table_changed) {
            R_Mesh resources = R_BuildResources(&build);
            ok = Sys_UpdateRenderResources(&resources, build.first_new);
        }
        const uint64_t render_start = Sys_Nanoseconds();
        ok = ok && Sys_Render(&list);
        if (f >= 5u) {
            render_ns[f - 5u] = Sys_Nanoseconds() - render_start;
            build_ns[f - 5u] = render_start - start;
        }
        if (!ok) {
            (void)fprintf(stderr, "frame %zu failed\n", f);
            return EXIT_FAILURE;
        }
        if (f >= 5u)
            cpu_ns[f - 5u] = Sys_Nanoseconds() - start;
    }
    unsigned char *rgb = NULL;
    uint32_t cw = 0, ch = 0;
    if (!Sys_CaptureFrameToMemory(&rgb, &cw, &ch)) { /* waits for the GPU to finish the run */
        (void)fprintf(stderr, "the GPU did not drain\n");
        return EXIT_FAILURE;
    }
    const uint64_t total_ns = Sys_Nanoseconds() - run_start;
    Sys_FreeCapture(rgb);
    uint64_t sum = 0, worst = 0;
    for (size_t f = 0; f < frames; ++f) {
        sum += cpu_ns[f];
        if (cpu_ns[f] > worst)
            worst = cpu_ns[f];
    }
    /* The five slowest frames, by index, with where the time went: building the passes or Sys_Render. */
    for (int k = 0; k < 5; ++k) {
        size_t at = 0;
        for (size_t f = 1; f < frames; ++f)
            if (cpu_ns[f] > cpu_ns[at])
                at = f;
        printf("slow frame %zu: %.2f ms (build %.2f ms, Sys_Render %.2f ms)\n", at, (double)cpu_ns[at] / 1e6,
               (double)build_ns[at] / 1e6, (double)render_ns[at] / 1e6);
        cpu_ns[at] = 0;
    }
    for (size_t f = 0; f < frames; ++f)
        cpu_ns[f] = cpu_ns[f] ? cpu_ns[f] : build_ns[f] + render_ns[f];
    qsort(cpu_ns, frames, sizeof(*cpu_ns), compare_u64);
    const uint64_t p99 = cpu_ns[(frames * 99u) / 100u];
    printf("adapter: %s\n", adapter);
    printf("bench players=%u quads=%zu frames=%zu window=%ux%u lines=%u target=%ux%u\n", players, quads, frames,
           args.width, args.height, args.lines, w, h);
    printf("cpu submit fps: avg %.1f p99 %.1f min(p100) %.1f\n", 1e9 * (double)frames / (double)sum, 1e9 / (double)p99,
           1e9 / (double)worst);
    printf("whole run with the GPU drained: %.1f fps, %.2f ms a frame\n", 1e9 * (double)frames / (double)total_ns,
           (double)total_ns / 1e6 / (double)frames);
    if (!time_texture_uploads(&build, &list, list_draws, players, w, h))
        return EXIT_FAILURE;
    R_Free(&list);
    R_BuildRelease(&build);
    free(cpu_ns);
    free(vertices);
    free(indices);
    Sys_Shutdown();
    return EXIT_SUCCESS;
}
