/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Tiny benchmark of the game: the picture that the processor draws, the fixed scene and what
 * the measure of the engine is handed. The clocks are made up, and no window or GPU is used. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pixels.h"
#include "renderer/r_draw.h"
#include "soft/soft_keep.h"
#include "soft/soft_pool.h"
#include "soft/soft_shadow.h"
#include "soft/soft_view.h"
#include "test_check.h"
#include "tiny/tiny_bench.h"
#include "tiny_clock.h"

enum { SIDE = 64 };

/* Every read of the clock is 10 ms later than the last one, so each frame takes 10 ms. */
static const MoTechTinyClock steady = {.now_step_ns = 10000000u, .cpu_step_ns = 8000000u};
/* Each read takes longer than the one before, so every stage takes more than a read does. */
static const MoTechTinyClock slowing = {.now_grow_ns = 1, .cpu_step_ns = 8000000u};

/* One triangle over the left upper half of the picture, at a depth and in a color, with room for a
 * second one. */
typedef struct {
    R_Vertex vertices[6];
    uint32_t indices[6];
    R_Material material;
    R_Batch batch;
    R_DrawState state;
    R_Pass pass;
} Shot;

static void make_shot(Shot *shot, float depth, float red, float green) {
    *shot = (Shot){.indices = {0, 1, 2, 3, 4, 5},
                   .batch = {.index_count = 3},
                   .material = {.texture_index = R_TEXTURE_NONE}};
    static const float corners[3][2] = {{-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}};
    for (size_t i = 0; i < 3u; i++)
        shot->vertices[i] = (R_Vertex){.position = {corners[i][0], corners[i][1], depth},
                                       .color = {red, green, 0, 1}};
    shot->state = R_DrawStateFromMaterial(&shot->material);
    R_PassInit(&shot->pass);
    shot->pass.has_mesh = true;
    shot->pass.draw_states = &shot->state;
    shot->pass.draw_state_count = 1;
    shot->pass.mesh = (R_Mesh){.vertices = shot->vertices,
                               .vertex_count = 3,
                               .indices = shot->indices,
                               .index_count = 3,
                               .materials = &shot->material,
                               .material_count = 1,
                               .batches = &shot->batch,
                               .batch_count = 1};
}

/* Draws shots, each after the clears that it is given. */
static bool draw_cleared(SoftView *view, Shot *const *shots, const uint32_t *clears, size_t count) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list;
    R_Begin(&list, black);
    bool drawn = true;
    for (size_t i = 0; i < count; i++) {
        shots[i]->pass.clear_flags = clears[i];
        shots[i]->pass.clear_depth = 1.0f;
        memcpy(shots[i]->pass.clear_color, black, sizeof black);
        drawn = drawn && R_SubmitPass(&list, &shots[i]->pass);
    }
    SoftImages images = {0};
    drawn = drawn && Soft_ImagesTake(&images, &shots[0]->pass.mesh, 0);
    const SoftFrame frame = {
        .list = &list, .images = &images, .look = {.brightness = 1.0f, .world_smooth = true}};
    drawn = drawn && Soft_ViewDraw(view, &frame) == nullptr;
    Soft_ImagesFree(&images);
    R_Free(&list);
    return drawn;
}

/* Draws shots over a black clear. */
static bool draw_shots(SoftView *view, Shot *const *shots, size_t count) {
    static const uint32_t once[4] = {R_CLEAR_ALL};
    return draw_cleared(view, shots, once, count);
}

/* A clear does its work wherever it stands, and no depth of an earlier picture is left. */
static void check_clears(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot front, back;
    make_shot(&front, 0.25f, 1.0f, 0.0f);
    make_shot(&back, 0.75f, 0.0f, 1.0f);
    Shot *both[] = {&front, &back};
    Test_Check(draw_shots(view, both, 2) && pixels[0] == MOTECH_PIXEL_RED, "the nearer one shows");
    static const uint32_t again[] = {R_CLEAR_ALL, R_CLEAR_DEPTH};
    Test_Check(draw_cleared(view, both, again, 2) && pixels[0] == MOTECH_PIXEL_GREEN,
               "a cleared depth lets the farther one over it");
    static const uint32_t color[] = {R_CLEAR_ALL, R_CLEAR_COLOR};
    Test_Check(draw_cleared(view, both, color, 2) && pixels[0] == MOTECH_PIXEL_BLACK,
               "a cleared color keeps the depth");
    Test_Check(draw_shots(view, (Shot *[]){&back}, 1) && pixels[0] == MOTECH_PIXEL_GREEN,
               "a new picture begins without a depth");
    front.state.depth_test = false;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == MOTECH_PIXEL_RED &&
                   pixels[SIDE * SIDE - 1] == MOTECH_PIXEL_BLACK,
               "the color is cleared for a draw that asks for no depth");
}

static void check_picture(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot front, back;
    make_shot(&front, 0.25f, 1.0f, 0.0f);
    make_shot(&back, 0.75f, 0.0f, 1.0f);
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2), "two triangles draw");
    Test_Check(pixels[0] == MOTECH_PIXEL_RED && pixels[SIDE * SIDE - 1] == MOTECH_PIXEL_BLACK,
               "the nearer one covers its half alone");
    Test_Check(Soft_ViewTriangles(view) == 2, "both are counted");
    back.state.depth_test = false;
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2) && pixels[0] == MOTECH_PIXEL_GREEN,
               "no depth test draws over");
    front.state.cull_mode = R_CULL_BACK;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == MOTECH_PIXEL_RED,
               "a front face stays");
    front.state.cull_mode = R_CULL_FRONT;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == MOTECH_PIXEL_BLACK,
               "a hidden front face is left out");
}

static void check_blend_and_fog(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot under, over;
    make_shot(&under, 0.75f, 1.0f, 0.0f);
    make_shot(&over, 0.25f, 0.0f, 1.0f);
    over.state.blend_mode = R_BLEND_ADDITIVE;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2) &&
                   pixels[0] == (MOTECH_PIXEL_RED | MOTECH_PIXEL_GREEN),
               "light adds up");
    over.state.blend_mode = R_BLEND_ALPHA;
    for (size_t i = 0; i < 3u; i++)
        over.vertices[i].color[3] = 0.5f;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2), "a half clear triangle draws");
    Test_Check(motech_pixel_channel(pixels[0], 0) - 126u < 4u &&
                   motech_pixel_channel(pixels[0], 1) - 126u < 4u,
               "both colors show by half");
    under.pass.fog = (R_FogState){.enabled = true, .far_plane = 0.5f, .color = {0, 1, 0, 1}};
    Test_Check(draw_shots(view, (Shot *[]){&under}, 1) && pixels[0] == MOTECH_PIXEL_GREEN,
               "a surface past the fog takes its color");
    const R_Material unknown = {.texture_index = 7};
    under.pass.mesh.materials = &unknown;
    const R_CommandList list = {.passes = &under.pass, .pass_count = 1};
    const SoftImages none = {0};
    Test_Check(Soft_ViewDraw(view, &(SoftFrame){.list = &list, .images = &none}) != nullptr,
               "a texture that the frame does not hold is refused and says why");
}

/* The fog that code/sys/shaders/fog_depth.glsl gives a depth, and one pixel of a white surface in
 * red fog under it. */
static double fog_share(int level, double depth, double near_at, double far_at) {
    const double line = fmin(fmax((depth - near_at) / (far_at - near_at), 0.0), 1.0);
    if (level == R_FOG_LEVEL_OFF)
        return 0.0;
    const double soft = line * line * (3.0 - 2.0 * line);
    return level == R_FOG_LEVEL_ENHANCED ? line + 0.65 * (soft - line) : line;
}

static void check_fog_levels(SoftView *view) {
    static constexpr float START = 0.4f, END = 0.8f;
    static const int levels[] = {R_FOG_LEVEL_OFF, R_FOG_LEVEL_LINEAR, R_FOG_LEVEL_ENHANCED};
    const R_FogState fog = {.enabled = true,
                            .mode = R_FOG_LINEAR_DEPTH,
                            .near_plane = START,
                            .far_plane = END,
                            .color = {1, 0, 0, 1}};
    Shot shot;
    make_shot(&shot, 0.0f, 1.0f, 1.0f);
    for (size_t i = 0; i < 3u; i++)
        shot.vertices[i].color[2] = 1.0f;
    shot.vertices[2].position[2] = 1.0f; /* the depth grows from 0 at the left to 1 at the right */
    const uint32_t *pixels = Soft_ViewPixels(view);
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; i++) {
        Test_Check(R_FogSetLevel(levels[i]), "the fog level is set");
        shot.pass.fog = R_FogResolve(&fog);
        Test_Check(draw_shots(view, (Shot *[]){&shot}, 1), "every fog level draws");
        for (size_t x = 0; x + 1u < SIDE; x++) {
            const double depth = ((double)x + 0.5) / SIDE;
            const double left = 255.0 * (1.0 - fog_share(levels[i], depth, START, END));
            const uint32_t green = motech_pixel_channel(pixels[x], 1);
            Test_Check(fabs((double)green - left) <= 2.0, "a pixel takes the fog of its level");
            Test_Check(motech_pixel_channel(pixels[x], 0) >= 254u, "the fog brings its color");
            Test_Check(depth > START || pixels[x] == MOTECH_PIXEL_WHITE,
                       "no fog stands before its start");
        }
    }
}

/* Solid layers are drawn from the nearest on. A surface that ties with a later one still shows. */
static void check_order(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot first, second;
    make_shot(&first, 0.5f, 1.0f, 0.0f);
    make_shot(&second, 0.5f, 0.0f, 1.0f);
    static const float corners[3][2] = {{1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}};
    for (size_t i = 0; i < 3u; i++)
        first.vertices[3u + i] =
            (R_Vertex){.position = {corners[i][0], corners[i][1], 0.9f}, .color = {1, 0, 0, 1}};
    first.pass.mesh.vertex_count = first.pass.mesh.index_count = 6;
    first.batch.index_count = 6;
    Test_Check(draw_shots(view, (Shot *[]){&first, &second}, 2), "two layers at one depth draw");
    Test_Check(pixels[0] == MOTECH_PIXEL_RED && pixels[SIDE - 2] == MOTECH_PIXEL_RED,
               "the first one shows");
    Test_Check(pixels[SIDE * SIDE - 1] == MOTECH_PIXEL_RED, "what reaches farther is drawn too");
    Test_Check(draw_shots(view, (Shot *[]){&second, &first}, 2) && pixels[0] == MOTECH_PIXEL_GREEN,
               "the other way around the other one shows");
    second.vertices[0].position[2] = second.vertices[1].position[2] = 0.25f;
    second.vertices[2].position[2] = 0.25f;
    Test_Check(draw_shots(view, (Shot *[]){&first, &second}, 2) && pixels[0] == MOTECH_PIXEL_GREEN,
               "a nearer one shows wherever it stands in the list");
}

static void count_part(void *context, uint32_t part) {
    uint32_t *calls = context;
    calls[part]++;
}

static void check_pool(void) {
    enum { PARTS = 64, RUNS = 50 };
    Test_Check(Soft_PoolCores() >= 1, "a process runs on a core");
    Test_Check(Soft_PoolCreate(0) == nullptr &&
                   Soft_PoolCreate(MOTECH_WORKERS_MOST + 1u) == nullptr,
               "a pool has a thread and not too many");
    SoftPool *pool = Soft_PoolCreate(4);
    Test_Check(pool != nullptr, "a pool starts");
    const MoTechWorkers workers = Soft_PoolWorkers(pool);
    Test_Check(workers.threads == 4, "the caller is one of its threads");
    uint32_t calls[PARTS] = {0};
    for (size_t i = 0; i < RUNS; i++)
        workers.run(workers.self, count_part, calls, PARTS);
    for (size_t i = 0; i < PARTS; i++)
        Test_Check(calls[i] == RUNS, "a run does each part once");
    Soft_PoolDestroy(pool);
}

/* A texture of two by two texels in two colors, laid over a triangle. */
typedef struct {
    uint8_t bytes[4 * sizeof(uint32_t)];
    R_Texture texture;
    Shot shot;
} Checker;

static void make_checker(Checker *checker) {
    static const uint32_t texels[4] = {MOTECH_PIXEL_RED, MOTECH_PIXEL_GREEN, MOTECH_PIXEL_GREEN,
                                       MOTECH_PIXEL_RED};
    memcpy(checker->bytes, texels, sizeof checker->bytes);
    checker->texture = (R_Texture){.width = 2, .height = 2, .rgba8 = checker->bytes};
    make_shot(&checker->shot, 0.5f, 1.0f, 1.0f);
    checker->shot.material.texture_index = 0;
    checker->shot.state = R_DrawStateFromMaterial(&checker->shot.material);
    checker->shot.pass.mesh.textures = &checker->texture;
    checker->shot.pass.mesh.texture_count = 1;
    checker->shot.vertices[2].uv[0] = 1.0f;
    checker->shot.vertices[1].uv[1] = 1.0f;
}

static void check_texture(SoftView *view) {
    /* A near corner behind the eye is cut off, and the texture repeats its four texels. */
    Checker checker;
    make_checker(&checker);
    Shot *shot = &checker.shot;
    const uint32_t *pixels = Soft_ViewPixels(view);
    Test_Check(draw_shots(view, (Shot *[]){shot}, 1), "a textured triangle draws");
    Test_Check(pixels[0] == MOTECH_PIXEL_RED && pixels[SIDE - 2] == MOTECH_PIXEL_GREEN,
               "the texels lie across the picture");
    shot->vertices[0].position[2] = -0.5f;
    Test_Check(draw_shots(view, (Shot *[]){shot}, 1) && pixels[0] == MOTECH_PIXEL_BLACK,
               "what lies before the near plane is cut");
    Test_Check(pixels[SIDE - 2] != MOTECH_PIXEL_BLACK && Soft_ViewTriangles(view) == 2,
               "the rest of it stays as two triangles");
}

/* Two gray triangles side by side in one batch that hundreds of lights reach. A red lamp stands at
 * the left one and a green lamp at the right one, far apart in the list. All others are dark. */
static void check_many_lights(SoftView *view) {
    enum { LIGHTS = 300, LEFT_LAMP = 299, RIGHT_LAMP = 150, ROW = 6, LEFT = 6, RIGHT = 44 };
    static constexpr float APART = 1.2f, DEPTH = 0.5f;
    MoTechLightRow rows[LIGHTS];
    for (size_t i = 0; i < LIGHTS; i++)
        rows[i] = (MoTechLightRow){.inverse_range = 0.01f, .outer_cosine = -2.0f};
    rows[LEFT_LAMP] = (MoTechLightRow){.position = {-0.8f, 0.8f, DEPTH - 0.3f},
                                       .radiance = {20, 0, 0},
                                       .inverse_range = 1.5f,
                                       .outer_cosine = -2.0f};
    rows[RIGHT_LAMP] = rows[LEFT_LAMP];
    rows[RIGHT_LAMP].position[0] += APART;
    rows[RIGHT_LAMP].radiance[0] = 0.0f;
    rows[RIGHT_LAMP].radiance[1] = 20.0f;
    const R_LightSet set = {
        .lights = rows, .light_count = LIGHTS, .world_light_count = LIGHTS, .rig_ceiling = 1.0f};
    static const float corners[3][2] = {{-1.0f, 1.0f}, {-1.0f, -1.0f}, {-0.2f, 1.0f}};
    float normals[6][3];
    Shot shot;
    make_shot(&shot, DEPTH, 0.0f, 0.0f);
    for (size_t i = 0; i < 6u; i++) {
        const float *at = corners[i % 3u];
        shot.vertices[i] = (R_Vertex){.position = {at[0] + (i < 3u ? 0.0f : APART), at[1], DEPTH},
                                      .color = {0.5f, 0.5f, 0.5f, 1}};
        normals[i][0] = normals[i][1] = 0.0f;
        normals[i][2] = -1.0f;
    }
    shot.batch.index_count = 6;
    shot.pass.mesh.vertex_count = shot.pass.mesh.index_count = 6;
    shot.pass.mesh.normals = normals;
    shot.pass.lit = true;
    shot.pass.lights = &set;
    Test_Check(draw_shots(view, (Shot *[]){&shot}, 1), "a batch with 300 lights draws");
    const uint32_t *row = Soft_ViewPixels(view) + (size_t)ROW * SIDE;
    uint32_t left[3], right[3];
    for (uint32_t channel = 0; channel < 3u; channel++) {
        left[channel] = motech_pixel_channel(row[LEFT], channel);
        right[channel] = motech_pixel_channel(row[RIGHT], channel);
    }
    Test_Check(left[2] > 0 && left[0] > left[2] && left[1] == left[2],
               "the last light shines on its own triangle alone");
    Test_Check(right[1] > right[2] && right[0] == right[2] && right[2] == left[2],
               "one in the middle of the list does too");
}

/* The nearest texel of a pattern of two by two has no mixed color. */
static void check_filter(SoftView *view) {
    Checker checker;
    make_checker(&checker);
    Shot *shot = &checker.shot;
    shot->state.sampler.filter = R_FILTER_LINEAR;
    const uint32_t *pixels = Soft_ViewPixels(view);
    size_t mixed[2] = {0};
    for (size_t pass = 0; pass < 2u; pass++) {
        shot->pass.texture_filter = pass == 0 ? R_TEXFILTER_HARDWARE : R_TEXFILTER_POINT;
        Test_Check(draw_shots(view, (Shot *[]){shot}, 1), "both filters draw");
        mixed[pass] = SIDE - 1u - motech_pixels_count(pixels, SIDE - 1u, MOTECH_PIXEL_RED) -
                      motech_pixels_count(pixels, SIDE - 1u, MOTECH_PIXEL_GREEN);
    }
    Test_Check(mixed[0] > SIDE / 4 && mixed[1] == 0, "the nearest texel is taken as it is");
}

static void check_run(void) {
    const MoTechTinyHost host = motech_tiny_clock_host(&steady);
    const TinyRun run = {.frames = 3,
                         .warm = 1,
                         .width = 160,
                         .height = 90,
                         .threads = 1,
                         .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    MoTechTinyResult first, again;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &first), "the scene runs");
    Test_Check(Tiny_Bench(&run, &host, nullptr, &again), "it runs again");
    Test_Check(first.triangles > 1000 && first.pictures == again.pictures,
               "every run draws the same pictures");
    Test_Check(first.numbers.frames == 2 && first.numbers.stage_count == 0,
               "the warm frame is not measured");
    /* Each frame takes 8 ms of the processor, by the made up clock. */
    TinyRun held = run;
    held.cpu_budget_ms = 4.2;
    Test_Check(Tiny_Bench(&held, &host, nullptr, &again) && again.numbers.cpu_budget_ms == 4.2 &&
                   !again.numbers.within_budget,
               "a frame over the budget fails it");
    held.cpu_budget_ms = 8.0;
    Test_Check(Tiny_Bench(&held, &host, nullptr, &again) && again.numbers.within_budget,
               "a frame inside the budget passes it");
    const TinyRun flat = {.frames = 2, .warm = 1, .width = 160, .height = 0, .threads = 1};
    Test_Check(!Tiny_Bench(&flat, &host, nullptr, &again), "a picture without a side is refused");
    const TinyRun idle = {.frames = 2, .warm = 1, .width = 160, .height = 90};
    Test_Check(!Tiny_Bench(&idle, &host, nullptr, &again), "a run without a thread is refused");
}

/* The bands and the stages change no pixel, at any fog level and with both filters. */
static void check_threads(void) {
    const MoTechTinyHost host = motech_tiny_clock_host(&steady);
    uint64_t seen[3] = {0};
    for (int fog = R_FOG_LEVEL_OFF; fog <= R_FOG_LEVEL_ENHANCED; fog++)
        for (size_t point = 0; point < 2u; point++) {
            TinyRun run = {
                .frames = 1,
                .warm = 0,
                .width = 160,
                .height = 90,
                .threads = 1,
                .scene = {.texture_filter = point == 0 ? R_TEXFILTER_HARDWARE : R_TEXFILTER_POINT,
                          .fog_level = fog}};
            MoTechTinyResult alone, shared;
            Test_Check(Tiny_Bench(&run, &host, nullptr, &alone), "one thread draws the scene");
            run.threads = 2u + (uint32_t)fog * 2u + (uint32_t)point; /* 2 to 7 */
            Test_Check(Tiny_Bench(&run, &host, nullptr, &shared), "more threads draw it");
            Test_Check(shared.pictures == alone.pictures && shared.triangles == alone.triangles,
                       "the picture is the same on any number of threads");
            if (point == 0)
                seen[fog] = alone.pictures;
        }
    Test_Check(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != seen[2],
               "each fog level has a picture of its own");
}

/* A wall keeps its name when the light lists of the next picture stand elsewhere, and gets another
 * one when its light changes. */
static void check_names(void) {
    static const uint8_t texel[4] = {255, 255, 255, 255};
    const SoftImage image = Soft_ImageOver(texel, 1, 1);
    const Paint paint = {.image = &image, .shift = {1.0f, 1.0f}};
    Lighting lighting = {.normal = &image, .bake_light = &image, .bake_visibility = &image};
    lighting.block.rig_fog[3] = 1.0f;
    lighting.block.rig_ground[3] = 0.9f;
    const uint64_t name = Soft_KeepBatch(&paint, &lighting);
    lighting.block.rig_fog[0] = 12.0f;
    lighting.block.rig_fog[1] = 40.0f;
    Test_Check(Soft_KeepBatch(&paint, &lighting) == name, "the place of a list names no wall");
    lighting.block.rig_ground[3] = 0.8f;
    Test_Check(Soft_KeepBatch(&paint, &lighting) != name, "a new ceiling is a new light");
}

/* Counts the pixels of a laid picture that do not hold the texel under their middle. Every texel
 * holds its own number. The picture is laid in two bands, as two threads would. */
static size_t count_astray(const uint32_t from[2], const uint32_t onto[2]) {
    const size_t texels = (size_t)from[0] * from[1];
    const size_t pixels = (size_t)onto[0] * onto[1];
    uint32_t *image = calloc(texels, sizeof *image);
    uint32_t *picture = calloc(pixels, sizeof *picture);
    Test_Check(image != nullptr && picture != nullptr, "there is memory for both pictures");
    for (size_t i = 0; i < texels; i++)
        image[i] = (uint32_t)i + 1u;
    const SoftLevel level = {.texels = (const uint8_t *)image, .width = from[0], .height = from[1]};
    const SoftPicture whole = {picture, onto[0], onto[1]};
    Soft_ImageLay(&level, &whole, onto[1] / 2u, onto[1]);
    Soft_ImageLay(&level, &whole, 0, onto[1] / 2u);
    size_t astray = 0;
    for (size_t i = 0; i < pixels; i++) {
        const uint64_t x = (2u * (i % onto[0]) + 1u) * from[0] / (2u * (uint64_t)onto[0]);
        const uint64_t y = (2u * (i / onto[0]) + 1u) * from[1] / (2u * (uint64_t)onto[1]);
        astray += picture[i] != y * from[0] + x + 1u;
    }
    free(image);
    free(picture);
    return astray;
}

/* A world of any size lies over the picture with no pixel out of its place. */
static void check_lay(void) {
    static const uint32_t sizes[][2][2] = {
        {{426, 240}, {1920, 1080}}, {{427, 240}, {1920, 1080}}, {{640, 360}, {1920, 1080}},
        {{853, 480}, {1920, 1080}}, {{854, 480}, {1920, 1080}}, {{960, 540}, {1920, 1080}},
        {{640, 360}, {3840, 2160}}, {{1280, 720}, {1366, 768}}, {{333, 77}, {1001, 503}},
        {{160, 90}, {160, 90}},     {{1920, 1080}, {640, 361}}, {{1, 1}, {7, 5}},
    };
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        Test_Check(count_astray(sizes[i][0], sizes[i][1]) == 0,
                   "each pixel takes the texel under its middle");
}

/* The body of a shadow test: a triangle at a depth with its square corner here, in a square of the
 * atlas. */
typedef struct {
    float x, y, size, depth;
    float offset[2], scale;
} Cast;

static bool draw_cast(SoftShadows *shadows, const Cast *cast, uint32_t side) {
    Shot body;
    make_shot(&body, cast->depth, 0, 0);
    body.vertices[0].position[0] = body.vertices[1].position[0] = cast->x;
    body.vertices[0].position[1] = body.vertices[2].position[1] = cast->y;
    body.vertices[1].position[1] = cast->y - cast->size;
    body.vertices[2].position[0] = cast->x + cast->size;
    body.pass.shadow_caster = 1;
    MoTechShadowTile tile = {
        .offset = {cast->offset[0], cast->offset[1]}, .scale = cast->scale, .caster = 1.0f};
    R_MatrixIdentity(tile.world_to_clip);
    R_MatrixIdentity(body.pass.model);
    const R_CommandList list = {.passes = &body.pass, .pass_count = 1};
    const R_LightSet set = {.tiles = &tile, .tile_count = 1, .atlas_side = side};
    const SoftImages none = {0};
    const SoftCasters casters = {.list = &list, .set = &set, .images = &none, .alone = true};
    return Soft_ShadowsDraw(shadows, &casters);
}

/* An atlas that held other bodies draws the same square and coarse map as one that held none. */
static void check_shadows(void) {
    enum { ATLAS = 256, SMALL = 128 };
    static const Cast casts[] = {
        {-0.9f, 0.9f, 1.5f, 0.25f, {0.0f, 0.0f}, 0.5f},
        {0.1f, 0.2f, 0.3f, 0.5f, {0.0f, 0.0f}, 0.5f},   /* a smaller body in the same square */
        {-0.5f, 0.5f, 0.4f, 0.75f, {0.0f, 0.0f}, 1.0f}, /* a larger square over both */
        {-0.2f, 0.9f, 0.7f, 0.5f, {0.5f, 0.0f}, 0.25f}, /* cells smaller than a block */
        {2.0f, 2.0f, 0.5f, 0.5f, {0.0f, 0.0f}, 1.0f},   /* a body that the light does not see */
    };
    SoftShadows used = {0};
    for (size_t i = 0; i < sizeof casts / sizeof casts[0]; i++)
        for (uint32_t side = ATLAS; side >= SMALL; side -= SMALL) {
            SoftShadows fresh = {0};
            Test_Check(draw_cast(&used, &casts[i], side) && draw_cast(&fresh, &casts[i], side),
                       "both atlases are drawn");
            const uint32_t left = (uint32_t)(casts[i].offset[0] * (float)side);
            const uint32_t square = (uint32_t)(casts[i].scale * (float)side);
            float nearest = 1.0f;
            for (uint32_t y = 0; y < square; y++) {
                const size_t row = (size_t)y * side + left;
                Test_Check(memcmp(used.depth + row, fresh.depth + row, square * sizeof(float)) == 0,
                           "no body of an earlier frame is left");
                for (uint32_t x = 0; x < square; x++)
                    nearest = fminf(nearest, fresh.depth[row + x]);
            }
            Test_Check(memcmp(used.cells, fresh.cells, SQUARE_CELLS * sizeof(float)) == 0,
                       "the coarse map is the same");
            float cell = 1.0f;
            for (size_t at = 0; at < SQUARE_CELLS; at++)
                cell = fminf(cell, fresh.cells[at]);
            Test_Check(cell == nearest, "the coarse map holds the nearest depth");
            Test_Check(nearest == (casts[i].x < 1.0f ? casts[i].depth : 1.0f),
                       "the body is in its square when the light sees it");
            Soft_ShadowsFree(&fresh);
        }
    Soft_ShadowsFree(&used);
}

/* The lit scene has its own picture, the same on any number of threads. */
static void check_light(void) {
    const MoTechTinyHost host = motech_tiny_clock_host(&steady);
    TinyRun run = {.frames = 2,
                   .warm = 1,
                   .width = 160,
                   .height = 90,
                   .threads = 1,
                   .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    MoTechTinyResult plain, alone, shared;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &plain), "the scene runs without lights");
    run.scene.lit = true;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &alone), "the lit scene runs");
    run.threads = 5;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &shared), "more threads draw it");
    Test_Check(alone.pictures != plain.pictures, "the lights show");
    Test_Check(shared.pictures == alone.pictures, "every thread lights a pixel the same way");
}

static void check_stages(void) {
    const MoTechTinyHost host = motech_tiny_clock_host(&slowing);
    TinyRun run = {.frames = 3,
                   .warm = 1,
                   .width = 160,
                   .height = 90,
                   .threads = 1,
                   .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    MoTechTinyResult quiet, staged;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &quiet), "a run without stages");
    run.stages = true;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &staged), "a run with stages");
    Test_Check(quiet.pictures == staged.pictures, "the measure changes no pixel");
    for (size_t i = 0; i < SOFT_STAGES; i++)
        Test_Check(quiet.numbers.stage_ms[i] == 0.0 && staged.numbers.stage_ms[i] > 0.0,
                   "every stage is measured, and only when asked for");
}

int main(void) {
    check_pool();
    SoftPool *pool = Soft_PoolCreate(2);
    Test_Check(pool != nullptr, "two threads start");
    SoftViewSpec spec = {.width = SIDE, .height = SIDE, .workers = Soft_PoolWorkers(pool)};
    SoftView *view = Soft_ViewCreate(&spec);
    Test_Check(view != nullptr, "a picture is made");
    spec.workers.threads = 0;
    Test_Check(Soft_ViewCreate(&spec) == nullptr, "a picture without threads is refused");
    check_clears(view);
    check_picture(view);
    check_blend_and_fog(view);
    check_fog_levels(view);
    check_order(view);
    check_texture(view);
    check_filter(view);
    check_many_lights(view);
    Soft_ViewDestroy(view);
    Soft_PoolDestroy(pool);
    check_run();
    check_threads();
    check_stages();
    check_light();
    check_names();
    check_shadows();
    check_lay();
    return 0;
}
