/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Tiny benchmark: the numbers of a run, the picture that the processor draws and the fixed
 * scene. The clocks are made up, and no window or GPU is used. */
#include <math.h>
#include <string.h>

#include "soft/soft_keep.h"
#include "soft/soft_pool.h"
#include "soft/soft_view.h"
#include "test_check.h"
#include "tiny/tiny_bench.h"

enum { SIDE = 64 };
static constexpr uint32_t RED_PIXEL = 0xFF0000FFu, GREEN_PIXEL = 0xFF00FF00u,
                          BLACK_PIXEL = 0xFF000000u;

static uint64_t now, cpu;
/* Every read of the clock is 10 ms later than the last one, so each frame takes 10 ms, and 8 ms of
 * the processor. */
static uint64_t fake_now(void) {
    return now += 10000000u;
}
static uint64_t fake_cpu(void) {
    return cpu += 8000000u;
}
static uint64_t fake_peak(void) {
    return 32u << 20u;
}
static double fake_load(void) {
    return 1.5;
}
/* Each read takes longer than the one before, so every stage takes more than a read does. */
static uint64_t slow_now(void) {
    static uint64_t reads;
    return now += ++reads;
}
static const TinyHost host = {fake_now, fake_cpu, fake_peak, fake_load};

static bool near(double a, double b) {
    return fabs(a - b) < 1e-6;
}

static void check_sum(void) {
    /* 200 frames: 198 of 10 ms, one of 20 ms and one of 30 ms. */
    uint64_t frames[200];
    for (size_t i = 0; i < 200u; i++)
        frames[i] = 10000000u;
    frames[50] = 20000000u;
    frames[120] = 30000000u;
    TinyNumbers n;
    Test_Check(Tiny_Sum(frames, 200, &n) && n.frames == 200, "a run with frames sums up");
    Test_Check(near(n.least_fps, 1000.0 / 30.0), "the least rate is that of the longest frame");
    Test_Check(near(n.average_fps, 200.0 * 1000.0 / 2030.0), "the average is over the whole time");
    Test_Check(near(n.low_fps, 1000.0 / 25.0), "the 1 percent low is over the two longest frames");
    Test_Check(near(n.p50_ms, 10.0) && near(n.p99_ms, 20.0), "the shares are of the sorted times");
    Test_Check(!Tiny_Sum(frames, 0, &n), "no frame gives no numbers");
}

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

/* Draws shots over a black clear. */
static bool draw_shots(SoftView *view, Shot *const *shots, size_t count) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list;
    R_Begin(&list, black);
    bool drawn = true;
    for (size_t i = 0; i < count; i++) {
        shots[i]->pass.clear_flags = i == 0 ? R_CLEAR_ALL : 0;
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

static void check_picture(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot front, back;
    make_shot(&front, 0.25f, 1.0f, 0.0f);
    make_shot(&back, 0.75f, 0.0f, 1.0f);
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2), "two triangles draw");
    Test_Check(pixels[0] == RED_PIXEL && pixels[SIDE * SIDE - 1] == BLACK_PIXEL,
               "the nearer one covers its half alone");
    Test_Check(Soft_ViewTriangles(view) == 2, "both are counted");
    back.state.depth_test = false;
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2) && pixels[0] == GREEN_PIXEL,
               "no depth test draws over");
    front.state.cull_mode = R_CULL_BACK;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == RED_PIXEL,
               "a front face stays");
    front.state.cull_mode = R_CULL_FRONT;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == BLACK_PIXEL,
               "a hidden front face is left out");
}

static void check_blend_and_fog(SoftView *view) {
    const uint32_t *pixels = Soft_ViewPixels(view);
    Shot under, over;
    make_shot(&under, 0.75f, 1.0f, 0.0f);
    make_shot(&over, 0.25f, 0.0f, 1.0f);
    over.state.blend_mode = R_BLEND_ADDITIVE;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2) &&
                   pixels[0] == (RED_PIXEL | GREEN_PIXEL),
               "light adds up");
    over.state.blend_mode = R_BLEND_ALPHA;
    for (size_t i = 0; i < 3u; i++)
        over.vertices[i].color[3] = 0.5f;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2), "a half clear triangle draws");
    Test_Check((pixels[0] & 0xFFu) - 126u < 4u && (pixels[0] >> 8u & 0xFFu) - 126u < 4u,
               "both colors show by half");
    under.pass.fog = (R_FogState){.enabled = true, .far_plane = 0.5f, .color = {0, 1, 0, 1}};
    Test_Check(draw_shots(view, (Shot *[]){&under}, 1) && pixels[0] == GREEN_PIXEL,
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
    static constexpr uint32_t WHITE = 0xFFFFFFFFu;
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
            Test_Check(fabs((double)(pixels[x] >> 8u & 0xFFu) - left) <= 2.0,
                       "a pixel takes the fog of its level");
            Test_Check((pixels[x] & 0xFFu) >= 254u, "the fog brings its color");
            Test_Check(depth > START || pixels[x] == WHITE, "no fog stands before its start");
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
    Test_Check(pixels[0] == RED_PIXEL && pixels[SIDE - 2] == RED_PIXEL, "the first one shows");
    Test_Check(pixels[SIDE * SIDE - 1] == RED_PIXEL, "what reaches farther is drawn too");
    Test_Check(draw_shots(view, (Shot *[]){&second, &first}, 2) && pixels[0] == GREEN_PIXEL,
               "the other way around the other one shows");
    second.vertices[0].position[2] = second.vertices[1].position[2] = 0.25f;
    second.vertices[2].position[2] = 0.25f;
    Test_Check(draw_shots(view, (Shot *[]){&first, &second}, 2) && pixels[0] == GREEN_PIXEL,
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

static void check_texture(SoftView *view) {
    /* A near corner behind the eye is cut off, and the texture repeats its four texels. */
    static const uint32_t texels[4] = {RED_PIXEL, GREEN_PIXEL, GREEN_PIXEL, RED_PIXEL};
    uint8_t bytes[sizeof texels];
    memcpy(bytes, texels, sizeof bytes);
    const R_Texture texture = {.width = 2, .height = 2, .rgba8 = bytes};
    Shot shot;
    make_shot(&shot, 0.5f, 1.0f, 1.0f);
    shot.material.texture_index = 0;
    shot.state = R_DrawStateFromMaterial(&shot.material);
    shot.pass.mesh.textures = &texture;
    shot.pass.mesh.texture_count = 1;
    shot.vertices[2].uv[0] = 1.0f;
    shot.vertices[1].uv[1] = 1.0f;
    const uint32_t *pixels = Soft_ViewPixels(view);
    Test_Check(draw_shots(view, (Shot *[]){&shot}, 1), "a textured triangle draws");
    Test_Check(pixels[0] == RED_PIXEL && pixels[SIDE - 2] == GREEN_PIXEL,
               "the texels lie across the picture");
    shot.vertices[0].position[2] = -0.5f;
    Test_Check(draw_shots(view, (Shot *[]){&shot}, 1) && pixels[0] == BLACK_PIXEL,
               "what lies before the near plane is cut");
    Test_Check(pixels[SIDE - 2] != BLACK_PIXEL && Soft_ViewTriangles(view) == 2,
               "the rest of it stays as two triangles");
}

/* Two gray triangles side by side in one batch that hundreds of lights reach. A red lamp stands at
 * the left one and a green lamp at the right one, far apart in the list. All others are dark. */
static void check_many_lights(SoftView *view) {
    enum { LIGHTS = 300, LEFT_LAMP = 299, RIGHT_LAMP = 150, ROW = 6, LEFT = 6, RIGHT = 44 };
    static constexpr float APART = 1.2f, DEPTH = 0.5f;
    static constexpr uint32_t BYTE = 0xFFu;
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
    const uint32_t left[3] = {row[LEFT] & BYTE, row[LEFT] >> 8u & BYTE, row[LEFT] >> 16u & BYTE};
    const uint32_t right[3] = {row[RIGHT] & BYTE, row[RIGHT] >> 8u & BYTE,
                               row[RIGHT] >> 16u & BYTE};
    Test_Check(left[2] > 0 && left[0] > left[2] && left[1] == left[2],
               "the last light shines on its own triangle alone");
    Test_Check(right[1] > right[2] && right[0] == right[2] && right[2] == left[2],
               "one in the middle of the list does too");
}

/* The nearest texel of a pattern of two by two has no mixed color. */
static void check_filter(SoftView *view) {
    static const uint32_t texels[4] = {RED_PIXEL, GREEN_PIXEL, GREEN_PIXEL, RED_PIXEL};
    uint8_t bytes[sizeof texels];
    memcpy(bytes, texels, sizeof bytes);
    const R_Texture texture = {.width = 2, .height = 2, .rgba8 = bytes};
    Shot shot;
    make_shot(&shot, 0.5f, 1.0f, 1.0f);
    shot.material.texture_index = 0;
    shot.state = R_DrawStateFromMaterial(&shot.material);
    shot.state.sampler.filter = R_FILTER_LINEAR;
    shot.pass.mesh.textures = &texture;
    shot.pass.mesh.texture_count = 1;
    shot.vertices[2].uv[0] = 1.0f;
    shot.vertices[1].uv[1] = 1.0f;
    const uint32_t *pixels = Soft_ViewPixels(view);
    size_t mixed[2] = {0};
    for (size_t pass = 0; pass < 2u; pass++) {
        shot.pass.texture_filter = pass == 0 ? R_TEXFILTER_HARDWARE : R_TEXFILTER_POINT;
        Test_Check(draw_shots(view, (Shot *[]){&shot}, 1), "both filters draw");
        for (size_t x = 0; x + 1u < SIDE; x++)
            mixed[pass] += pixels[x] != RED_PIXEL && pixels[x] != GREEN_PIXEL;
    }
    Test_Check(mixed[0] > SIDE / 4 && mixed[1] == 0, "the nearest texel is taken as it is");
}

static void check_run(void) {
    const TinyRun run = {.frames = 3,
                         .warm = 1,
                         .width = 160,
                         .height = 90,
                         .threads = 1,
                         .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    TinyResult first, again;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &first), "the scene runs");
    Test_Check(Tiny_Bench(&run, &host, nullptr, &again), "it runs again");
    Test_Check(first.triangles > 1000 && first.pictures == again.pictures,
               "every run draws the same pictures");
    Test_Check(first.numbers.frames == 2 && near(first.numbers.p50_ms, 10.0),
               "the warm frame is not measured");
    Test_Check(near(first.numbers.cpu_ms, 8.0) && near(first.numbers.peak_mib, 32.0),
               "the clocks are read");
    Test_Check(near(first.numbers.load, 1.5), "the load is read");
    const TinyRun empty = {.frames = 1, .warm = 1, .width = 160, .height = 90, .threads = 1};
    Test_Check(!Tiny_Bench(&empty, &host, nullptr, &again),
               "a run without a measured frame is refused");
    const TinyRun flat = {.frames = 2, .warm = 1, .width = 160, .height = 0, .threads = 1};
    Test_Check(!Tiny_Bench(&flat, &host, nullptr, &again), "a picture without a side is refused");
    const TinyRun idle = {.frames = 2, .warm = 1, .width = 160, .height = 90};
    Test_Check(!Tiny_Bench(&idle, &host, nullptr, &again), "a run without a thread is refused");
}

/* The bands and the stages change no pixel, at any fog level and with both filters. */
static void check_threads(void) {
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
            TinyResult alone, shared;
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

/* The lit scene has its own picture, the same on any number of threads. */
static void check_light(void) {
    TinyRun run = {.frames = 2,
                   .warm = 1,
                   .width = 160,
                   .height = 90,
                   .threads = 1,
                   .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    TinyResult plain, alone, shared;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &plain), "the scene runs without lights");
    run.scene.lit = true;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &alone), "the lit scene runs");
    run.threads = 5;
    Test_Check(Tiny_Bench(&run, &host, nullptr, &shared), "more threads draw it");
    Test_Check(alone.pictures != plain.pictures, "the lights show");
    Test_Check(shared.pictures == alone.pictures, "every thread lights a pixel the same way");
}

static void check_stages(void) {
    const TinyHost slow = {slow_now, fake_cpu, fake_peak, fake_load};
    TinyRun run = {.frames = 3,
                   .warm = 1,
                   .width = 160,
                   .height = 90,
                   .threads = 1,
                   .scene = {.fog_level = R_FOG_LEVEL_LINEAR}};
    TinyResult quiet, staged;
    Test_Check(Tiny_Bench(&run, &slow, nullptr, &quiet), "a run without stages");
    run.stages = true;
    Test_Check(Tiny_Bench(&run, &slow, nullptr, &staged), "a run with stages");
    Test_Check(quiet.pictures == staged.pictures, "the measure changes no pixel");
    for (size_t i = 0; i < SOFT_STAGES; i++)
        Test_Check(quiet.numbers.stage_ms[i] == 0.0 && staged.numbers.stage_ms[i] > 0.0,
                   "every stage is measured, and only when asked for");
}

int main(void) {
    check_sum();
    check_pool();
    SoftPool *pool = Soft_PoolCreate(2);
    Test_Check(pool != nullptr, "two threads start");
    SoftViewSpec spec = {.width = SIDE, .height = SIDE, .workers = Soft_PoolWorkers(pool)};
    SoftView *view = Soft_ViewCreate(&spec);
    Test_Check(view != nullptr, "a picture is made");
    spec.workers.threads = 0;
    Test_Check(Soft_ViewCreate(&spec) == nullptr, "a picture without threads is refused");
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
    return 0;
}
