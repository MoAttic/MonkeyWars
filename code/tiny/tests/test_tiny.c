/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Tiny benchmark: the numbers of a run, the picture that the processor draws and the fixed
 * scene. The clocks are made up, and no window or GPU is used. */
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "tiny/tiny_bench.h"
#include "tiny/tiny_view.h"

enum { SIDE = 64 };
static constexpr uint32_t RED = 0xFF0000FFu, GREEN = 0xFF00FF00u, BLACK = 0xFF000000u;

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

/* One triangle over the left upper half of the picture, at a depth and in a color. */
typedef struct {
    R_Vertex vertices[3];
    uint32_t indices[3];
    R_Material material;
    R_Batch batch;
    R_DrawState state;
    R_Pass pass;
} Shot;

static void make_shot(Shot *shot, float depth, float red, float green) {
    *shot = (Shot){.indices = {0, 1, 2},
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
static bool draw_shots(TinyView *view, Shot *const *shots, size_t count) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list;
    R_Begin(&list, black);
    bool drawn = true;
    for (size_t i = 0; i < count; i++) {
        if (i == 0) {
            shots[i]->pass.clear_flags = R_CLEAR_ALL;
            memcpy(shots[i]->pass.clear_color, black, sizeof black);
        }
        drawn = drawn && R_SubmitPass(&list, &shots[i]->pass);
    }
    drawn = drawn && Tiny_ViewDraw(view, &list);
    R_Free(&list);
    return drawn;
}

static void check_picture(TinyView *view) {
    const uint32_t *pixels = Tiny_ViewPixels(view);
    Shot front, back;
    make_shot(&front, 0.25f, 1.0f, 0.0f);
    make_shot(&back, 0.75f, 0.0f, 1.0f);
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2), "two triangles draw");
    Test_Check(pixels[0] == RED && pixels[SIDE * SIDE - 1] == BLACK,
               "the nearer one covers its half alone");
    Test_Check(Tiny_ViewTriangles(view) == 2, "both are counted");
    back.state.depth_test = false;
    Test_Check(draw_shots(view, (Shot *[]){&front, &back}, 2) && pixels[0] == GREEN,
               "no depth test draws over");
    front.state.cull_mode = R_CULL_BACK;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == RED, "a front face stays");
    front.state.cull_mode = R_CULL_FRONT;
    Test_Check(draw_shots(view, (Shot *[]){&front}, 1) && pixels[0] == BLACK,
               "a hidden front face is left out");
}

static void check_blend_and_fog(TinyView *view) {
    const uint32_t *pixels = Tiny_ViewPixels(view);
    Shot under, over;
    make_shot(&under, 0.75f, 1.0f, 0.0f);
    make_shot(&over, 0.25f, 0.0f, 1.0f);
    over.state.blend_mode = R_BLEND_ADDITIVE;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2) && pixels[0] == (RED | GREEN),
               "light adds up");
    over.state.blend_mode = R_BLEND_ALPHA;
    for (size_t i = 0; i < 3u; i++)
        over.vertices[i].color[3] = 0.5f;
    Test_Check(draw_shots(view, (Shot *[]){&under, &over}, 2), "a half clear triangle draws");
    Test_Check((pixels[0] & 0xFFu) - 126u < 4u && (pixels[0] >> 8u & 0xFFu) - 126u < 4u,
               "both colors show by half");
    under.pass.fog = (R_FogState){.enabled = true, .far_plane = 0.5f, .color = {0, 1, 0, 1}};
    Test_Check(draw_shots(view, (Shot *[]){&under}, 1) && pixels[0] == GREEN,
               "a surface past the fog takes its color");
    under.state.blend_mode = R_BLEND_SCREEN;
    Test_Check(!draw_shots(view, (Shot *[]){&under}, 1), "a blend that is not drawn is refused");
}

static void check_texture(TinyView *view) {
    /* A near corner behind the eye is cut off, and the texture repeats its four texels. */
    static const uint32_t texels[4] = {RED, GREEN, GREEN, RED};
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
    const uint32_t *pixels = Tiny_ViewPixels(view);
    Test_Check(draw_shots(view, (Shot *[]){&shot}, 1), "a textured triangle draws");
    Test_Check(pixels[0] == RED && pixels[SIDE - 2] == GREEN, "the texels lie across the picture");
    shot.vertices[0].position[2] = -0.5f;
    Test_Check(draw_shots(view, (Shot *[]){&shot}, 1) && pixels[0] == BLACK,
               "what lies before the near plane is cut");
    Test_Check(pixels[SIDE - 2] != BLACK && Tiny_ViewTriangles(view) == 2,
               "the rest of it stays as two triangles");
}

static void check_run(void) {
    const TinyRun run = {.frames = 3, .warm = 1, .width = 160, .height = 90};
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
    const TinyRun empty = {.frames = 1, .warm = 1, .width = 160, .height = 90};
    Test_Check(!Tiny_Bench(&empty, &host, nullptr, &again),
               "a run without a measured frame is refused");
    const TinyRun flat = {.frames = 2, .warm = 1, .width = 160, .height = 0};
    Test_Check(!Tiny_Bench(&flat, &host, nullptr, &again), "a picture without a side is refused");
}

int main(void) {
    check_sum();
    TinyView *view = Tiny_ViewCreate(SIDE, SIDE);
    Test_Check(view != nullptr, "a picture is made");
    check_picture(view);
    check_blend_and_fog(view);
    check_texture(view);
    Tiny_ViewDestroy(view);
    check_run();
    return 0;
}
