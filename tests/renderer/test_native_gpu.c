/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native draws through the GPU backend: registry textures, depth between draws, vertex factor fog and the three point
 * filter, read back from the frame. The expected pixels are worked out by hand from the draws, so no other renderer is
 * needed to judge them. Needs a device, like test_gpu. */
#include "renderer/r_native.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIZE = 256 };

static int failures;

static void check(bool ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* Reads a P6 file Sys_CaptureFrame wrote. Returns the pixels (3 bytes each) and the size, or NULL. */
static unsigned char *read_ppm(const char *path, unsigned *width, unsigned *height) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    unsigned maxv = 0;
    if (fscanf(file, "P6 %u %u %u", width, height, &maxv) != 3 || maxv != 255 || !*width || !*height ||
        *width > 16384 || *height > 16384 || fgetc(file) != '\n') {
        fclose(file);
        return NULL;
    }
    const size_t bytes = (size_t)*width * *height * 3u;
    unsigned char *pixels = malloc(bytes);
    if (pixels && fread(pixels, 1, bytes, file) != bytes) {
        free(pixels);
        pixels = NULL;
    }
    fclose(file);
    return pixels;
}

static void expect_pixel(const unsigned char *pixels, unsigned width, unsigned x, unsigned y, int r, int g, int b,
                         int tolerance, const char *what) {
    const unsigned char *p = pixels + ((size_t)y * width + x) * 3u;
    const bool ok = abs(p[0] - r) <= tolerance && abs(p[1] - g) <= tolerance && abs(p[2] - b) <= tolerance;
    if (!ok)
        fprintf(stderr, "  %s at (%u,%u): got %02x%02x%02x, want %02x%02x%02x\n", what, x, y, p[0], p[1], p[2], r, g, b);
    check(ok, what);
}

typedef struct {
    R_Vertex vertices[4];
    uint32_t indices[6];
} Quad;

/* A quad of clip space extent [x0,x1] x [y0,y1] at depth z (GL clip), colour c, uv over the whole texture. */
static void make_quad(Quad *q, float x0, float y0, float x1, float y1, float z, const float c[4]) {
    const float px[4][2] = {{x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}}; /* top left first: v = 0 is the top row */
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        q->vertices[i] = (R_Vertex){.position = {px[i][0], px[i][1], z}, .uv = {uv[i][0], uv[i][1]}};
        memcpy(q->vertices[i].color, c, sizeof(q->vertices[i].color));
    }
    const uint32_t order[6] = {0, 1, 2, 0, 2, 3};
    memcpy(q->indices, order, sizeof(order));
}

static void fill_draw(R_NativeDraw *draw, const Quad *q, R_MaterialHandle material) {
    R_NativeDrawInit(draw);
    draw->vertices = q->vertices;
    draw->vertex_count = 4;
    draw->indices = q->indices;
    draw->index_count = 6;
    draw->material = material;
}

/* Builds the passes for the draws, uploads the texture table when it changed, draws, and reads the frame back. */
static unsigned char *render(R_NativeBuild *build, const R_NativeDraw *const *draws, size_t count, uint32_t filter,
                             const char *path, unsigned *width, unsigned *height) {
    R_CommandList list = {0};
    const float black[4] = {0, 0, 0, 1};
    R_Begin(&list, black);
    bool ok = R_NativeBuildPasses(&list, build, draws, count, SIZE, SIZE, black, filter);
    if (ok && build->table_changed) {
        R_Mesh resources = R_NativeBuildResources(build);
        ok = Sys_UpdateRenderResources(&resources, build->first_new);
    }
    ok = ok && Sys_Render(&list) && Sys_CaptureFrame(path);
    R_Free(&list);
    check(ok, "the native draws render and the frame is captured");
    return ok ? read_ppm(path, width, height) : NULL;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: test_native_gpu OUTPUT_PREFIX\n");
        return EXIT_FAILURE;
    }
    const Sys_Config config = {.application_id = "rage-renderer-native-test",
                               .window_title = "Native draw device test",
                               .width = SIZE,
                               .height = SIZE};
    if (!Sys_Init(&config))
        return EXIT_FAILURE;
    char path[1024];
    R_RegistryClear();
    R_NativeBuild build = {0};
    const float white[4] = {1, 1, 1, 1};

    /* A 2 x 2 texture, red and green over blue and yellow, on a quad. Texel centres are a quarter in from each edge. */
    const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const R_TextureHandle texture = R_RegisterTexture(2, 2, texels);
    R_MaterialDef nearest_def = R_MaterialDefault(texture);
    nearest_def.state.sampler.wrap_u = nearest_def.state.sampler.wrap_v = R_WRAP_CLAMP;
    R_MaterialDef linear_def = nearest_def;
    linear_def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle nearest = R_RegisterMaterial(&nearest_def), linear = R_RegisterMaterial(&linear_def);
    check(texture != R_TEXTURE_NONE && nearest != R_MATERIAL_NONE && linear != R_MATERIAL_NONE, "register a texture");
    Quad textured;
    make_quad(&textured, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, white);
    R_NativeDraw draw;
    fill_draw(&draw, &textured, nearest);
    const R_NativeDraw *one[1] = {&draw};
    unsigned w = 0, h = 0;
    snprintf(path, sizeof(path), "%s-texture.ppm", argv[1]);
    unsigned char *pixels = render(&build, one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 0, 0, 0, 0, 0, 0, "the clear colour shows outside the quad");
        expect_pixel(pixels, w, w / 4, h / 4, 255, 0, 0, 2, "top left texel is red");
        expect_pixel(pixels, w, 3 * w / 4, h / 4, 0, 255, 0, 2, "top right texel is green");
        expect_pixel(pixels, w, w / 4, 3 * h / 4, 0, 0, 255, 2, "bottom left texel is blue");
        expect_pixel(pixels, w, 3 * w / 4, 3 * h / 4, 255, 255, 0, 2, "bottom right texel is yellow");
        free(pixels);
    }

    /* The three point filter on a material that asks for the linear filter: at a texel centre it is the texel. */
    fill_draw(&draw, &textured, linear);
    snprintf(path, sizeof(path), "%s-three-point.ppm", argv[1]);
    pixels = render(&build, one, 1, R_TEXFILTER_THREE_POINT, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 4, h / 4, 255, 0, 0, 2, "three point filter, top left texel centre is red");
        expect_pixel(pixels, w, 3 * w / 4, 3 * h / 4, 255, 255, 0, 2, "three point filter, bottom right is yellow");
        /* Between a red and a green texel it blends them, and never leaves the two. */
        const unsigned char *mid = pixels + ((size_t)(h / 4) * w + w / 2) * 3u;
        check(mid[0] > 20 && mid[1] > 20 && mid[2] < 8, "three point filter blends red into green across a texel edge");
        free(pixels);
    }

    /* Depth between draws: a near red quad in the middle drawn first, then a far blue quad over the whole centre. */
    const R_MaterialHandle flat = R_RegisterMaterial(&(R_MaterialDef){.texture = R_TEXTURE_NONE,
                                                                      .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    const float red[4] = {1, 0, 0, 1}, blue[4] = {0, 0, 1, 1};
    Quad near_quad, far_quad;
    make_quad(&near_quad, -0.25f, -0.25f, 0.25f, 0.25f, -0.5f, red);
    make_quad(&far_quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.5f, blue);
    R_NativeDraw near_draw, far_draw;
    fill_draw(&near_draw, &near_quad, flat);
    fill_draw(&far_draw, &far_quad, flat);
    const R_NativeDraw *depth_order[2] = {&near_draw, &far_draw};
    snprintf(path, sizeof(path), "%s-depth.ppm", argv[1]);
    pixels = render(&build, depth_order, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 255, 0, 0, 2, "the near draw hides the far draw it was drawn before");
        expect_pixel(pixels, w, w / 4, h / 2, 0, 0, 255, 2, "the far draw shows beside the near one");
        free(pixels);
    }
    const R_NativeDraw *reversed[2] = {&far_draw, &near_draw};
    pixels = render(&build, reversed, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 255, 0, 0, 2, "the near draw hides the far draw it was drawn after");
        free(pixels);
    }

    /* Vertex factor fog: the vertex alpha is the factor and the quad draws opaque. Half way from red to blue. */
    const float fogged[4] = {1, 0, 0, 0.5f};
    Quad fog_quad;
    make_quad(&fog_quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, fogged);
    R_NativeDraw fog_draw;
    fill_draw(&fog_draw, &fog_quad, flat);
    fog_draw.fog = (R_FogState){.enabled = true, .mode = R_FOG_VERTEX_FACTOR, .color = {0, 0, 1, 1},
                                .near_plane = 0.0f, .far_plane = 1.0f};
    const R_NativeDraw *fog_one[1] = {&fog_draw};
    snprintf(path, sizeof(path), "%s-fog.ppm", argv[1]);
    pixels = render(&build, fog_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 128, 0, 128, 3, "vertex factor fog mixes red toward blue by the alpha");
        free(pixels);
    }

    /* Incremental upload: a texture registered after the first frames uploads alone, and the first texture, kept on the
     * GPU, still draws beside it in the same frame. */
    const uint8_t cyan[16] = {0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255};
    const R_TextureHandle second = R_RegisterTexture(2, 2, cyan);
    R_MaterialDef cyan_def = R_MaterialDefault(second);
    cyan_def.state.sampler.wrap_u = cyan_def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle cyan_material = R_RegisterMaterial(&cyan_def);
    check(second != R_TEXTURE_NONE && cyan_material != R_MATERIAL_NONE, "register a second texture");
    Quad left, right;
    make_quad(&left, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, white);
    make_quad(&right, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, white);
    R_NativeDraw left_draw, right_draw;
    fill_draw(&left_draw, &left, nearest);
    fill_draw(&right_draw, &right, cyan_material);
    const R_NativeDraw *pair[2] = {&left_draw, &right_draw};
    snprintf(path, sizeof(path), "%s-incremental.ppm", argv[1]);
    pixels = render(&build, pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    check(build.table_changed && build.first_new == 1, "the second texture is the only new one in the table");
    if (pixels) {
        expect_pixel(pixels, w, 40, 100, 255, 0, 0, 2, "the kept first texture still draws, red top left");
        expect_pixel(pixels, w, 90, 160, 255, 255, 0, 2, "the kept first texture still draws, yellow bottom right");
        expect_pixel(pixels, w, 190, 128, 0, 255, 255, 2, "the new texture draws, cyan");
        free(pixels);
    }

    R_NativeBuildRelease(&build);
    R_RegistryClear();
    Sys_Shutdown();
    if (failures) {
        fprintf(stderr, "native device test: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native device test: native draws rendered and read back; shutdown complete");
    return EXIT_SUCCESS;
}
