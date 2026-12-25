/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native draws through the GPU backend: registry textures, depth between draws, vertex factor fog and the three point
 * filter, read back from the frame. The expected pixels are worked out by hand from the draws, so no other renderer is
 * needed to judge them. Needs a device, like test_gpu. */
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "sys/sys_public.h"
#include "glyph_golden.h"
#include "motech/text.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SIZE = 256 };

static int failures;

static void check(bool ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static bool ppm_space(int c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

/* Reads one decimal field of a PPM header, at most 16384, after any white space. Returns the byte that ended it, or EOF
 * when there is no such field. */
static int read_field(FILE *file, unsigned *out) {
    int c = fgetc(file);
    while (ppm_space(c))
        c = fgetc(file);
    unsigned value = 0;
    bool any = false;
    for (; c >= '0' && c <= '9'; c = fgetc(file)) {
        value = value * 10u + (unsigned)(c - '0');
        if (value > 16384u)
            return EOF;
        any = true;
    }
    *out = value;
    return any ? c : EOF;
}

/* Reads a P6 file Sys_CaptureFrame wrote. Returns the pixels (3 bytes each) and the size, or NULL. */
static unsigned char *read_ppm(const char *path, unsigned *width, unsigned *height) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    unsigned maxv = 0;
    if (fgetc(file) != 'P' || fgetc(file) != '6' || !ppm_space(read_field(file, width)) ||
        !ppm_space(read_field(file, height)) || read_field(file, &maxv) != '\n' || maxv != 255 || !*width || !*height) {
        (void)fclose(file);
        return NULL;
    }
    const size_t bytes = (size_t)*width * *height * 3u;
    unsigned char *pixels = malloc(bytes);
    if (pixels && fread(pixels, 1, bytes, file) != bytes) {
        free(pixels);
        pixels = NULL;
    }
    (void)fclose(file);
    return pixels;
}

static void expect_pixel(const unsigned char *pixels, unsigned width, unsigned x, unsigned y, int r, int g, int b,
                         int tolerance, const char *what) {
    const unsigned char *p = pixels + ((size_t)y * width + x) * 3u;
    const bool ok = abs(p[0] - r) <= tolerance && abs(p[1] - g) <= tolerance && abs(p[2] - b) <= tolerance;
    if (!ok)
        (void)fprintf(stderr, "  %s at (%u,%u): got %02x%02x%02x, want %02x%02x%02x\n", what, x, y, p[0], p[1], p[2], r, g, b);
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

static void fill_draw(R_Draw *draw, const Quad *q, R_MaterialHandle material) {
    R_DrawInit(draw);
    draw->vertices = q->vertices;
    draw->vertex_count = 4;
    draw->indices = q->indices;
    draw->index_count = 6;
    draw->material = material;
}

/* A texture of four flat quadrants: red and green over blue and yellow. */
static uint8_t *make_quadrants(uint32_t width, uint32_t height) {
    const uint8_t colours[4][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 0, 255}};
    uint8_t *texels = malloc((size_t)width * height * 4u);
    if (!texels)
        return NULL;
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            const unsigned quadrant = (y >= height / 2u ? 2u : 0u) + (x >= width / 2u ? 1u : 0u);
            memcpy(texels + ((size_t)y * width + x) * 4u, colours[quadrant], 4u);
        }
    return texels;
}

/* The pixel of a frame that shows the clip space point (x, y). */
static void expect_clip(const unsigned char *pixels, unsigned width, unsigned height, float x, float y, int r, int g,
                        int b, const char *what) {
    const unsigned px = (unsigned)((x + 1.0f) * 0.5f * (float)width);
    const unsigned py = (unsigned)((1.0f - y) * 0.5f * (float)height);
    expect_pixel(pixels, width, px, py, r, g, b, 2, what);
}

/* How render marks its lit passes for the level rig. */
static struct {
    bool on;
    bool self_lit;
} rig_marks;

/* Builds the passes for the draws, uploads the texture table when it changed, draws, and reads the frame back. */
static unsigned char *render(R_Build *build, const R_Draw *const *draws, size_t count, uint32_t filter,
                             const char *path, unsigned *width, unsigned *height) {
    R_CommandList list = {0};
    const float black[4] = {0, 0, 0, 1};
    R_Begin(&list, black);
    /* The target is the window's size, asked each frame as a game would, so nothing here is fixed to a resolution. */
    uint32_t target_w = SIZE, target_h = SIZE;
    check(Sys_VideoSize(&target_w, &target_h), "read the window size");
    bool ok = R_BuildPasses(&list, build, draws, count, target_w, target_h, black, filter);
    for (size_t i = 0; ok && rig_marks.on && i < list.pass_count; ++i) {
        list.passes[i].rig = list.passes[i].lit;
        list.passes[i].self_lit = list.passes[i].lit && rig_marks.self_lit;
    }
    if (ok && build->table_changed) {
        R_Mesh resources = R_BuildResources(build);
        ok = Sys_UpdateRenderResources(&resources, build->first_new);
    }
    /* A host draws with Sys_Draw and shows with Sys_Present, once: the drawn frame is the one the capture reads. */
    ok = ok && Sys_Draw(&list) && Sys_Present() && Sys_CaptureFrame(path);
    R_Free(&list);
    check(ok, "the native draws render and the frame is captured");
    return ok ? read_ppm(path, width, height) : NULL;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        (void)fprintf(stderr, "usage: test_draw_gpu OUTPUT_PREFIX\n");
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
    R_Build build = {0};
    const float white[4] = {1, 1, 1, 1};

    /* A 2 x 2 texture, red and green over blue and yellow, on a quad. Texel centres are a quarter in from each edge. */
    const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const R_TextureHandle texture = R_RegisterTexture(2, 2, texels);
    R_MaterialSpec nearest_def = R_MaterialDefault(texture);
    nearest_def.state.sampler.wrap_u = nearest_def.state.sampler.wrap_v = R_WRAP_CLAMP;
    R_MaterialSpec linear_def = nearest_def;
    linear_def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle nearest = R_RegisterMaterial(&nearest_def), linear = R_RegisterMaterial(&linear_def);
    check(texture != R_TEXTURE_NONE && nearest != R_MATERIAL_NONE && linear != R_MATERIAL_NONE, "register a texture");
    Quad textured;
    make_quad(&textured, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, white);
    R_Draw draw;
    fill_draw(&draw, &textured, nearest);
    const R_Draw *one[1] = {&draw};
    unsigned w = 0, h = 0;
    (void)snprintf(path, sizeof(path), "%s-texture.ppm", argv[1]);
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
    (void)snprintf(path, sizeof(path), "%s-three-point.ppm", argv[1]);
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
    const R_MaterialHandle flat = R_RegisterMaterial(&(R_MaterialSpec){.texture = R_TEXTURE_NONE,
                                                                      .state = R_MaterialDefault(R_TEXTURE_NONE).state});
    const float red[4] = {1, 0, 0, 1}, blue[4] = {0, 0, 1, 1};
    Quad near_quad, far_quad;
    make_quad(&near_quad, -0.25f, -0.25f, 0.25f, 0.25f, -0.5f, red);
    make_quad(&far_quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.5f, blue);
    R_Draw near_draw, far_draw;
    fill_draw(&near_draw, &near_quad, flat);
    fill_draw(&far_draw, &far_quad, flat);
    const R_Draw *depth_order[2] = {&near_draw, &far_draw};
    (void)snprintf(path, sizeof(path), "%s-depth.ppm", argv[1]);
    pixels = render(&build, depth_order, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 255, 0, 0, 2, "the near draw hides the far draw it was drawn before");
        expect_pixel(pixels, w, w / 4, h / 2, 0, 0, 255, 2, "the far draw shows beside the near one");
        free(pixels);
    }
    const R_Draw *reversed[2] = {&far_draw, &near_draw};
    pixels = render(&build, reversed, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 255, 0, 0, 2, "the near draw hides the far draw it was drawn after");
        free(pixels);
    }

    /* No post pass paints over the world: a one pixel gap between two depth tested quads at one depth shows the clear
     * colour. Level seams are closed by the geometry weld (renderer/r_weld.h), never by a pass over the frame. */
    const float column = 2.0f / (float)SIZE;
    Quad west, east;
    make_quad(&west, -0.5f, -0.5f, 0.0f, 0.5f, 0.0f, white);
    make_quad(&east, column, -0.5f, 0.5f, 0.5f, 0.0f, white);
    R_Draw west_draw, east_draw;
    fill_draw(&west_draw, &west, flat);
    fill_draw(&east_draw, &east, flat);
    const R_Draw *gap[2] = {&west_draw, &east_draw};
    check(motech_text_format(path, sizeof(path), "%s-gap.ppm", argv[1]) == MOTECH_OK,
          "the frame path fits");
    pixels = render(&build, gap, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2 - 1, h / 2, 255, 255, 255, 2, "the quad left of the gap draws");
        expect_pixel(pixels, w, w / 2, h / 2, 0, 0, 0, 0, "the gap column keeps the clear colour");
        expect_pixel(pixels, w, w / 2 + 1, h / 2, 255, 255, 255, 2, "the quad right of the gap draws");
        free(pixels);
    }

    /* Vertex factor fog: the vertex alpha is the factor and the quad draws opaque. Half way from red to blue. */
    const float fogged[4] = {1, 0, 0, 0.5f};
    Quad fog_quad;
    make_quad(&fog_quad, -0.75f, -0.75f, 0.75f, 0.75f, 0.0f, fogged);
    R_Draw fog_draw;
    fill_draw(&fog_draw, &fog_quad, flat);
    fog_draw.fog = (R_FogState){.enabled = true, .mode = R_FOG_VERTEX_FACTOR, .color = {0, 0, 1, 1},
                                .near_plane = 0.0f, .far_plane = 1.0f};
    (void)R_FogSetLevel(R_FOG_LEVEL_LINEAR);
    const R_Draw *fog_one[1] = {&fog_draw};
    (void)snprintf(path, sizeof(path), "%s-fog.ppm", argv[1]);
    pixels = render(&build, fog_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 128, 0, 128, 3, "vertex factor fog mixes red toward blue by the alpha");
        free(pixels);
    }

    /* Incremental upload: a texture registered after the first frames uploads alone, and the first texture, kept on the
     * GPU, still draws beside it in the same frame. */
    const uint8_t cyan[16] = {0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255};
    const R_TextureHandle second = R_RegisterTexture(2, 2, cyan);
    R_MaterialSpec cyan_def = R_MaterialDefault(second);
    cyan_def.state.sampler.wrap_u = cyan_def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle cyan_material = R_RegisterMaterial(&cyan_def);
    check(second != R_TEXTURE_NONE && cyan_material != R_MATERIAL_NONE, "register a second texture");
    Quad left, right;
    make_quad(&left, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, white);
    make_quad(&right, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, white);
    R_Draw left_draw, right_draw;
    fill_draw(&left_draw, &left, nearest);
    fill_draw(&right_draw, &right, cyan_material);
    const R_Draw *pair[2] = {&left_draw, &right_draw};
    (void)snprintf(path, sizeof(path), "%s-incremental.ppm", argv[1]);
    pixels = render(&build, pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    check(build.table_changed && build.first_new == 1, "the second texture is the only new one in the table");
    if (pixels) {
        expect_pixel(pixels, w, 40, 100, 255, 0, 0, 2, "the kept first texture still draws, red top left");
        expect_pixel(pixels, w, 90, 160, 255, 255, 0, 2, "the kept first texture still draws, yellow bottom right");
        expect_pixel(pixels, w, 190, 128, 0, 255, 255, 2, "the new texture draws, cyan");
        free(pixels);
    }

    /* A 3D mesh must never come out black. These are the draws a game makes of its characters and worlds: a lit mesh with
     * normals under the frame's (empty) light set, a perspective mesh through a viewport and scissor of the design space,
     * and the same framed as a menu preview. The vertex colour is white, so a lit or shaded pixel is plainly not the black
     * of the clear. Each is read back from the frame and the centre pixel must carry light. */
    {
        static const float up[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
        static const R_LightSet no_lights = {0};
        float perspective[16] = {0};
        perspective[0] = perspective[5] = 1.0f;
        perspective[10] = -1.02f;
        perspective[11] = -1.0f;
        perspective[14] = -0.2f;
        Quad ortho_mesh, deep_mesh;
        make_quad(&ortho_mesh, -0.5f, -0.5f, 0.5f, 0.5f, 0.0f, white);
        make_quad(&deep_mesh, -1.5f, -1.5f, 1.5f, 1.5f, -2.0f, white);
        R_Draw lit_draw, view_draw, framed_draw;
        fill_draw(&lit_draw, &ortho_mesh, flat);
        lit_draw.normals = up;
        lit_draw.lit = true;
        fill_draw(&view_draw, &deep_mesh, flat);
        memcpy(view_draw.projection, perspective, sizeof perspective);
        view_draw.ref_width = 320.0f;
        view_draw.ref_height = 240.0f;
        view_draw.viewport = (R_Viewport){.x = 40, .y = 30, .width = 240, .height = 180, .min_depth = 0, .max_depth = 1,
                                          .enabled = true};
        view_draw.scissor = (R_Scissor){.x = 40, .y = 30, .width = 240, .height = 180, .enabled = true};
        framed_draw = view_draw;
        framed_draw.fit_frame = true;
        const R_Draw *lit_one[1] = {&lit_draw}, *view_one[1] = {&view_draw}, *framed_one[1] = {&framed_draw};
        R_BuildSetLights(&build, &no_lights);
        const struct { const R_Draw *const *draws; const char *name; const char *what; } meshes[] = {
            {lit_one, "lit", "a lit mesh is not black"},
            {view_one, "viewport", "a perspective mesh through a viewport and scissor is not black"},
            {framed_one, "framed", "a framed menu preview mesh is not black"}};
        for (size_t m = 0; m < sizeof meshes / sizeof meshes[0]; ++m) {
            (void)snprintf(path, sizeof(path), "%s-mesh-%s.ppm", argv[1], meshes[m].name);
            pixels = render(&build, meshes[m].draws, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
            if (pixels) {
                const unsigned char *centre = pixels + ((size_t)(h / 2) * w + w / 2) * 3u;
                if (centre[0] < 100 || centre[1] < 100 || centre[2] < 100)
                    (void)fprintf(stderr, "  %s: centre pixel %02x%02x%02x\n", meshes[m].name, centre[0], centre[1], centre[2]);
                check(centre[0] >= 100 && centre[1] >= 100 && centre[2] >= 100, meshes[m].what);
                free(pixels);
            }
        }
        R_BuildSetLights(&build, NULL);
    }

    /* Glyphs: the recorded pictures of the interpreter's glyph draw (glyph_golden.h), drawn here by R_COMBINER_GLYPH from
     * R_DrawFromQuads over the same flat background. The surface here has 8 bits a channel and the recording was
     * held in the game's 5 bit surface, so the frame is held to 5 bits the same way before it is compared. A one step
     * difference in the same few channels (a rounding tie) is allowed, as in the CPU reference test. */
    uint8_t glyph_texels[16 * 8 * 4];
    for (unsigned y = 0; y < 8; ++y)
        for (unsigned x = 0; x < 16; ++x) {
            const unsigned level = (x + y + 1u) < 15u ? (x + y + 1u) : 15u; /* intensity 1 to 15, as the golden image */
            memset(glyph_texels + ((size_t)y * 16 + x) * 4, (int)(level * 17u), 4);
        }
    const R_TextureHandle glyph_texture = R_RegisterTexture(16, 8, glyph_texels);
    R_MaterialSpec back_def = R_MaterialDefault(R_TEXTURE_NONE);
    back_def.state.depth_test = back_def.state.depth_write = false;
    const R_MaterialHandle back_material = R_RegisterMaterial(&back_def);
    check(glyph_texture != R_TEXTURE_NONE && back_material != R_MATERIAL_NONE, "register the glyph image");
    for (size_t index = 0; index < sizeof(kGlyphGoldens) / sizeof(kGlyphGoldens[0]); ++index) {
        const GlyphGolden *golden = &kGlyphGoldens[index];
        const bool black = !golden->prim[0] && !golden->prim[1] && !golden->prim[2] && !golden->env[0] &&
                           !golden->env[1] && !golden->env[2];
        const float fade = (float)golden->env_alpha / 255.0f;
        /* The guest's sprite shadow strength: 0.28 times the fade, at most 0.65, and none for the black shadow pass. */
        const float strength = black || fade <= 0.01f ? 0.0f : fminf(0.65f, 0.28f * fade);
        R_MaterialSpec glyph_def = R_MaterialDefault(glyph_texture);
        glyph_def.state.depth_test = glyph_def.state.depth_write = false;
        glyph_def.state.blend_mode = R_BLEND_PREMULTIPLIED;
        glyph_def.state.combiner_mode = R_COMBINER_GLYPH;
        glyph_def.state.glyph_shadow_strength = strength;
        glyph_def.state.sampler.wrap_u = glyph_def.state.sampler.wrap_v = R_WRAP_CLAMP;
        const R_MaterialHandle glyph_material = R_RegisterMaterial(&glyph_def);
        const R_DrawQuad back = {.x = 0, .y = 0, .width = SIZE, .height = SIZE, .color = {40.0f / 255.0f, 90.0f / 255.0f, 160.0f / 255.0f, 1.0f}};
        const R_DrawQuad glyph = {.x = 100,
                              .y = 80,
                              .width = (float)(16u * golden->scale),
                              .height = (float)(8u * golden->scale),
                              .src_x = 0,
                              .src_y = 0,
                              .src_width = 16,
                              .src_height = 8,
                              .color = {(float)golden->prim[0] / 255.0f, (float)golden->prim[1] / 255.0f,
                                        (float)golden->prim[2] / 255.0f, fade}};
        R_Draw *back_draw = R_DrawFromQuads(&back, 1, back_material, SIZE, SIZE, NULL);
        R_Draw *glyph_draw = R_DrawFromQuads(&glyph, 1, glyph_material, SIZE, SIZE, NULL);
        check(back_draw && glyph_draw, "build the glyph draws from quads");
        if (!back_draw || !glyph_draw) {
            R_DrawFree(back_draw);
            R_DrawFree(glyph_draw);
            continue;
        }
        const R_Draw *both[2] = {back_draw, glyph_draw};
        (void)snprintf(path, sizeof(path), "%s-glyph%zu.ppm", argv[1], index);
        pixels = render(&build, both, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
        if (pixels) {
            unsigned ties = 0, over = 0, worst = 0;
            const unsigned total = (unsigned)(golden->rows * golden->cols * 3);
            for (int row = 0; row < golden->rows; ++row)
                for (int col = 0; col < golden->cols; ++col) {
                    const unsigned char *got = pixels + ((size_t)(78 + row) * w + (unsigned)(98 + col)) * 3u;
                    const uint32_t want = golden->pixels[(size_t)row * (size_t)golden->cols + (size_t)col];
                    const int want_c[3] = {(int)(want & 0xffu), (int)(want >> 8u & 0xffu), (int)(want >> 16u & 0xffu)};
                    for (int c = 0; c < 3; ++c) {
                        const unsigned v5 = (unsigned)got[c] >> 3u; /* the game surface keeps the top 5 bits */
                        const unsigned d = (unsigned)abs((int)(v5 << 3u | v5 >> 2u) - want_c[c]);
                        worst = d > worst ? d : worst;
                        ties += d != 0;
                        over += d > 9; /* one 5 bit step reads back as 8 or 9 levels */
                    }
                }
            printf("native glyph %s: channels off %u of %u, past one 5 bit step %u, worst %u\n", golden->name, ties, total,
                   over, worst);
            check(over == 0 && ties * 100u <= total * 12u, "the native glyph matches the interpreter's picture");
            free(pixels);
        }
        R_DrawFree(back_draw);
        R_DrawFree(glyph_draw);
    }
    /* A lit quad. One point light 1 unit above the quad's middle, radius 2, falloff 2, over a grey surface of 0.4. At the
     * pixel under x = -0.496 the light is 1.118 away and 0.894 along the normal: attenuation (1 - 1.118 / 2)^2 = 0.1945,
     * diffuse 0.22 + 0.78 * 0.894 = 0.917, so the colour is 0.4 + (0.4 * 0.85 + 0.15) * 0.1945 * 0.917 = 0.487, which is 124.
     * The unlit quad beside it stays 0.4, which is 102. */
    const float grey[4] = {0.4f, 0.4f, 0.4f, 1.0f};
    Quad lit_quad, plain_quad;
    make_quad(&lit_quad, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, grey);
    make_quad(&plain_quad, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, grey);
    const float up[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    R_Draw lit_draw, plain_draw;
    fill_draw(&lit_draw, &lit_quad, flat);
    fill_draw(&plain_draw, &plain_quad, flat);
    lit_draw.normals = up;
    lit_draw.lit = true;
    /* The lights live in the space the model matrix writes. The quad is scaled by 100 into game sized units, the projection
     * shrinks it back, and every distance below is the earlier one times 100. The shadow margins are in those units. */
    lit_draw.model[0] = lit_draw.model[5] = lit_draw.model[10] = 100.0f;
    lit_draw.projection[0] = lit_draw.projection[5] = lit_draw.projection[10] = 0.01f;
    const R_PointLight lamp = {{0, 0, 100}, 0.005f, {1, 1, 1}, 1.0f, 2.0f, 0.0f, 0.22f, 0.42f};
    const R_LightSet lamps = {.lights = &lamp, .light_count = 1, .world_light_count = 1};
    R_BuildSetLights(&build, &lamps);
    const R_Draw *lit_pair[2] = {&lit_draw, &plain_draw};
    (void)snprintf(path, sizeof(path), "%s-lit.ppm", argv[1]);
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 124, 124, 124, 3, "the lit quad is brighter near the light");
        expect_pixel(pixels, w, 190, 128, 102, 102, 102, 2, "the unlit quad beside it keeps its colour");
        free(pixels);
    }
    /* A shadow caster between the light and the surface darkens a light that asks for shadows. */
    const R_PointLight shadowing = {{0, 0, 100}, 0.005f, {1, 1, 1}, 1.0f, 2.0f, 1.0f, 0.22f, 0.42f};
    /* A caster of radius 30 half way between the light and the pixel under x = -49.6, almost on the ray: it is inside the
     * full shadow disc, so the light's share is cut to 0.22 and the colour falls from 124 to about 107. */
    const R_ShadowCaster blocker = {{-25.0f, 0.0f, 50.0f}, 30.0f};
    const R_LightSet shadowed = {.lights = &shadowing, .light_count = 1, .world_light_count = 1, .casters = &blocker,
                                 .caster_count = 1, .shadow_quality = R_SHADOW_HIGH};
    R_BuildSetLights(&build, &shadowed);
    (void)snprintf(path, sizeof(path), "%s-shadow.ppm", argv[1]);
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        const unsigned char *under = pixels + ((size_t)128 * w + 64) * 3u;
        check(under[0] >= 104 && under[0] <= 110, "a shadow caster cuts the light's share of the lit quad to about a fifth");
        expect_pixel(pixels, w, 190, 128, 102, 102, 102, 2, "the unlit quad is not shadowed");
        free(pixels);
    }
    /* Low casts no combat light shadow: the same caster leaves the quad as bright as with no caster. */
    R_LightSet frugal = shadowed;
    frugal.shadow_quality = R_SHADOW_LOW;
    R_BuildSetLights(&build, &frugal);
    check(motech_text_format(path, sizeof(path), "%s-shadow-low.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 124, 124, 124, 3, "Low casts no combat light shadow");
        free(pixels);
    }
    /* The level rig on the same grey quad: ambient 0.2 and a sun of 0.6 slanting down, 0.8 along the normal and so 0.85
     * wrapped. Lit, the quad is 0.4 * (0.2 + 0.6 * 0.85) = 0.284, which is 72. A body whose centre stands 92 units above
     * the pixel along the sun's ray, as a standing fighter's does above its feet, leaves 0.35 of the sun: 0.151, which is
     * 39. So does one whose ray passes only its shins, 20 units out from the pixel: the shadow starts at the feet. A body
     * 193 units above, on the next ledge up, leaves no mark. A self lit quad keeps its 102.
     * The last two rows put the post 20 units from the pixel, away from the sun's side. The quad with its normal up is
     * ground: lit it is 63, and the rounded end of the shadow around the feet leaves 35. As a wall it stays lit. */
    static const struct {
        float above, out; /* the body's centre from the pixel: up, and toward the viewer */
        bool self_lit, ground;
        int level;
        const char *what;
        uint32_t tier;
    } rig_rows[] = {
        {92.0f, 92.0f / 0.6f * 0.8f, false, false, 72 - 33, "a standing fighter shadows its floor", R_SHADOW_HIGH},
        {92.0f, 20.0f, false, false, 72 - 33, "a fighter's shadow starts at its feet", R_SHADOW_HIGH},
        {193.0f, 193.0f / 0.6f * 0.8f, false, false, 72, "a body on a ledge leaves no mark on the floor under it",
         R_SHADOW_HIGH},
        {92.0f, 92.0f / 0.6f * 0.8f, true, false, 102, "a self lit surface takes neither the rig's light nor a shadow",
         R_SHADOW_HIGH},
        {65.0f, -20.0f, false, true, 35, "the shadow rounds off around the feet on the ground", R_SHADOW_HIGH},
        {65.0f, -20.0f, false, false, 72, "a surface that is not ground stays lit on the sun's side of the post",
         R_SHADOW_HIGH},
        {65.0f, -20.0f, false, true, 45, "Medium softens the shadow around the feet", R_SHADOW_MEDIUM},
        {65.0f, -20.0f, false, true, 40, "Low puts a round disc on the floor under the body", R_SHADOW_LOW},
        {65.0f, -20.0f, false, true, 63, "Off leaves the floor under the body lit", R_SHADOW_OFF},
        {92.0f, 20.0f, false, false, 72, "Low casts nothing on a surface that is not ground", R_SHADOW_LOW}};
    static const float floor_up[4][3] = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
    const R_PointLight sun = {{0, 0, 0}, 0.0f, {0.6f, 0.6f, 0.6f}, 1.0f, 0.0f, -0.6f, -0.8f, -2.0f};
    for (size_t i = 0; i < sizeof rig_rows / sizeof rig_rows[0]; ++i) {
        const R_ShadowCaster body = {{-49.6f, rig_rows[i].above, rig_rows[i].out}, 41.0f};
        const R_LightSet rigged = {.lights = &sun, .light_count = 1, .world_light_count = 1, .casters = &body,
                                   .caster_count = 1, .rig_count = 1, .rig_ambient = {0.2f, 0.2f, 0.2f},
                                   .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true,
                                   .shadow_quality = rig_rows[i].tier};
        R_BuildSetLights(&build, &rigged);
        rig_marks.on = true;
        rig_marks.self_lit = rig_rows[i].self_lit;
        lit_draw.normals = rig_rows[i].ground ? floor_up : up;
        check(motech_text_format(path, sizeof(path), "%s-rig%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
        rig_marks.on = false;
        if (pixels) {
            expect_pixel(pixels, w, 64, 128, rig_rows[i].level, rig_rows[i].level, rig_rows[i].level, 3, rig_rows[i].what);
            free(pixels);
        }
    }
    /* A flash at arm's length, intensity 30, puts 5.354 on the quad. That clips a plain lit surface to white. A body rolls
     * it off to 5.354 * 0.5 / 5.854 = 0.457, so an olive 0.30, 0.35, 0.15 becomes 124, 141, 71 and stays olive. */
    const R_PointLight flash = {{0, 0, 100}, 0.005f, {1, 1, 1}, 30.0f, 2.0f, 0.0f, 0.22f, 0.42f};
    const R_LightSet flashed = {.lights = &flash, .light_count = 1, .world_light_count = 1};
    const float olive[4] = {0.30f, 0.35f, 0.15f, 1.0f};
    Quad skin;
    make_quad(&skin, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, olive);
    R_Draw skin_draw = lit_draw;
    fill_draw(&skin_draw, &skin, flat);
    skin_draw.normals = up;
    skin_draw.lit = true;
    memcpy(skin_draw.model, lit_draw.model, sizeof skin_draw.model);
    memcpy(skin_draw.projection, lit_draw.projection, sizeof skin_draw.projection);
    const R_Draw *skin_only[1] = {&skin_draw};
    R_BuildSetLights(&build, &flashed);
    check(motech_text_format(path, sizeof(path), "%s-flash.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 255, 255, 255, 1, "a plain lit surface clips under a close flash");
        free(pixels);
    }
    skin_draw.body = true;
    check(motech_text_format(path, sizeof(path), "%s-body.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 124, 141, 71, 3, "a body keeps its colour under a close flash");
        free(pixels);
    }
    /* The first person weapon never shows darker than its floor. A black vertex colour on the untextured (white) quad
     * reads 0.26, which is 66, seen face on, and 0.56, which is 143, seen edge on, where the outline lift is full. The
     * world quad beside it stays black. */
    const float unlit_black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    Quad dark_weapon, dark_world;
    make_quad(&dark_weapon, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, unlit_black);
    make_quad(&dark_world, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, unlit_black);
    lit_draw.vertices = dark_weapon.vertices;
    plain_draw.vertices = dark_world.vertices;
    lit_draw.normals = up;
    lit_draw.weapon_pass = true;
    static const struct {
        float camera[3];
        int level;
        const char *what;
    } floor_rows[] = {{{-49.6f, 0.0f, 100.0f}, 66, "a weapon baked black shows its floor"},
                      {{950.0f, 0.0f, 0.0f}, 143, "a weapon face turned from the eye lifts its outline"}};
    for (size_t i = 0; i < sizeof floor_rows / sizeof floor_rows[0]; ++i) {
        R_LightSet dark = {0};
        memcpy(dark.camera, floor_rows[i].camera, sizeof dark.camera);
        R_BuildSetLights(&build, &dark);
        check(motech_text_format(path, sizeof(path), "%s-weapon-floor%zu.ppm", argv[1], i) == MOTECH_OK,
              "the frame path fits");
        pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
        if (pixels) {
            expect_pixel(pixels, w, 64, 128, floor_rows[i].level, floor_rows[i].level, floor_rows[i].level, 3,
                         floor_rows[i].what);
            expect_pixel(pixels, w, 190, 128, 0, 0, 0, 2, "the world baked black stays black");
            free(pixels);
        }
    }
    /* A black texel lifts with the rest, to 0.3 of the floor, which is 20, or painted teeth in a texture would stand out
     * as holes. */
    const uint8_t black_texels[16] = {0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255};
    const R_MaterialSpec black_def = R_MaterialDefault(R_RegisterTexture(2, 2, black_texels));
    lit_draw.material = R_RegisterMaterial(&black_def);
    const float white_vertex[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    make_quad(&dark_weapon, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, white_vertex);
    const R_LightSet facing_weapon = {.camera = {-49.6f, 0.0f, 100.0f}};
    R_BuildSetLights(&build, &facing_weapon);
    check(motech_text_format(path, sizeof(path), "%s-weapon-black-texel.ppm", argv[1]) == MOTECH_OK,
          "the frame path fits");
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 20, 20, 20, 3, "a black texel of the weapon lifts too");
        free(pixels);
    }
    /* Under the rig the weapon takes half the hue of a red vertex colour and rolls off its brightest channel: the sun and
     * ambient give 0.71, the softened hue (0.761, 0.420, 0.420) reads (0.540, 0.298, 0.298), the roll off (0.516, 0.285,
     * 0.285) and the key light 1.014 of that, (0.523, 0.289, 0.289). The floor takes the room's red too, (0.26, 0.175,
     * 0.175), and eases green and blue up to 0.294: (133, 75, 75). The world takes the whole hue: (181, 58, 58). */
    const float rust[4] = {0.4f, 0.1f, 0.1f, 1.0f};
    make_quad(&dark_weapon, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, rust);
    make_quad(&dark_world, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, rust);
    plain_draw.normals = up;
    plain_draw.lit = true;
    memcpy(plain_draw.model, lit_draw.model, sizeof plain_draw.model);
    memcpy(plain_draw.projection, lit_draw.projection, sizeof plain_draw.projection);
    /* The hue rules are those of a textured surface, so both quads take a white texture. */
    const uint8_t white_texels[16] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    const R_MaterialSpec white_def = R_MaterialDefault(R_RegisterTexture(2, 2, white_texels));
    lit_draw.material = plain_draw.material = R_RegisterMaterial(&white_def);
    /* The camera faces the weapon quad, so no outline lift reaches it. */
    const R_LightSet weapon_rig = {.lights = &sun, .light_count = 1, .world_light_count = 1, .rig_count = 1,
                                   .camera = {-49.6f, 0.0f, 100.0f}, .rig_ambient = {0.2f, 0.2f, 0.2f},
                                   .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true};
    R_BuildSetLights(&build, &weapon_rig);
    rig_marks.on = true;
    rig_marks.self_lit = false;
    check(motech_text_format(path, sizeof(path), "%s-weapon-rig.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    rig_marks.on = false;
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 133, 75, 75, 3, "the weapon under the rig keeps half its baked hue");
        expect_pixel(pixels, w, 190, 128, 181, 58, 58, 3, "the world under the rig keeps its whole baked hue");
        free(pixels);
    }
    R_BuildSetLights(&build, NULL);

    /* Present modes. A window the device presents to offers some and an offscreen target none. Whatever is offered must
     * set and read back, and what is not must fail and leave the mode as it was. */
    check(!Sys_PresentModeSupported((Sys_PresentMode)99) && !Sys_SetPresentMode((Sys_PresentMode)99),
          "a present mode that does not exist is not supported");
    for (int mode = SYS_PRESENT_VSYNC; mode <= SYS_PRESENT_IMMEDIATE; ++mode) {
        const Sys_PresentMode before = Sys_GetPresentMode();
        if (Sys_PresentModeSupported((Sys_PresentMode)mode)) {
            check(Sys_SetPresentMode((Sys_PresentMode)mode) && Sys_GetPresentMode() == (Sys_PresentMode)mode,
                  "a supported present mode sets and reads back");
        } else {
            check(!Sys_SetPresentMode((Sys_PresentMode)mode) && Sys_GetPresentMode() == before,
                  "an unsupported present mode fails and leaves the mode alone");
        }
    }
    printf("native device test: present modes offered here: vsync %d mailbox %d immediate %d\n",
           Sys_PresentModeSupported(SYS_PRESENT_VSYNC), Sys_PresentModeSupported(SYS_PRESENT_MAILBOX),
           Sys_PresentModeSupported(SYS_PRESENT_IMMEDIATE));

    /* Resize. The window changes size, the next frame builds for the size the hook reports, and the capture in memory is
     * that size, with the clear colour at the corner and the draw in the middle. */
    uint32_t window_w = 0, window_h = 0;
    check(Sys_VideoSize(&window_w, &window_h) && window_w == SIZE && window_h == SIZE, "the window is the size asked for");
    if (Sys_SetWindowSize(320, 200)) {
        check(Sys_VideoSize(&window_w, &window_h) && window_w == 320 && window_h == 200, "the window took its new size");
        R_Draw wide_draw;
        fill_draw(&wide_draw, &textured, nearest);
        const R_Draw *wide_one[1] = {&wide_draw};
        (void)snprintf(path, sizeof(path), "%s-resized.ppm", argv[1]);
        pixels = render(&build, wide_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        check(w == 320 && h == 200, "the frame after a resize is the new size");
        if (pixels) {
            expect_pixel(pixels, w, 0, 0, 0, 0, 0, 0, "the clear colour shows at the corner of the resized frame");
            expect_pixel(pixels, w, w / 4, h / 4, 255, 0, 0, 2, "the draw fills the resized frame, red top left");
            free(pixels);
        }
        unsigned char *memory = NULL;
        uint32_t memory_w = 0, memory_h = 0;
        check(Sys_CaptureFrameToMemory(&memory, &memory_w, &memory_h) && memory_w == 320 && memory_h == 200 && memory &&
                  memory[(size_t)(h / 4) * 320 * 3 + (size_t)(w / 4) * 3] == 255,
              "the capture in memory is the resized frame");
        Sys_FreeCapture(memory);
    } else {
        printf("native device test: this window cannot be resized here, resize not checked\n");
    }

    /* A material without a texture samples the one white texture the device made when it opened. It keeps its vertex
     * colour through uploads of no textures, of new textures beside kept ones and of nothing new, at unlike sizes. The
     * first size is past the 16384 edge some devices stop at, and this test needs a device that takes it. */
    R_BuildRelease(&build);
    R_RegistryClear();
    build = (R_Build){0};
    R_MaterialSpec plain_def = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle plain = R_RegisterMaterial(&plain_def);
    check(plain != R_MATERIAL_NONE, "register a material without a texture");
    const float tint[4] = {0.8f, 0.4f, 0.2f, 1.0f};
    Quad tinted, sized;
    make_quad(&tinted, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, tint);
    make_quad(&sized, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, white);
    R_Draw tinted_draw, sized_draw;
    fill_draw(&tinted_draw, &tinted, plain);
    const R_Draw *tinted_one[1] = {&tinted_draw};
    check(motech_text_format(path, sizeof(path), "%s-white-first.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, tinted_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    free(pixels);
    R_Mesh empty_set = R_BuildResources(&build);
    empty_set.texture_count = 0;
    check(Sys_UpdateRenderResources(&empty_set, 0), "a set of no textures uploads");
    check(motech_text_format(path, sizeof(path), "%s-white-empty.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, tinted_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_clip(pixels, w, h, 0.5f, 0.0f, 204, 102, 51, "white fallback after a set of no textures");
        free(pixels);
    }
    const struct {
        uint32_t width, height;
    } sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        uint8_t *quadrants = make_quadrants(sizes[s].width, sizes[s].height);
        const R_TextureHandle handle =
            quadrants ? R_RegisterTexture(sizes[s].width, sizes[s].height, quadrants) : R_TEXTURE_NONE;
        free(quadrants);
        R_MaterialSpec sized_def = R_MaterialDefault(handle);
        sized_def.state.sampler.wrap_u = sized_def.state.sampler.wrap_v = R_WRAP_CLAMP;
        const R_MaterialHandle sized_material = R_RegisterMaterial(&sized_def);
        check(handle != R_TEXTURE_NONE && sized_material != R_MATERIAL_NONE, "register a sized texture");
        fill_draw(&sized_draw, &sized, sized_material);
        const R_Draw *both[2] = {&sized_draw, &tinted_draw};
        /* The first pass adds the texture, the second uploads the same set again with every texture kept. */
        for (int again = 0; again < 2; ++again) {
            if (again) {
                const R_Mesh same = R_BuildResources(&build);
                check(Sys_UpdateRenderResources(&same, same.texture_count), "a set with nothing new uploads");
            }
            check(motech_text_format(path, sizeof(path), "%s-white-%ux%u-%d.ppm", argv[1], sizes[s].width,
                                     sizes[s].height, again) == MOTECH_OK,
                  "the frame path fits");
            pixels = render(&build, both, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
            if (pixels) {
                expect_clip(pixels, w, h, -0.7f, 0.25f, 255, 0, 0, "sized texture, top left");
                expect_clip(pixels, w, h, -0.3f, 0.25f, 0, 255, 0, "sized texture, top right");
                expect_clip(pixels, w, h, -0.7f, -0.25f, 0, 0, 255, "sized texture, bottom left");
                expect_clip(pixels, w, h, -0.3f, -0.25f, 255, 255, 0, "sized texture, bottom right");
                expect_clip(pixels, w, h, 0.5f, 0.0f, 204, 102, 51, "white fallback beside a sized texture");
                free(pixels);
            }
        }
    }

    R_BuildRelease(&build);
    R_RegistryClear();
    Sys_Shutdown();
    if (failures) {
        (void)fprintf(stderr, "native device test: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native device test: native draws rendered and read back; shutdown complete");
    return EXIT_SUCCESS;
}
