/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Picture per render, the late latch camera offset and the authored cadence, swept over the shared test matrix rates. The
 * authored 30 Hz cadence comes from motech_interp_cadence_due and must hold at every tick rate and every render rate with
 * no cap on the renders and no speedup. Every render presents on the real renderer plugin over a fake platform, at r_smp 0
 * and again at r_smp 1, and the latch turns the presented pass without touching the pass the frame keeps. No expected
 * value comes from a table: each one is derived from the rate of the row. */
#include "motech/interp.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "renderer/r_plugin.h"
#include "renderer/r_smp.h"
#include "test_check.h"
#include "test_matrix.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TARGET = 16 };

/** The authored rate of the cartridge in frames a second. */
#define AUTHORED_HZ 30.0

static _Atomic uint32_t rendered, presented;
static uint32_t size_w, size_h;
static float shown_matrix[16];
static _Atomic bool shown_set;

/**
 * Fake platform: records the fixed render size.
 *
 * @param width Requested width.
 * @param height Requested height.
 * @return Always true.
 */
static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

/**
 * Fake platform: reports the size last set.
 *
 * @param width Receives the width.
 * @param height Receives the height.
 * @return Always true.
 */
static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

/**
 * Fake platform: accepts every texture upload.
 *
 * @param resources Texture table.
 * @param keep Textures kept from the previous table.
 * @return Always true.
 */
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

/**
 * Fake platform: counts the drawn lists and keeps the projection of the first native pass of the last one.
 *
 * @param commands List drawn.
 * @return True when the list is valid.
 */
static bool fake_render(const R_CommandList *commands) {
    atomic_fetch_add(&rendered, 1);
    if (commands->pass_count > 0 && commands->passes[0].has_mesh) {
        memcpy(shown_matrix, commands->passes[0].projection.matrix, sizeof shown_matrix);
        atomic_store(&shown_set, true);
    }
    return R_Validate(commands);
}

/**
 * Fake platform: counts presents.
 *
 * @return Always true.
 */
static bool fake_present(void) {
    atomic_fetch_add(&presented, 1);
    return true;
}

/**
 * Fake platform: a grey frame of the render size.
 *
 * @param rgb Receives the pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when memory was available.
 */
static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = calloc((size_t)size_w * size_h, 3u);
    *width = size_w;
    *height = size_h;
    return *rgb != nullptr;
}

/**
 * Fake platform: frees a capture.
 *
 * @param rgb Pixels from fake_capture.
 */
static void fake_free_capture(unsigned char *rgb) {
    free(rgb);
}

/** What a loop at one tick rate and one render rate did. */
typedef struct {
    double tick_hz;
    double render_hz;
    double seconds;
} Pair;

/**
 * Runs the engine loop of one tick rate at one render rate and checks the authored cadence it leaves.
 *
 * @param rate The render rate of the sweep.
 * @param user The Pair whose tick rate is fixed and whose render rate this fills in.
 * @return Zero when the cadence held.
 */
static int check_render_rate(const TestMatrixRate *rate, void *user) {
    const Pair *pair = user;
    const double dt = 1.0 / pair->tick_hz;
    const double render_dt = TestMatrix_FrameSeconds(rate);
    const unsigned renders = (unsigned)llround((double)rate->hz * pair->seconds);
    uint64_t ticks = 0, built = 0, per_render_worst = 0;
    double acc = 0.0;
    char what[160];
    for (unsigned i = 0; i < renders; ++i) {
        acc += render_dt;
        uint64_t taken = 0;
        while (acc >= dt) {
            acc -= dt;
            ++taken;
        }
        ticks += taken;
        uint64_t due = 0;
        Com_Text(what, sizeof what, "%.0f Hz ticks at %u Hz render: cadence call is accepted", pair->tick_hz, rate->hz);
        Test_Check(motech_interp_cadence_due(pair->tick_hz, AUTHORED_HZ, ticks, built, &due) == MOTECH_OK, what);
        built += due;
        if (due > per_render_worst)
            per_render_worst = due;
        /* a picture is owed for this render: the window of it stands at an alpha of 0 to 1 */
        MoTechInterpPictureWindow window;
        Com_Text(what, sizeof what, "%u Hz render: the picture window is valid", rate->hz);
        Test_Check(motech_interp_picture_window((double)i * render_dt, (double)(i + 1) * render_dt, acc, dt, &window) ==
                       MOTECH_OK,
                   what);
    }
    /* no cap: the frames due follow the ticks, and the ticks follow the clock, so the count is the authored rate times the
     * time and never the render count. No speedup: it is never more than that plus the frame of the last partial step. */
    const double expected = AUTHORED_HZ * ((double)ticks / pair->tick_hz);
    Com_Text(what, sizeof what, "%.0f Hz ticks at %u Hz render: %llu authored frames of %.2f expected", pair->tick_hz, rate->hz,
             (unsigned long long)built, expected);
    Test_Check(fabs((double)built - expected) <= 1.0, what);
    const double clock_ticks = pair->seconds * pair->tick_hz;
    Com_Text(what, sizeof what, "%.0f Hz ticks at %u Hz render: the ticks follow the clock", pair->tick_hz, rate->hz);
    Test_Check(fabs((double)ticks - clock_ticks) <= 1.0 + pair->tick_hz / (double)rate->hz, what);
    /* a render that outruns the authored rate never builds twice for one frame due */
    if (pair->tick_hz >= AUTHORED_HZ && (double)rate->hz >= pair->tick_hz) {
        Com_Text(what, sizeof what, "%.0f Hz ticks at %u Hz render: at most one frame is due a render", pair->tick_hz, rate->hz);
        Test_Check(per_render_worst <= 1, what);
    }
    return 0;
}

/**
 * Sweeps the authored cadence over every tick rate of the matrix against every render rate of it.
 *
 * @param tick The tick rate row.
 * @param user Unused.
 * @return Zero when the cadence held at every render rate.
 */
static int check_tick_rate(const TestMatrixRate *tick, void *user) {
    (void)user;
    Pair pair = {.tick_hz = (double)tick->hz, .render_hz = 0.0, .seconds = 10.0};
    return TestMatrix_EachRate(check_render_rate, &pair);
}

/**
 * Checks the refusals of the two MoTech calls the loop is wired to.
 */
static void interp_refusals(void) {
    uint64_t due = 99;
    MoTechInterpPictureWindow window = {-1.0, -1.0};
    Test_Check(motech_interp_cadence_due(0.0, AUTHORED_HZ, 1, 0, &due) != MOTECH_OK && due == 99, "a tick rate of 0 is refused");
    Test_Check(motech_interp_cadence_due((double)test_matrix_rates[0].hz, AUTHORED_HZ, 1, 5, &due) != MOTECH_OK && due == 99,
               "a last frame ahead of the frames due is refused");
    Test_Check(motech_interp_picture_window(2.0, 1.0, 0.0, 0.01, &window) != MOTECH_OK && window.dt == -1.0,
               "a clock that went back is refused");
    Test_Check(motech_interp_picture_window(1.0, 2.0, 0.5, 0.01, &window) != MOTECH_OK, "an alpha above 1 is refused");
}

/**
 * Compares two 4 by 4 matrices bit for bit.
 *
 * @param a The first matrix.
 * @param b The second matrix.
 * @return True when every element holds the same bits.
 */
static bool same_matrix(const float *a, const float *b) {
    for (int i = 0; i < 16; ++i) {
        uint32_t left, right;
        memcpy(&left, &a[i], sizeof left);
        memcpy(&right, &b[i], sizeof right);
        if (left != right)
            return false;
    }
    return true;
}

/**
 * Gives the matrix of the fixture lens for a camera at the origin with a heading and a pitch.
 *
 * @param yaw Turn to the right in radians.
 * @param pitch Turn up in radians.
 * @param out Receives the matrix, column major.
 */
static void lens_at(double yaw, double pitch, double out[16]) {
    const double right[3] = {cos(yaw), 0.0, sin(yaw)};
    const double up[3] = {-sin(yaw) * sin(pitch), cos(pitch), cos(yaw) * sin(pitch)};
    const double ahead[3] = {sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch)};
    for (size_t i = 0; i < 3; ++i) {
        out[i * 4 + 0] = 1.2 * right[i];
        out[i * 4 + 1] = 2.1 * up[i];
        out[i * 4 + 2] = ahead[i];
        out[i * 4 + 3] = ahead[i];
    }
    out[12] = out[13] = out[15] = 0.0;
    out[14] = -0.1;
}

/**
 * Presents a known perspective pass, then replays it with and without a latch, and checks what the platform was given.
 *
 * @param api The renderer table.
 * @param yaw Turn to the right in radians.
 * @param pitch Turn up in radians.
 */
static void check_latch(const MoTechRendererApi *api, double yaw, double pitch) {
    static const R_Vertex vertices[3] = {{{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},
                                         {{1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 0.0f}},
                                         {{0.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}}};
    static const uint32_t indices[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batch = {0, 3, 0, 0};
    R_Pass pass;
    R_PassInit(&pass);
    pass.view = 1;
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = vertices,
                         .vertex_count = 3,
                         .indices = indices,
                         .index_count = 3,
                         .materials = &material,
                         .material_count = 1,
                         .batches = &batch,
                         .batch_count = 1};
    /* a perspective matrix of a lens: column major, the clip w is minus the view depth, the focal scales are 1.2 and 2.1 */
    memset(pass.projection.matrix, 0, sizeof pass.projection.matrix);
    pass.projection.matrix[0] = 1.2f;
    pass.projection.matrix[5] = 2.1f;
    pass.projection.matrix[10] = -1.0f;
    pass.projection.matrix[11] = -1.0f;
    pass.projection.matrix[14] = -0.1f;
    const float built[16] = {1.2f, 0, 0, 0, 0, 2.1f, 0, 0, 0, 0, -1.0f, -1.0f, 0, 0, -0.1f, 0};
    static_assert(sizeof pass.projection.matrix == sizeof built, "the projection is 4 by 4 floats");
    Test_Check(same_matrix(pass.projection.matrix, built), "the fixture lens is the one the check derives from");

    Test_Check(R_FrameLatch(0, yaw, pitch) != MOTECH_OK, "a latch outside a frame is refused");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_FramePass(&pass) == MOTECH_OK, "the world frame records");
    Test_Check(R_FrameLatch(0, NAN, 0.0) != MOTECH_OK && R_FrameLatch(0, 0.0, INFINITY) != MOTECH_OK, "a latch that is not finite is refused");
    Test_Check(R_FrameLatch(0, 1.5, 0.0) != MOTECH_OK && R_FrameLatch(0, 0.0, -1.5) != MOTECH_OK, "a turn of 1.5 radians is refused");
    Test_Check(R_FrameLatch(-1, yaw, pitch) == MOTECH_ERR_INVALID,
               "a latch of no player view is refused");
    Test_Check(R_FrameLatch(COM_SEAT_MAX, 0.0, 0.0) == MOTECH_OK, "the views that may turn late have no limit");
    Test_Check(R_FrameLatch(0, yaw, pitch) == MOTECH_OK, "a late latch is taken inside a frame");
    atomic_store(&shown_set, false);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the latched frame presents");
    R_SmpDrain();
    Test_Check(atomic_load(&shown_set), "the platform drew the world pass");
    /* the presented pass is the one of a camera that stands at the turn */
    double expected[16];
    lens_at(yaw, pitch, expected);
    for (int i = 0; i < 16; ++i)
        Test_Check(fabs((double)shown_matrix[i] - expected[i]) <= 1e-5, "the presented pass is the view at the turn");

    /* a turn too wide for the built frame, here the jump of a pointer from the middle of the screen, shows the view as built */
    Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && R_FrameLatch(0, yaw, pitch) == MOTECH_OK &&
                   R_FrameLatch(0, -2.234021, 1.047198) == MOTECH_ERR_UNSUPPORTED,
               "a wide turn is refused after a small one");
    atomic_store(&shown_set, false);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame of the refused turn presents");
    R_SmpDrain();
    Test_Check(atomic_load(&shown_set) && same_matrix(shown_matrix, built), "a refused turn leaves the frame unlatched");

    /* the replay keeps the pass as it was built: no latch, no shift, and its own latch is its own */
    Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "the world replays");
    atomic_store(&shown_set, false);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the replay presents with no latch");
    R_SmpDrain();
    Test_Check(atomic_load(&shown_set) && same_matrix(shown_matrix, built),
               "a replay with no latch draws the world as it was built");
    Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && R_FrameLatch(0, -yaw, -pitch) == MOTECH_OK, "the replay latches its own turn");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the second latched replay presents");
    R_SmpDrain();
    lens_at(-yaw, -pitch, expected);
    for (int i = 0; i < 16; ++i)
        Test_Check(fabs((double)shown_matrix[i] - expected[i]) <= 1e-5, "a replay turns by the turn it holds, not the one before");

    /* the turn of one player leaves the view of another and a pass of no player as they were built */
    static const uint32_t others[] = {0, 2, COM_SEAT_MAX, COM_SEAT_MAX + 1, UINT32_MAX};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i) {
        pass.view = others[i];
        Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_FramePass(&pass) == MOTECH_OK &&
                       R_FrameLatch(0, yaw, pitch) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK,
                   "another view presents under a turn");
        R_SmpDrain();
        Test_Check(same_matrix(shown_matrix, built), "a turn of the first player turns no other view");
    }
    /* with a turn for every player at once, the view of each seat turns by its own */
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        pass.view = (uint32_t)seat + 1U;
        Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_FramePass(&pass) == MOTECH_OK, "the view of a seat records");
        for (int player = 0; player < COM_SEAT_MAX; ++player)
            Test_Check(R_FrameLatch(player, 0.01 * (player + 1), -0.005 * (player + 1)) == MOTECH_OK, "each player has a turn");
        Test_Check(api->end_frame(api->self) == MOTECH_OK, "the view of a seat presents");
        R_SmpDrain();
        lens_at(0.01 * (seat + 1), -0.005 * (seat + 1), expected);
        for (int i = 0; i < 16; ++i)
            Test_Check(fabs((double)shown_matrix[i] - expected[i]) <= 1e-5, "a view turns by the turn of its own player");
    }
    pass.view = 1;

    /* a pass held to the camera stays where it is on screen, lit or not */
    pass.held = true;
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_FramePass(&pass) == MOTECH_OK &&
                   R_FrameLatch(0, yaw, pitch) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK,
               "a held pass presents under a turn");
    R_SmpDrain();
    Test_Check(same_matrix(shown_matrix, built), "a held pass does not turn");
}

/**
 * Presents every render of a run at one display rate through the plugin and counts what reached the platform.
 *
 * @param rate Matrix row, the display rate.
 * @param user Pointer to the smp flag.
 * @return Zero when every render presented.
 */
static int check_presents(const TestMatrixRate *rate, void *user) {
    const bool smp = *(const bool *)user;
    const MoTechRendererApi *api = R_RendererApi();
    const unsigned renders = (unsigned)llround((double)rate->hz * 2.0);
    char what[128];
    R_SmpDrain();
    const uint32_t drawn = atomic_load(&rendered), shown = atomic_load(&presented);
    for (unsigned i = 0; i < renders; ++i) {
        Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "a render begins a fresh picture");
        Test_Check(R_FrameLatch(0, 0.0001 * (double)(i % 7), 0.0) == MOTECH_OK, "a render latches its turn");
        Test_Check(api->end_frame(api->self) == MOTECH_OK, "a render presents");
    }
    R_SmpDrain();
    const uint32_t made = atomic_load(&rendered) - drawn, put = atomic_load(&presented) - shown;
    Com_Text(what, sizeof what, "%u Hz display, r_smp %d: %u renders drew %u and presented %u", rate->hz, smp ? 1 : 0, renders, made, put);
    /* inline every render is one picture. The render thread may replace a picture it did not take yet, never all of them. */
    Test_Check(smp ? (made >= 1 && made <= renders && put == made) : (made == renders && put == renders), what);
    return 0;
}

/**
 * Binds the plugin at one r_smp setting and runs the presents and the latch checks.
 *
 * @param smp True to draw on the render thread.
 */
static void run(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the fake platform binds");
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad dot = {{0, 0, 1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK,
               "a first frame presents");
    Test_Check(TestMatrix_EachRate(check_presents, &(bool){smp}) == 0, "every render of every rate presents");
    /* the latch of the lens: a spread of turns, none from a table of expected shifts */
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        const double step = 1.0 / (double)test_matrix_rates[i].hz;
        check_latch(api, 4.0 * step, -2.5 * step);
    }
    R_PluginShutdown();
}

/**
 * Runs the cadence, picture and latch checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    interp_refusals();
    Test_Check(TestMatrix_EachRate(check_tick_rate, nullptr) == 0, "the authored cadence holds at every tick and render rate");
    run(false);
    run(true);
    puts("framerate cadence: picture per render, late latch and authored cadence passed at r_smp 0 and 1");
    return 0;
}
