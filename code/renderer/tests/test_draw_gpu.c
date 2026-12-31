/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native draws through the GPU backend: registry textures, depth between draws, vertex factor fog and the three point
 * filter, read back from the frame. The expected pixels are worked out by hand from the draws, so no other renderer is
 * needed to judge them. Needs a device, like test_gpu. */
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "renderer/r_outline.h"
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

/* A picture's path holds the whole of its name. */
static void named(int written, size_t room) {
    check(written > 0 && (size_t)written < room, "a picture has its name");
}

/* Reads a P6 file Sys_CaptureFrame wrote. Returns the pixels (3 bytes each) and the size, or NULL. */
static unsigned char *read_ppm(const char *path, unsigned *width, unsigned *height) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    unsigned maxv = 0;
    if (fgetc(file) != 'P' || fgetc(file) != '6' || !ppm_space(read_field(file, width)) ||
        !ppm_space(read_field(file, height)) || read_field(file, &maxv) != '\n' || maxv != 255 || !*width || !*height) {
        check(fclose(file) == 0, "a picture closes");
        return NULL;
    }
    const size_t bytes = (size_t)*width * *height * 3u;
    unsigned char *pixels = malloc(bytes);
    if (pixels && fread(pixels, 1, bytes, file) != bytes) {
        free(pixels);
        pixels = NULL;
    }
    check(fclose(file) == 0, "a picture closes");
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
    bool casts; /* the first pass is the body that the shadow tiles name */
    bool pickup;
    bool body;
    bool baked; /* the lit passes are walls of the bake */
    const R_BodyLight *around;
} rig_marks;

/* The row that shades the lit passes of the next frame as previews, counted from 1, or 0, and the way to their light. */
static struct {
    uint32_t row;
    float toward[3];
} own_marks;

/* The light of the lit passes of the next frame as previews with a light behind them, seen from the front, or NULL. */
static const R_LightState *behind_light;
/* The light set of that frame: the one outline that the light behind shows on. */
static MoTechLightRow outline_rows[R_OUTLINE_ROWS];
static const R_LightSet outlined = {.lights = outline_rows, .outline_count = 1};

/* The normal map of every pass of the next frames, counted from 1, or 0, and the light of a relief pass. */
static struct {
    uint32_t map;
    bool relief;
    float toward[3];
} map_marks;

/* The image, counted from 1, or 0, that every pass of the next frames fades into, and how much of it shows. */
static struct {
    uint32_t next;
    float share;
} fade_marks;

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
    if (ok && rig_marks.casts)
        list.passes[0].shadow_caster = 1;
    for (size_t i = 0; ok && rig_marks.on && i < list.pass_count; ++i) {
        list.passes[i].rig = list.passes[i].lit;
        list.passes[i].self_lit = list.passes[i].lit && rig_marks.self_lit;
        list.passes[i].pickup = list.passes[i].lit && rig_marks.pickup;
        list.passes[i].body = list.passes[i].lit && rig_marks.body;
        list.passes[i].body_light = rig_marks.around;
        list.passes[i].baked = list.passes[i].lit && rig_marks.baked;
    }
    for (size_t i = 0; ok && own_marks.row && i < list.pass_count; ++i) {
        R_Pass *pass = &list.passes[i];
        if (!pass->lit)
            continue;
        pass->own_shadow = own_marks.row;
        pass->lighting = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.6f, 0.6f, 0.6f}};
        memcpy(pass->lighting.diffuse_direction, own_marks.toward, sizeof own_marks.toward);
    }
    for (size_t i = 0; ok && behind_light && i < list.pass_count; ++i) {
        R_Pass *pass = &list.passes[i];
        pass->ui = true;
        pass->lighting = *behind_light;
        pass->outline = behind_light->rim > 0.0f ? 1u : 0u;
        memcpy(pass->eye, (const float[3]){0.0f, 0.0f, 100000.0f}, sizeof pass->eye);
    }
    static R_Material mapped;
    for (size_t i = 0; ok && map_marks.map && i < list.pass_count; ++i) {
        R_Pass *pass = &list.passes[i];
        check(pass->mesh.material_count == 1, "a mapped draw has one material");
        mapped = pass->mesh.materials[0];
        mapped.normal_map = map_marks.map;
        pass->mesh.materials = &mapped;
        pass->relief = map_marks.relief;
        pass->lighting = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.6f, 0.6f, 0.6f}};
        memcpy(pass->lighting.diffuse_direction, map_marks.toward, sizeof map_marks.toward);
    }
    static R_Material fading;
    for (size_t i = 0; ok && fade_marks.next && i < list.pass_count; ++i) {
        R_Pass *pass = &list.passes[i];
        check(pass->mesh.material_count == 1, "a fading draw has one material");
        fading = pass->mesh.materials[0];
        fading.later_texture[0] = fading.later_texture[1] = fade_marks.next;
        fading.clock_rate = 1.0f;
        pass->mesh.materials = &fading;
        list.clock_passed = fade_marks.share;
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

enum { SLICES = 32 };

/* Draws the outline of a body as the model renderer does, all of its parts through the view of the first. */
static void outline_draw(const R_Draw *const *parts, size_t count) {
    R_OutlinePart own[2] = {0};
    check(count <= 2, "a body of the test has one part or two");
    if (count > 2)
        return;
    for (size_t i = 0; i < count; ++i)
        own[i] = (R_OutlinePart){.next = i + 1 < count ? &own[i + 1] : NULL, .vertices = parts[i]->vertices,
                                 .indices = parts[i]->indices, .index_count = (uint32_t)parts[i]->index_count};
    R_OutlineDraw(parts[0]->projection, own, outline_rows);
}

/* The mean and the most brightness of the rows of a picture between two heights of clip space, in its middle column. */
typedef struct {
    float mean, most;
} Band;

static Band band(const unsigned char *pixels, unsigned width, unsigned height, float low, float high) {
    const unsigned from = (unsigned)((1.0f - high) * 0.5f * (float)height), to = (unsigned)((1.0f - low) * 0.5f * (float)height);
    float sum = 0.0f, most = 0.0f;
    for (unsigned y = from; y < to; ++y) {
        const unsigned char *p = pixels + ((size_t)y * width + width / 2u) * 3u;
        const float bright = 0.2126f * (float)p[0] + 0.7152f * (float)p[1] + 0.0722f * (float)p[2];
        sum += bright;
        most = fmaxf(most, bright);
    }
    return (Band){to > from ? sum / (float)(to - from) : 0.0f, most};
}

/* The most that one pixel of a row of a picture differs from the one before it, in the middle half of the row. */
static float unevenness(const unsigned char *pixels, unsigned width, unsigned height, float at) {
    const unsigned y = (unsigned)((1.0f - at) * 0.5f * (float)height);
    float most = 0.0f;
    for (unsigned x = width / 4u + 1u; x < width * 3u / 4u; ++x) {
        const unsigned char *p = pixels + ((size_t)y * width + x) * 3u;
        for (int k = 0; k < 3; ++k)
            most = fmaxf(most, fabsf((float)p[k] - (float)p[k - 3]));
    }
    return most;
}

/* A shoulder under the light of a bay: half of a round bar that lies across the picture. The light is that of Preview_BayLight and the
 * skin shows as bright as in the picture of the design, 130. Its edge there is 1.64 times as bright at its peak, where the light of the
 * draw alone gives about the brightness of the skin. That edge has no notch along its length. The front and the foot of the bar
 * keep their colour. */
static void check_shoulder(R_Build *build, const char *prefix) {
    static const uint8_t skin[4] = {195, 142, 112, 255};
    static constexpr float RADIUS = 0.6f;
    R_LightState bay = {.enabled = true, .ambient = {64.0f / 255.0f, 70.0f / 255.0f, 82.0f / 255.0f},
                        .diffuse_color = {182.0f / 255.0f, 174.0f / 255.0f, 162.0f / 255.0f},
                        .diffuse_direction = {0.282f, 0.763f, 0.581f}, .rim_direction = {0.351f, 0.619f, -0.702f}};
    const R_MaterialSpec spec = R_MaterialDefault(R_RegisterTexture(1, 1, skin));
    R_Vertex vertices[(SLICES + 1) * 2];
    float normals[(SLICES + 1) * 2][3];
    uint32_t indices[SLICES * 6];
    for (int i = 0; i < (SLICES + 1) * 2; ++i) {
        const int slice = i / 2;
        const float turn = ((float)slice / (float)SLICES - 0.5f) * 3.14159265f;
        const float normal[3] = {0.0f, sinf(turn), cosf(turn)};
        vertices[i] = (R_Vertex){.position = {i % 2 ? 0.9f : -0.9f, RADIUS * normal[1], 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}};
        R_LightShadeVertex(&bay, normal, vertices[i].color);
        memcpy(normals[i], normal, sizeof normals[i]);
    }
    for (int i = 0; i < SLICES * 6; ++i) {
        static const uint32_t corners[6] = {0, 1, 3, 0, 3, 2};
        indices[i] = (uint32_t)(i / 6) * 2u + corners[i % 6];
    }
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = ((size_t)SLICES + 1u) * 2u;
    draw.indices = indices;
    draw.index_count = (size_t)SLICES * 6u;
    draw.material = R_RegisterMaterial(&spec);
    draw.normals = (const float (*)[3])normals;
    draw.lit = true;
    const R_Draw *one[1] = {&draw};
    outline_draw(one, 1);
    R_BuildSetLights(build, &outlined);
    float uneven = 0.0f;
    Band edge[2] = {0}, under[2] = {0}, front[2] = {0}, foot[2] = {0};
    for (int on = 0; on < 2; ++on) {
        char path[1024];
        unsigned w = 0, h = 0;
        bay.rim = on ? 1.0f : 0.0f;
        behind_light = &bay;
        check(motech_text_format(path, sizeof(path), "%s-shoulder%d.ppm", prefix, on) == MOTECH_OK, "the frame path fits");
        unsigned char *pixels = render(build, one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        behind_light = NULL;
        if (!pixels)
            return;
        edge[on] = band(pixels, w, h, 0.9f * RADIUS, 0.99f * RADIUS);
        under[on] = band(pixels, w, h, 0.4f * RADIUS, 0.6f * RADIUS);
        front[on] = band(pixels, w, h, -0.2f * RADIUS, 0.2f * RADIUS);
        foot[on] = band(pixels, w, h, -0.99f * RADIUS, -0.8f * RADIUS);
        for (int step = 0; step < 10; ++step) /* from 0.8 to 0.98 of the radius */
            uneven = fmaxf(uneven, unevenness(pixels, w, h, (0.8f + 0.02f * (float)step) * RADIUS));
        free(pixels);
    }
    const float before = edge[0].most / under[0].mean, after = edge[1].most / under[1].mean;
    printf("shoulder to skin: %.2f without the light behind, %.2f with it\n", (double)before, (double)after);
    check(fabsf(under[0].mean - 130.0f) < 15.0f && before < 1.25f, "the light of the draw alone draws no edge");
    check(after >= 1.55f && after <= 1.9f, "the light behind draws the edge of the design");
    check(fabsf(front[1].mean - front[0].mean) < 1.0f && fabsf(foot[1].mean - foot[0].mean) < 1.0f, "and leaves the front and the foot");
    check(uneven <= 1.0f, "the edge has no notch along its length");
}

/* A quad that faces the eye, between two heights, with the colour of the skin under the light of a bay. */
static void chest_quad(R_Vertex v[4], float normals[4][3], const R_LightState *bay, float low, float high) {
    static const float ahead[3] = {0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 4; ++i) {
        v[i] = (R_Vertex){.position = {i % 2 ? 0.9f : -0.9f, i / 2 ? high : low, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}};
        R_LightShadeVertex(bay, ahead, v[i].color);
        memcpy(normals[i], ahead, sizeof normals[i]);
    }
}

/* A strap across a chest: a thin half round bar just ahead of a flat chest that reaches well over it. Its upper side is edge on
 * to the eye and faces the light behind, as the outline of a shoulder does, but beside it in the picture is the chest. So it
 * looks as with no light behind. Without the chest it is an outline and has its edge. */
static void check_strap(R_Build *build, const char *prefix) {
    static const uint8_t skin[4] = {195, 142, 112, 255};
    static constexpr float RADIUS = 0.12f, AHEAD = 0.02f;
    R_LightState bay = {.enabled = true, .ambient = {64.0f / 255.0f, 70.0f / 255.0f, 82.0f / 255.0f},
                        .diffuse_color = {182.0f / 255.0f, 174.0f / 255.0f, 162.0f / 255.0f},
                        .diffuse_direction = {0.282f, 0.763f, 0.581f}, .rim_direction = {0.351f, 0.619f, -0.702f}};
    const R_MaterialSpec spec = R_MaterialDefault(R_RegisterTexture(1, 1, skin));
    const R_MaterialHandle material = R_RegisterMaterial(&spec);
    R_Vertex strap[(SLICES + 1) * 2], chest[4];
    float strap_normals[(SLICES + 1) * 2][3], chest_normals[4][3];
    uint32_t strap_indices[SLICES * 6];
    static const uint32_t chest_indices[6] = {0, 1, 3, 0, 3, 2};
    for (int i = 0; i < (SLICES + 1) * 2; ++i) {
        const int slice = i / 2;
        const float turn = ((float)slice / (float)SLICES - 0.5f) * 3.14159265f;
        const float normal[3] = {0.0f, sinf(turn), cosf(turn)};
        strap[i] = (R_Vertex){.position = {i % 2 ? 0.9f : -0.9f, RADIUS * normal[1], AHEAD + RADIUS * normal[2]},
                              .color = {1.0f, 1.0f, 1.0f, 1.0f}};
        R_LightShadeVertex(&bay, normal, strap[i].color);
        memcpy(strap_normals[i], normal, sizeof strap_normals[i]);
    }
    for (int i = 0; i < SLICES * 6; ++i) {
        static const uint32_t corners[6] = {0, 1, 3, 0, 3, 2};
        strap_indices[i] = (uint32_t)(i / 6) * 2u + corners[i % 6];
    }
    chest_quad(chest, chest_normals, &bay, -0.8f, 0.8f);
    R_Draw parts[2];
    for (int i = 0; i < 2; ++i) {
        R_DrawInit(&parts[i]);
        parts[i].vertices = i ? chest : strap;
        parts[i].vertex_count = i ? 4 : (SLICES + 1) * 2;
        parts[i].indices = i ? chest_indices : strap_indices;
        parts[i].index_count = i ? 6 : SLICES * 6;
        parts[i].material = material;
        parts[i].normals = i ? (const float (*)[3])chest_normals : (const float (*)[3])strap_normals;
        parts[i].lit = true;
        /* The eye stands at +z, so what is nearer to it takes the lesser depth and the strap lies in front of the chest. */
        parts[i].projection[10] = -0.5f;
        parts[i].projection[14] = 0.5f;
    }
    const R_Draw *both[2] = {&parts[0], &parts[1]};
    R_BuildSetLights(build, &outlined);
    /* No light behind, the light behind, and the light behind with no chest. */
    static const struct {
        float rim;
        uint32_t parts;
    } runs[3] = {{0.0f, 2}, {1.0f, 2}, {1.0f, 1}};
    float most[3] = {0};
    for (int i = 0; i < 3; ++i) {
        char path[1024];
        unsigned w = 0, h = 0;
        bay.rim = runs[i].rim;
        behind_light = &bay;
        outline_draw(both, runs[i].parts);
        check(motech_text_format(path, sizeof(path), "%s-strap%d.ppm", prefix, i) == MOTECH_OK, "the frame path fits");
        unsigned char *pixels = render(build, both, runs[i].parts, R_TEXFILTER_HARDWARE, path, &w, &h);
        behind_light = NULL;
        if (!pixels)
            break;
        most[i] = band(pixels, w, h, 0.85f * RADIUS, 0.99f * RADIUS).most;
        free(pixels);
    }
    printf("strap edge: %.0f with no light behind, %.0f on the chest, %.0f with no chest\n", (double)most[0], (double)most[1],
           (double)most[2]);
    check(fabsf(most[1] - most[0]) < 1.0f, "a strap on the chest takes nothing of the light behind");
    check(most[2] > most[0] + 30.0f, "with no chest beside it the strap is an outline");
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
    named(snprintf(path, sizeof(path), "%s-texture.ppm", argv[1]), sizeof(path));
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
    named(snprintf(path, sizeof(path), "%s-three-point.ppm", argv[1]), sizeof(path));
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
    named(snprintf(path, sizeof(path), "%s-depth.ppm", argv[1]), sizeof(path));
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
    named(snprintf(path, sizeof(path), "%s-fog.ppm", argv[1]), sizeof(path));
    pixels = render(&build, fog_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, w / 2, h / 2, 128, 0, 128, 3, "vertex factor fog mixes red toward blue by the alpha");
        free(pixels);
    }

    /* Linear depth fog on a floor that runs from far behind the eye to near the far plane: clear underfoot, fogged far off. */
    const float near_at = 16.0f, far_at = 3000.0f;
    Quad floor_quad;
    make_quad(&floor_quad, -4000.0f, -60.0f, 4000.0f, -60.0f, 0.0f, red);
    for (int i = 0; i < 4; ++i)
        floor_quad.vertices[i].position[2] = i < 2 ? -2900.0f : 3000.0f;
    R_Draw floor_draw;
    fill_draw(&floor_draw, &floor_quad, flat);
    floor_draw.projection[10] = -(far_at + near_at) / (far_at - near_at);
    floor_draw.projection[11] = -1.0f;
    floor_draw.projection[14] = -2.0f * far_at * near_at / (far_at - near_at);
    floor_draw.projection[15] = 0.0f;
    floor_draw.fog = (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0, 0, 1, 1},
                                  .near_plane = 0.97f, .far_plane = 1.0f};
    const R_Draw *floor_one[1] = {&floor_draw};
    named(snprintf(path, sizeof(path), "%s-fog-floor.ppm", argv[1]), sizeof(path));
    pixels = render(&build, floor_one, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_clip(pixels, w, h, 0.0f, -0.9f, 255, 0, 0, "the floor underfoot has no fog");
        expect_clip(pixels, w, h, 0.7f, -0.5f, 255, 0, 0, "the floor a little ahead has no fog");
        const unsigned char *away = pixels + ((size_t)(unsigned)(0.515f * (float)h) * w + w / 2) * 3u;
        check(away[2] > 180 && away[0] < 75, "the far floor is in the fog");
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
    named(snprintf(path, sizeof(path), "%s-incremental.ppm", argv[1]), sizeof(path));
    pixels = render(&build, pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    check(build.table_changed && build.first_new == 1, "the second texture is the only new one in the table");
    if (pixels) {
        expect_pixel(pixels, w, 40, 100, 255, 0, 0, 2, "the kept first texture still draws, red top left");
        expect_pixel(pixels, w, 90, 160, 255, 255, 0, 2, "the kept first texture still draws, yellow bottom right");
        expect_pixel(pixels, w, 190, 128, 0, 255, 255, 2, "the new texture draws, cyan");
        free(pixels);
    }

    /* An animated texture fades into its next image under the hardware filter and the three point filter: at a texel centre
     * the pixel is the mix of the two texels, whole at the ends. */
    for (int three_point = 0; three_point < 2; ++three_point) {
        const uint32_t filter = three_point ? R_TEXFILTER_THREE_POINT : R_TEXFILTER_HARDWARE;
        fill_draw(&draw, &textured, three_point ? linear : nearest);
        for (int quarter = 0; quarter <= 4; ++quarter) {
            fade_marks.next = 2;
            fade_marks.share = (float)quarter / 4.0f;
            named(snprintf(path, sizeof(path), "%s-fade-%d-%d.ppm", argv[1], three_point, quarter), sizeof(path));
            pixels = render(&build, one, 1, filter, path, &w, &h);
            fade_marks.next = 0;
            if (pixels) {
                const int in = 255 * quarter / 4, out = 255 - in;
                expect_pixel(pixels, w, w / 4, h / 4, out, in, in, 2, "red fades into cyan");
                expect_pixel(pixels, w, 3 * w / 4, 3 * h / 4, out, 255, in, 2, "yellow fades into cyan");
                free(pixels);
            }
        }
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
            named(snprintf(path, sizeof(path), "%s-mesh-%s.ppm", argv[1], meshes[m].name), sizeof(path));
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
        named(snprintf(path, sizeof(path), "%s-glyph%zu.ppm", argv[1], index), sizeof(path));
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
    /* A lit quad. One lamp 100 units above the quad's middle, reach 200, size 50, strength 11160, over a grey surface of
     * 0.4. The pixel under x = -49.6 is 111.6 away and faces it by 0.896: the fade is (1 - (111.6 / 200)^4)^2 = 0.815, the
     * light 11160 * 0.815 / (111.6^2 + 50^2) / pi * 0.896 = 0.1735, which the surface takes 0.4 of. The colour is
     * 0.4 + 0.0694 * 0.6 = 0.442, which is 113. The unlit quad beside it stays 0.4, which is 102. */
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
    const MoTechLightRow lamp = {.position = {0, 0, 100}, .inverse_range = 0.005f, .radiance = {11160, 11160, 11160},
                                 .source_radius = 50.0f, .outer_cosine = -2.0f};
    const R_LightSet lamps = {.lights = &lamp, .light_count = 1, .world_light_count = 1};
    R_BuildSetLights(&build, &lamps);
    const R_Draw *lit_pair[2] = {&lit_draw, &plain_draw};
    named(snprintf(path, sizeof(path), "%s-lit.ppm", argv[1]), sizeof(path));
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 113, 113, 113, 3, "the lit quad is brighter near the light");
        expect_pixel(pixels, w, 190, 128, 102, 102, 102, 2, "the unlit quad beside it keeps its colour");
        free(pixels);
    }
    /* A real shadow has the shape of its body. The body is a triangle 80 units over the plane, beside the quad, and the sun
     * slants by 45 degrees, so its shadow falls on the quad moved by 80. It covers the upper right of a box around
     * (-40, 0). The points (-25, 15) and (-55, -15) are as far from that middle as each other, so no disc and no ball can
     * darken the first and leave the second. Under the rig of sky 0.2 and sun 0.6 at a cosine of 0.707 the lit point is
     * 0.4 * 0.624 = 0.250, which is 64, and the dark one 0.4 * 0.2, which is 20. A level in its
     * original light shows 102 at both, for no light of ours stands in for its own. */
    const MoTechLight slant = {.type = MOTECH_LIGHT_DIRECTIONAL,
                               .direction = {-0.70710678f, 0.0f, -0.70710678f},
                               .color = {1.0f, 1.0f, 1.0f},
                               .intensity = 0.6f * 3.14159265f};
    const MoTechShadowCaster triangle = {.center = {40.0f, 0.0f, 80.0f}, .radius = 45.0f, .id = 1};
    const MoTechVec3 eye = {0.0f, 0.0f, 300.0f};
    Quad body_quad;
    make_quad(&body_quad, 0.1f, -0.3f, 0.7f, 0.3f, 0.8f, grey);
    R_Draw body_draw = lit_draw;
    body_draw.vertices = body_quad.vertices;
    body_draw.indices = body_quad.indices;
    body_draw.index_count = 3; /* the corners top left, top right and bottom right */
    const R_Draw *shadow_trio[3] = {&body_draw, &plain_draw, &lit_draw};
    static const struct {
        uint32_t tier, atlas, tile;
        bool rig, self_lit;
        int dark, bright;
        const char *what;
    } shadow_rows[] = {{R_SHADOW_LOW, 512, 256, true, false, 20, 64, "Low casts the shape of the body"},
                       {R_SHADOW_MEDIUM, 1024, 256, true, false, 20, 64, "Medium casts the shape of the body"},
                       {R_SHADOW_HIGH, 2048, 256, true, false, 20, 64, "High casts the shape of the body"},
                       {R_SHADOW_OFF, 0, 0, true, false, 64, 64, "Off casts nothing"},
                       {R_SHADOW_HIGH, 2048, 256, true, true, 102, 102, "a self lit surface takes no light and no shadow"},
                       {R_SHADOW_LOW, 512, 256, false, false, 102, 102, "no body shades a level in its original light"}};
    for (size_t i = 0; i < sizeof shadow_rows / sizeof shadow_rows[0]; ++i) {
        MoTechShadowPlan plan = {0};
        if (shadow_rows[i].tier != R_SHADOW_OFF) {
            const MoTechShadowRequest request = {.lights = &slant, .casters = &triangle, .eyes = &eye, .light_count = 1,
                                                 .caster_count = 1, .eye_count = 1,
                                                 .budget = {.atlas_side = shadow_rows[i].atlas,
                                                            .tile_side_max = shadow_rows[i].tile,
                                                            .tile_side_min = shadow_rows[i].tile,
                                                            .tile_count = 4,
                                                            .tiles_per_caster = 1,
                                                            .throw_length = 300.0f}};
            check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 1, "the shadow has a tile");
        }
        MoTechLightRow row;
        check(motech_light_pack(&slant, 0, NULL, &plan, &row) == MOTECH_OK, "the sun packs");
        const R_LightSet shaded = {.lights = &row, .light_count = 1, .world_light_count = 1, .tiles = plan.tiles,
                                   .tile_count = plan.tile_count, .atlas_side = shadow_rows[i].atlas, .rig_count = 1,
                                   .rig_sky = {0.2f, 0.2f, 0.2f}, .rig_ground = {0.2f, 0.2f, 0.2f}, .rig_ceiling = 1.0f,
                                   .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = shadow_rows[i].rig,
                                   .shadow_quality = shadow_rows[i].tier};
        R_BuildSetLights(&build, &shaded);
        rig_marks.on = shadow_rows[i].rig;
        rig_marks.self_lit = shadow_rows[i].self_lit;
        rig_marks.casts = true;
        check(motech_text_format(path, sizeof(path), "%s-shadow%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, shadow_trio, 3, R_TEXFILTER_HARDWARE, path, &w, &h);
        rig_marks.on = rig_marks.casts = false;
        if (pixels) {
            expect_pixel(pixels, w, 96, 108, shadow_rows[i].dark, shadow_rows[i].dark, shadow_rows[i].dark, 3,
                         shadow_rows[i].what);
            expect_pixel(pixels, w, 57, 147, shadow_rows[i].bright, shadow_rows[i].bright, shadow_rows[i].bright, 3,
                         "the light passes beside the body");
            free(pixels);
        }
    }
    /* Two suns throw two shadows of one body, and each takes the light of its own sun times the strength of its tile. The second
     * sun moves the shadow by 80 and up by 15, so there are points under both, under one and under none. What is wanted comes
     * from MoTech's own reading of the tiles and from the shape of the triangle, so the shader has to agree with both. */
    {
        MoTechLight suns[2] = {slant, slant};
        suns[0].intensity = 0.3f * 3.14159265f;
        suns[1].intensity = 0.15f * 3.14159265f;
        suns[1].direction = motech_vec3_normalize((MoTechVec3){-80.0f, 15.0f, -80.0f});
        static const float strengths[3][2] = {{1.0f, 1.0f}, {1.0f, 0.5f}, {0.0f, 1.0f}};
        static const struct {
            float x, y;
            bool held[2];
            const char *what;
        } spots[] = {{-55.0f, -15.0f, {false, false}, "no shadow lies beside both"},
                     {-30.0f, -2.0f, {true, false}, "the shadow of the first sun leaves the light of the second"},
                     {-30.0f, 37.0f, {false, true}, "the shadow of the second sun leaves the light of the first"},
                     {-25.0f, 15.0f, {true, true}, "where they cross both take their own"}};
        for (size_t i = 0; i < 3; ++i) {
            const MoTechShadowRequest request = {.lights = suns, .casters = &triangle, .eyes = &eye, .light_count = 2,
                                                 .caster_count = 1, .eye_count = 1,
                                                 .budget = {.atlas_side = 2048, .tile_side_max = 256, .tile_side_min = 256,
                                                            .tile_count = 4, .tiles_per_caster = 2, .throw_length = 300.0f}};
            MoTechShadowPlan plan = {0};
            MoTechLightRow rows[2];
            check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 2 && plan.left_out == 0,
                  "each sun has a tile of the body");
            for (uint32_t n = 0; n < 2; ++n) {
                check(plan.tiles[n].light == (float)n && plan.tiles[n].strength == 1.0f, "and its whole shadow");
                plan.tiles[n].strength = strengths[i][n];
                check(motech_light_pack(&suns[n], n, NULL, &plan, &rows[n]) == MOTECH_OK, "a sun packs");
            }
            const R_LightSet pair = {.lights = rows, .light_count = 2, .world_light_count = 2, .tiles = plan.tiles,
                                     .tile_count = plan.tile_count, .atlas_side = 2048, .rig_count = 2,
                                     .rig_sky = {0.2f, 0.2f, 0.2f}, .rig_ground = {0.2f, 0.2f, 0.2f}, .rig_ceiling = 1.0f,
                                     .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true,
                                     .shadow_quality = R_SHADOW_HIGH};
            R_BuildSetLights(&build, &pair);
            rig_marks.on = rig_marks.casts = true;
            check(motech_text_format(path, sizeof(path), "%s-two-shadows%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
            pixels = render(&build, shadow_trio, 3, R_TEXFILTER_HARDWARE, path, &w, &h);
            rig_marks.on = rig_marks.casts = false;
            for (size_t s = 0; pixels && s < sizeof spots / sizeof spots[0]; ++s) {
                float light = 0.2f;
                for (uint32_t n = 0; n < 2; ++n) {
                    MoTechVec3 at;
                    const bool inside = motech_shadow_project(&plan.tiles[n], (MoTechVec3){spots[s].x, spots[s].y, 0.0f},
                                                              (MoTechVec3){0.0f, 0.0f, 1.0f}, &at);
                    check(inside || !spots[s].held[n], "a point in a shadow lies in its tile");
                    light += suns[n].intensity / 3.14159265f * -suns[n].direction.z *
                             (spots[s].held[n] ? 1.0f - plan.tiles[n].strength : 1.0f);
                }
                const int want = (int)lroundf(0.4f * light * 255.0f);
                expect_pixel(pixels, w, (unsigned)(128.0f + spots[s].x * 1.28f), (unsigned)(128.0f - spots[s].y * 1.28f), want,
                             want, want, 3, spots[s].what);
            }
            free(pixels);
        }
    }
    /* A preview shades itself by the light in its colours. The light is 0.2 from all sides and 0.6 from the way of the sun, at a
     * cosine of 0.707: 0.624 in all. Where the body holds the sun off, the quad keeps 0.22 of 0.644 of its 0.4, which is 35. */
    {
        const MoTechShadowRequest request = {.lights = &slant, .casters = &triangle, .eyes = &eye, .light_count = 1,
                                             .caster_count = 1, .eye_count = 1,
                                             .budget = {.atlas_side = 1024, .tile_side_max = 256, .tile_side_min = 256,
                                                        .tile_count = 8, .tiles_per_caster = 1, .throw_length = 300.0f}};
        MoTechShadowPlan plan = {0};
        MoTechLightRow row;
        check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 1 &&
                  motech_light_pack(&slant, 0, NULL, &plan, &row) == MOTECH_OK,
              "the preview has a tile");
        const R_LightSet preview = {.lights = &row, .preview_count = 1, .tiles = plan.tiles, .tile_count = plan.tile_count,
                                    .atlas_side = 1024, .shadow_quality = R_SHADOW_LOW, .soft = true};
        R_BuildSetLights(&build, &preview);
        own_marks.row = 1;
        memcpy(own_marks.toward, (const float[3]){0.70710678f, 0.0f, 0.70710678f}, sizeof own_marks.toward);
        rig_marks.casts = true;
        check(motech_text_format(path, sizeof(path), "%s-preview-shadow.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, shadow_trio, 3, R_TEXFILTER_HARDWARE, path, &w, &h);
        own_marks.row = 0;
        rig_marks.casts = false;
        if (pixels) {
            expect_pixel(pixels, w, 96, 108, 35, 35, 35, 3, "a preview casts its shadow on itself");
            expect_pixel(pixels, w, 57, 147, 102, 102, 102, 3, "and keeps its colour in the light");
            free(pixels);
        }
    }
    /* A flash at arm's length, 30 times the lamp above, puts 5.2 on the quad. It bends under its ceiling and keeps the hue of
     * the surface, so an olive 0.30, 0.35, 0.15 becomes 213, 237, 121 and never clips to white. */
    const MoTechLightRow flash = {.position = {0, 0, 100}, .inverse_range = 0.005f, .radiance = {334800, 334800, 334800},
                                  .source_radius = 50.0f, .outer_cosine = -2.0f};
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
        expect_pixel(pixels, w, 64, 128, 213, 237, 121, 3, "a surface keeps its colour under a close flash");
        free(pixels);
    }
    /* One lamp of the level gives a wall no more than 0.72 at any distance, and the angle still shades it. So the flash above,
     * as a lamp of the level, gives the wall of 0.4 there 0.72 * 0.896 = 0.645, which reads 66. The lamp of 0.1735 is under
     * that and reads 18 as before. A body and a light that is not of the level keep all 5.2, which bends under the ceiling to
     * 0.990 and reads 252. */
    static const struct {
        bool close, body, level;
        int want;
        const char *what;
    } near_rows[] = {{true, false, true, 66, "a lamp close to a wall leaves it under the ceiling"},
                     {false, false, true, 18, "a lamp farther off lights it as before"},
                     {true, true, true, 252, "a body takes all of a lamp"},
                     {true, false, false, 252, "a light that is not of the level keeps its strength"}};
    make_quad(&skin, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, grey);
    for (size_t i = 0; i < sizeof near_rows / sizeof near_rows[0]; ++i) {
        const R_LightSet room = {.lights = near_rows[i].close ? &flash : &lamp, .light_count = 1, .world_light_count = 1,
                                 .rig_count = near_rows[i].level ? 1 : 0, .camera = {-49.6f, 0.0f, 300.0f}, .rig_ceiling = 1.0f,
                                 .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true};
        R_BuildSetLights(&build, &room);
        rig_marks.on = true;
        rig_marks.self_lit = false;
        rig_marks.body = near_rows[i].body;
        check(motech_text_format(path, sizeof(path), "%s-near%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        rig_marks.on = rig_marks.body = false;
        if (pixels) {
            expect_pixel(pixels, w, 64, 128, near_rows[i].want, near_rows[i].want, near_rows[i].want, 3, near_rows[i].what);
            free(pixels);
        }
    }
    /* A pickup of 0.4 in a black corner takes a light of 0.051, which the screen shows as 0.25, so it reads 26 and never black.
     * In a dim red room, 0.2 beside 0.05, that light turns red at the same brightness: 36 beside 22. Its outline takes 0.18 of
     * linear light more, of which 0.4 gives back 0.133, so it reads 52. A black item shows no outline, since that light passes
     * its paint. In a level with a light profile the light itself is linear, so 0.051 of 0.133 shows as 20. Of the lamp above,
     * which gives 0.174 there, it takes half. */
    static const R_BodyLight dark_air = {.level = 1.0f};
    static const struct {
        float sky[3], camera[3], paint;
        bool linear, lamp;
        int want[3];
        const char *what;
    } pickup_rows[] = {
        {{0.0f, 0.0f, 0.0f}, {-49.6f, 0.0f, 300.0f}, 0.4f, false, false, {26, 26, 26}, "a pickup in a black corner stays readable"},
        {{0.2f, 0.05f, 0.05f}, {-49.6f, 0.0f, 300.0f}, 0.4f, false, false, {36, 22, 22}, "its least light has the tint of the room"},
        {{0.0f, 0.0f, 0.0f}, {950.0f, 0.0f, 0.0f}, 0.4f, false, false, {52, 52, 52}, "its outline shows"},
        {{0.0f, 0.0f, 0.0f}, {950.0f, 0.0f, 0.0f}, 0.0f, false, false, {0, 0, 0}, "and lays no veil on a black one"},
        {{0.0f, 0.0f, 0.0f}, {-49.6f, 0.0f, 300.0f}, 0.4f, false, true, {34, 34, 34}, "it takes half of a light beside it"},
        {{0.0f, 0.0f, 0.0f}, {-49.6f, 0.0f, 300.0f}, 0.4f, true, false, {20, 20, 20}, "so it does under a light profile"}};
    for (size_t i = 0; i < sizeof pickup_rows / sizeof pickup_rows[0]; ++i) {
        R_LightSet corner = {.rig_ceiling = 1.0f, .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true,
                             .linear = pickup_rows[i].linear, .exposure = 1.0f, .bake_scale = 1.0f};
        const float paint[4] = {pickup_rows[i].paint, pickup_rows[i].paint, pickup_rows[i].paint, 1.0f};
        make_quad(&skin, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, paint);
        if (pickup_rows[i].lamp) {
            corner.lights = &lamp;
            corner.light_count = corner.world_light_count = 1;
        }
        memcpy(corner.camera, pickup_rows[i].camera, sizeof corner.camera);
        memcpy(corner.rig_sky, pickup_rows[i].sky, sizeof corner.rig_sky);
        memcpy(corner.rig_ground, pickup_rows[i].sky, sizeof corner.rig_ground);
        R_BuildSetLights(&build, &corner);
        rig_marks.on = rig_marks.pickup = true;
        rig_marks.self_lit = false;
        rig_marks.around = pickup_rows[i].linear ? &dark_air : NULL;
        check(motech_text_format(path, sizeof(path), "%s-pickup%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        rig_marks.on = rig_marks.pickup = false;
        rig_marks.around = NULL;
        if (pixels) {
            expect_pixel(pixels, w, 64, 128, pickup_rows[i].want[0], pickup_rows[i].want[1], pickup_rows[i].want[2], 3,
                         pickup_rows[i].what);
            free(pixels);
        }
    }
    /* A normal map over a face toward +z, whose image is upright. A texel of red 228 leans the normal by 0.788 to the right
     * of the image and one of green 228 to its top. The light of the draw is 0.2 from all sides and 0.6 from one. Along the
     * face it gives the plain normal 0.2 and the leaning one 0.673, so relief turns 0.2 into 0.2 * 0.693 / 0.22, which is
     * 161. A light the normal leans away from adds nothing, 51, and a flat texel changes nothing at all. A mirrored image
     * leans the other way. */
    static const uint8_t lean_right[4] = {228, 128, 206, 255}, lean_up[4] = {128, 228, 206, 255},
                         no_lean[4] = {128, 128, 255, 255};
    const R_TextureHandle right_map = R_RegisterTexture(1, 1, lean_right), up_map = R_RegisterTexture(1, 1, lean_up),
                          flat_map = R_RegisterTexture(1, 1, no_lean);
    static const R_LightSet no_set = {0};
    const float dim[4] = {0.2f, 0.2f, 0.2f, 1.0f};
    const struct {
        R_TextureHandle map;
        bool mirrored;
        float toward[3];
        int level;
        const char *what;
    } relief_rows[] = {{right_map, false, {1, 0, 0}, 161, "red leans to the right of the image"},
                       {right_map, false, {-1, 0, 0}, 51, "and not to its left"},
                       {right_map, true, {1, 0, 0}, 51, "a mirrored image leans the other way"},
                       {right_map, true, {-1, 0, 0}, 161, "with the same strength"},
                       {up_map, false, {0, 1, 0}, 161, "green leans to the top of the image"},
                       {up_map, false, {0, -1, 0}, 51, "and not to its foot"},
                       {flat_map, false, {0.6f, 0, 0.8f}, 51, "a flat texel keeps the colour"}};
    for (size_t i = 0; i < sizeof relief_rows / sizeof relief_rows[0]; ++i) {
        make_quad(&skin, -0.9f, -0.4f, -0.1f, 0.4f, 0.0f, dim);
        for (int v = 0; relief_rows[i].mirrored && v < 4; ++v)
            skin.vertices[v].uv[0] = 1.0f - skin.vertices[v].uv[0];
        map_marks.map = relief_rows[i].map + 1u;
        map_marks.relief = true;
        memcpy(map_marks.toward, relief_rows[i].toward, sizeof map_marks.toward);
        R_BuildSetLights(&build, &no_set);
        check(motech_text_format(path, sizeof(path), "%s-relief%zu.ppm", argv[1], i) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        if (pixels) {
            expect_pixel(pixels, w, 64, 128, relief_rows[i].level, relief_rows[i].level, relief_rows[i].level, 3,
                         relief_rows[i].what);
            free(pixels);
        }
    }
    map_marks.map = 0;
    check_shoulder(&build, argv[1]);
    check_strap(&build, argv[1]);
    /* Under the level's own sun the map leans the normal in that light. The sun of 0.6 stands at a cosine of 0.8 to the face
     * and 0.965 to the leaning normal, over a sky of 0.2: 0.4 * 0.68 is 69 and 0.4 * 0.779 is 79. */
    const MoTechLightRow low_sun = {.radiance = {1.8849556f, 1.8849556f, 1.8849556f}, .direction = {-0.6f, 0.0f, -0.8f},
                                    .outer_cosine = -2.0f};
    const R_LightSet sunny = {.lights = &low_sun, .light_count = 1, .world_light_count = 1, .rig_count = 1,
                              .camera = {-49.6f, 0.0f, 300.0f}, .rig_sky = {0.2f, 0.2f, 0.2f},
                              .rig_ground = {0.2f, 0.2f, 0.2f}, .rig_ceiling = 1.0f, .rig_fog_near = 100000.0f,
                              .rig_fog_far = 200000.0f, .rig_on = true};
    R_BuildSetLights(&build, &sunny);
    make_quad(&skin, -0.9f, -0.4f, -0.1f, 0.4f, 0.0f, grey);
    map_marks.relief = false;
    rig_marks.on = true;
    rig_marks.self_lit = false;
    for (int lean = 0; lean < 2; ++lean) {
        map_marks.map = (lean ? right_map : flat_map) + 1u;
        check(motech_text_format(path, sizeof(path), "%s-mapped-rig%d.ppm", argv[1], lean) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, skin_only, 1, R_TEXFILTER_HARDWARE, path, &w, &h);
        if (pixels) {
            const int want = lean ? 79 : 69;
            expect_pixel(pixels, w, 64, 128, want, want, want, 3, "the light of the level reads the mapped normal");
            free(pixels);
        }
    }
    rig_marks.on = false;
    map_marks.map = 0;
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
    /* Under the rig the weapon takes half the hue of a red vertex colour and seven tenths of the light: the sky of 0.2 and the sun of
     * 0.6 at a cosine of 0.8 give 0.68, so the softened hue (0.761, 0.420, 0.420) reads (0.362, 0.200, 0.200), and no floor
     * lifts it: (92, 51, 51). The world takes the whole hue, lifted by 1.6 since red is dark, and its red bends under the ceiling: (225, 72, 72). */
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
    const MoTechLightRow sun = {.radiance = {1.8849556f, 1.8849556f, 1.8849556f}, .direction = {0.0f, -0.6f, -0.8f},
                                .outer_cosine = -2.0f};
    const R_LightSet weapon_rig = {.lights = &sun, .light_count = 1, .world_light_count = 1, .rig_count = 1,
                                   .camera = {-49.6f, 0.0f, 100.0f}, .rig_sky = {0.2f, 0.2f, 0.2f},
                                   .rig_ground = {0.2f, 0.2f, 0.2f}, .rig_ceiling = 1.0f,
                                   .rig_fog_near = 100000.0f, .rig_fog_far = 200000.0f, .rig_on = true};
    R_BuildSetLights(&build, &weapon_rig);
    rig_marks.on = true;
    rig_marks.self_lit = false;
    check(motech_text_format(path, sizeof(path), "%s-weapon-rig.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    rig_marks.on = false;
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 92, 51, 51, 3, "the weapon under the rig keeps half its baked hue and takes most of the light");
        expect_pixel(pixels, w, 190, 128, 225, 72, 72, 3, "the world under the rig keeps its whole baked hue");
        free(pixels);
    }
    /* A baked wall holds its place in the images where another surface holds its shade. A colour that a combiner mixes by
     * program, as a liquid's, reads the shade, and must not take that place for it: under a full bake the orange paint of
     * (153, 102, 51) shows as it is, wherever the two quads lie in the images. */
    R_MaterialSpec liquid_def = white_def;
    liquid_def.state.combiner_mode = R_COMBINER_GUEST;
    liquid_def.state.two_cycle = true;
    const float paint[4] = {0.6f, 0.4f, 0.2f, 1.0f};
    memcpy(liquid_def.state.prim_color, paint, sizeof paint);
    memset(liquid_def.state.env_color, 0, sizeof liquid_def.state.env_color);
    static const uint32_t cycles[2][2][4] = {
        {{R_CI_PRIM, R_CI_ENV, R_CI_TEXEL, R_CI_ENV}, {R_CI_ZERO, R_CI_ZERO, R_CI_ZERO, R_CI_ONE}},
        {{R_CI_COMBINED, R_CI_ZERO, R_CI_SHADE, R_CI_ZERO}, {R_CI_ZERO, R_CI_ZERO, R_CI_ZERO, R_CI_ONE}}};
    for (uint32_t cycle = 0; cycle < 2; ++cycle)
        for (uint32_t channel = 0; channel < 2; ++channel)
            memcpy(&liquid_def.state.combine[R_COMBINE_SLOT(cycle, channel, 0)], cycles[cycle][channel],
                   sizeof cycles[cycle][channel]);
    const uint8_t full[4] = {255, 255, 255, 255};
    const R_TextureHandle bake_image = R_RegisterTexture(1, 1, full);
    const R_MaterialHandle liquid = R_RegisterMaterial(&liquid_def);
    check(bake_image != R_TEXTURE_NONE && liquid != R_MATERIAL_NONE, "register a liquid and a full bake");
    const float first_place[4] = {0.9f, 0.1f, 0.3f, 1.0f}, second_place[4] = {0.2f, 0.8f, 0.5f, 1.0f};
    make_quad(&dark_weapon, -0.9f, -0.5f, -0.1f, 0.5f, 0.0f, first_place);
    make_quad(&dark_world, 0.1f, -0.5f, 0.9f, 0.5f, 0.0f, second_place);
    lit_draw.material = plain_draw.material = liquid;
    lit_draw.weapon_pass = false;
    const R_LightSet baked_room = {.camera = {-49.6f, 0.0f, 300.0f}, .rig_ceiling = 1.0f, .rig_fog_near = 100000.0f,
                                   .rig_fog_far = 200000.0f, .rig_on = true, .linear = true, .exposure = 1.0f,
                                   .bake_scale = 1.0f, .bake_light = bake_image, .bake_visibility = bake_image};
    R_BuildSetLights(&build, &baked_room);
    rig_marks.on = rig_marks.baked = true;
    rig_marks.self_lit = false;
    check(motech_text_format(path, sizeof(path), "%s-baked-liquid.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
    pixels = render(&build, lit_pair, 2, R_TEXFILTER_HARDWARE, path, &w, &h);
    rig_marks.on = rig_marks.baked = false;
    if (pixels) {
        expect_pixel(pixels, w, 64, 128, 153, 102, 51, 3, "a baked liquid keeps every channel of its colour");
        expect_pixel(pixels, w, 190, 128, 153, 102, 51, 3, "wherever it lies in the baked images");
        free(pixels);
    }
    /* A baked wall of 0.5 that holds two suns of 0.16 and 0.10, and a body before it. Each sun's shadow takes that sun's light
     * alone out of the bake. The rest of the light, 0.24 of the 0.5, has a tile of its own that lies where that of the first sun
     * does: with a strength of 0.48 it takes 0.45 times that. */
    {
        static const float parts[2] = {0.16f, 0.10f};
        const MoTechVec3 second = motech_vec3_normalize((MoTechVec3){-80.0f, 15.0f, -80.0f});
        MoTechLight suns[3] = {slant, slant, slant};
        suns[1].direction = second;
        suns[0].intensity = parts[0] * 3.14159265f / -slant.direction.z;
        suns[1].intensity = parts[1] * 3.14159265f / -second.z;
        suns[2].intensity = 1.0e-6f;
        const MoTechShadowRequest request = {.lights = suns, .casters = &triangle, .eyes = &eye, .light_count = 3,
                                             .caster_count = 1, .eye_count = 1,
                                             .budget = {.atlas_side = 2048, .tile_side_max = 256, .tile_side_min = 256,
                                                        .tile_count = 4, .tiles_per_caster = 3, .throw_length = 300.0f}};
        MoTechShadowPlan plan = {0};
        MoTechLightRow rows[3];
        check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 3, "two suns and the rest have a tile");
        plan.tiles[2].strength = 0.48f;
        for (uint32_t n = 0; n < 3; ++n)
            check(motech_light_pack(&suns[n], n, NULL, &plan, &rows[n]) == MOTECH_OK, "a light of the bake packs");
        R_LightSet shaded_room = baked_room;
        shaded_room.lights = rows;
        shaded_room.light_count = shaded_room.world_light_count = shaded_room.room_count = 3;
        shaded_room.tiles = plan.tiles;
        shaded_room.tile_count = plan.tile_count;
        shaded_room.atlas_side = 2048;
        shaded_room.shadow_quality = R_SHADOW_HIGH;
        shaded_room.bake_scale = 0.5f;
        R_BuildSetLights(&build, &shaded_room);
        rig_marks.on = rig_marks.baked = rig_marks.casts = true;
        check(motech_text_format(path, sizeof(path), "%s-baked-shadows.ppm", argv[1]) == MOTECH_OK, "the frame path fits");
        pixels = render(&build, shadow_trio, 3, R_TEXFILTER_HARDWARE, path, &w, &h);
        rig_marks.on = rig_marks.baked = rig_marks.casts = false;
        const struct {
            float x, y, light;
            const char *what;
        } spots[] = {{-55.0f, -15.0f, 0.5f, "a baked wall keeps its light beside the shadows"},
                     {-30.0f, -2.0f, 0.34f * (1.0f - 0.45f * 0.48f), "the first shadow takes its sun and its part of the rest"},
                     {-30.0f, 37.0f, 0.4f, "the second takes its sun alone, however little that is"},
                     {-25.0f, 15.0f, 0.24f * (1.0f - 0.45f * 0.48f), "and where they cross all of it goes"}};
        for (size_t s = 0; pixels && s < sizeof spots / sizeof spots[0]; ++s) {
            int want[3];
            for (int k = 0; k < 3; ++k) {
                const float linear_paint = powf((paint[k] + 0.055f) / 1.055f, 2.4f);
                want[k] = (int)lroundf((1.055f * powf(linear_paint * spots[s].light, 1.0f / 2.4f) - 0.055f) * 255.0f);
            }
            expect_pixel(pixels, w, (unsigned)(128.0f + spots[s].x * 1.28f), (unsigned)(128.0f - spots[s].y * 1.28f), want[0],
                         want[1], want[2], 3, spots[s].what);
        }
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
        named(snprintf(path, sizeof(path), "%s-resized.ppm", argv[1]), sizeof(path));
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
