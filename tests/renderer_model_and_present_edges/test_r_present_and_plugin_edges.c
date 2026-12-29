/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Edge cases of the pass target resolution (renderer/r_present.h) and the renderer plugin (renderer/r_plugin.h):
 * odd and degenerate surface sizes, odd present rates and the limits of the picture settings.
 */
#include "renderer/r_plugin.h"
#include "renderer/r_present.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t size_w, size_h, drawn_w, drawn_h, frames, samples_set;

static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(const R_CommandList *commands) {
    ++frames;
    drawn_w = commands->world_width ? commands->world_width : size_w;
    drawn_h = commands->world_height ? commands->world_height : size_h;
    return R_Validate(commands);
}

static bool fake_present(void) { return true; }

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = calloc((size_t)size_w * size_h, 3u);
    *width = size_w;
    *height = size_h;
    return *rgb != nullptr;
}

static void fake_free_capture(unsigned char *rgb) { free(rgb); }

static bool fake_set_msaa(uint32_t samples) {
    samples_set = samples;
    return true;
}

static bool fake_set_world_smooth(int on) {
    (void)on;
    return true;
}

static const R_HostSys platform = {.present = fake_present,
                                   .capture_to_memory = fake_capture,
                                   .free_capture = fake_free_capture,
                                   .render_target_size = fake_render_target_size,
                                   .update_resources = fake_update_resources,
                                   .render = fake_render,
                                   .set_msaa = fake_set_msaa,
                                   .set_world_smooth = fake_set_world_smooth,
                                   .set_render_size = fake_set_render_size};

typedef struct Extent {
    uint32_t width, height;
} Extent;

static const Extent surfaces[] = {{1337, 777}, {419, 1999}, {20000, 10984}, {1, 1}, {INT32_MAX, INT32_MAX}};

static bool cover_is(R_Viewport viewport, R_Scissor want) {
    R_Scissor got = {0};
    return R_ViewportCover(&viewport, &got) && got.enabled && got.x == want.x && got.y == want.y &&
           got.width == want.width && got.height == want.height;
}

static bool cover_refused(R_Viewport viewport) {
    R_Scissor got = {7, 8, 9, 10, false};
    return !R_ViewportCover(&viewport, &got) && got.x == 7 && got.y == 8 && got.width == 9 && got.height == 10 &&
           !got.enabled;
}

static void test_viewport_cover(void) {
    const R_Viewport whole = {0, 0, 1337, 777, 0, 1, true};
    R_Scissor out = {0};
    Test_Check(!R_ViewportCover(nullptr, &out) && !R_ViewportCover(&whole, nullptr), "null arguments are refused");
    Test_Check(cover_is(whole, (R_Scissor){0, 0, 1337, 777, true}), "a whole 1337x777 view");
    Test_Check(cover_is((R_Viewport){668.5f, 0, 668.5f, 777, 0, 1, true}, (R_Scissor){668, 0, 669, 777, true}) &&
                   cover_is((R_Viewport){0, 0, 668.5f, 777, 0, 1, true}, (R_Scissor){0, 0, 669, 777, true}),
               "split halves of an odd width round outward and share the middle pixel");
    Test_Check(cover_is((R_Viewport){0, 999.5f, 419, 999.5f, 0, 1, true}, (R_Scissor){0, 999, 419, 1000, true}),
               "a split half of an odd height");
    Test_Check(cover_is((R_Viewport){-0.5f, -0.5f, 1, 1, 0, 1, true}, (R_Scissor){-1, -1, 2, 2, true}),
               "a view over the corner keeps its outside part");
    Test_Check(cover_is((R_Viewport){0, 0, FLT_MIN, FLT_MIN, 0, 1, true}, (R_Scissor){0, 0, 1, 1, true}),
               "the smallest view at the origin covers one pixel");

    R_Viewport v = whole;
    v.enabled = false;
    Test_Check(cover_refused(v), "a disabled view");
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        float *const fields[] = {&v.x, &v.y, &v.width, &v.height};
        for (size_t f = 0; f < 4; ++f) {
            v = whole;
            *fields[f] = bad[i];
            Test_Check(cover_refused(v), "a bound that is not finite");
        }
    }
    static const float empty[] = {0.0f, -0.0f, -1.0f, -1337.0f};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
        v = whole;
        v.width = empty[i];
        Test_Check(cover_refused(v), "an empty or negative width");
        v = whole;
        v.height = empty[i];
        Test_Check(cover_refused(v), "an empty or negative height");
    }
    v = whole;
    v.x = 3.0e9f;
    Test_Check(cover_refused(v), "an origin past the scissor range");
    v.x = -3.0e9f;
    Test_Check(cover_refused(v), "an origin below the scissor range");
    v = whole;
    v.width = 3.0e9f;
    Test_Check(cover_refused(v), "a far edge past the scissor range");
    v.x = -2.0e9f;
    v.width = 4.0e9f;
    Test_Check(cover_refused(v), "a width past the scissor range with both edges inside it");
}

static void test_pass_target(void) {
    R_Pass pass;
    R_PassInit(&pass);
    R_PassTarget t;
    R_ResolvePassTarget(&pass, 0, 1337, 777, nullptr);
    memset(&t, 0xff, sizeof t);
    R_ResolvePassTarget(nullptr, 0, 1337, 777, &t);
    Test_Check(!t.clear_color && !t.clear_depth && t.scissor_w == 0 && t.viewport_w == 0.0f, "no pass zeroes the out");

    for (size_t i = 0; i < sizeof surfaces / sizeof surfaces[0]; ++i) {
        const Extent s = surfaces[i];
        R_ResolvePassTarget(&pass, 0, s.width, s.height, &t);
        Test_Check(t.clear_color && t.clear_depth && t.color[3] == 1.0f && t.scissor_w == s.width &&
                       t.scissor_h == s.height && t.viewport_w == (float)s.width && t.max_depth == 1.0f,
                   "the first pass clears and covers the surface");
        R_ResolvePassTarget(&pass, SIZE_MAX, s.width, s.height, &t);
        Test_Check(!t.clear_color && !t.clear_depth, "a later pass clears nothing it did not ask for");
    }
    R_ResolvePassTarget(&pass, 0, 0, 0, &t);
    Test_Check(t.scissor_w == 0 && t.scissor_h == 0 && t.viewport_w == 0.0f, "an empty surface stays empty");

    pass.scissor = (R_Scissor){INT32_MAX, INT32_MAX, UINT32_MAX, UINT32_MAX, true};
    R_ResolvePassTarget(&pass, 0, 1337, 777, &t);
    Test_Check(t.scissor_x == 0 && t.scissor_y == 0 && t.scissor_w == 0 && t.scissor_h == 0, "a scissor past the edge");
    pass.scissor = (R_Scissor){INT32_MIN, INT32_MIN, UINT32_MAX, UINT32_MAX, true};
    R_ResolvePassTarget(&pass, 0, 419, 1999, &t);
    Test_Check(t.scissor_x == 0 && t.scissor_y == 0 && t.scissor_w == 419 && t.scissor_h == 1999,
               "a scissor wider than every surface is clamped to it");
    pass.scissor = (R_Scissor){-100, 10, 50, 10, true};
    R_ResolvePassTarget(&pass, 0, 1337, 777, &t);
    Test_Check(t.scissor_w == 0 && t.scissor_h == 0 && t.scissor_y == 0, "a scissor left of the surface is empty");
    pass.scissor = (R_Scissor){1300, 700, 100, 100, true};
    R_ResolvePassTarget(&pass, 0, 1337, 777, &t);
    Test_Check(t.scissor_x == 1300 && t.scissor_y == 700 && t.scissor_w == 37 && t.scissor_h == 77,
               "a scissor over the corner keeps the inside part");

    pass.viewport = (R_Viewport){10, 20, 30, 40, 0.25f, 0.75f, true};
    R_ResolvePassTarget(&pass, 1, 1337, 777, &t);
    Test_Check(t.viewport_x == 10.0f && t.viewport_h == 40.0f && t.min_depth == 0.25f && t.max_depth == 0.75f,
               "a finite viewport is kept");
    float *const fields[] = {&pass.viewport.x,         &pass.viewport.y,         &pass.viewport.width,
                             &pass.viewport.height,    &pass.viewport.min_depth, &pass.viewport.max_depth};
    for (size_t f = 0; f < sizeof fields / sizeof fields[0]; ++f) {
        pass.viewport = (R_Viewport){10, 20, 30, 40, 0.25f, 0.75f, true};
        *fields[f] = NAN;
        R_ResolvePassTarget(&pass, 1, 1337, 777, &t);
        Test_Check(t.viewport_x == 0.0f && t.viewport_w == 1337.0f && t.viewport_h == 777.0f && t.min_depth == 0.0f &&
                       t.max_depth == 1.0f,
                   "a viewport that is not finite gives the whole surface");
    }
}

static void test_bind_and_sizes(void) {
    Test_Check(!R_FrameReplayable() && !R_PluginSmp(), "nothing is bound yet");
    R_HostSys broken = platform;
    broken.render = nullptr;
    Test_Check(R_PluginBind(nullptr, false) == MOTECH_ERR_CONTRACT &&
                   R_PluginBind(&broken, false) == MOTECH_ERR_CONTRACT,
               "no table and an incomplete table are refused");
    broken = platform;
    broken.set_render_size = nullptr;
    Test_Check(R_PluginBind(&broken, false) == MOTECH_ERR_CONTRACT, "a table with no render size is refused");
    Test_Check(R_PluginBind(&platform, false) == MOTECH_OK, "a full table binds");
    Test_Check(R_PluginBind(&platform, false) == MOTECH_ERR_EXISTS, "a second bind is refused");

    static const Extent unusable[] = {
        {0, 0}, {0, 777}, {1337, 0}, {(uint32_t)INT32_MAX + 1u, 1}, {1, UINT32_MAX}, {UINT32_MAX, UINT32_MAX}};
    for (size_t i = 0; i < sizeof unusable / sizeof unusable[0]; ++i)
        Test_Check(R_FrameBegin(unusable[i].width, unusable[i].height) == MOTECH_ERR_INVALID, "an unusable size");
    for (size_t i = 0; i < sizeof surfaces / sizeof surfaces[0]; ++i) {
        R_FramePacket packet = {0};
        Test_Check(R_FrameBegin(surfaces[i].width, surfaces[i].height) == MOTECH_OK, "a surface begins");
        Test_Check(R_FrameBegin(surfaces[i].width, surfaces[i].height) == MOTECH_ERR_INVALID, "a second begin");
        Test_Check(size_w == surfaces[i].width && size_h == surfaces[i].height, "the platform has the size");
        Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 0, "an empty frame ends");
        R_FramePacketFree(&packet);
    }
}

static void test_calls_outside_and_bad_values(void) {
    const MoTechRendererApi *api = R_RendererApi();
    const R_Texture *table = nullptr;
    size_t count = 0;
    R_Pass pass;
    R_PassInit(&pass);
    R_FramePacket packet = {0};
    Test_Check(R_FrameLatch(0, 0.0, 0.0) == MOTECH_ERR_INVALID && R_FrameTextures(&table, &count) == MOTECH_ERR_INVALID &&
                   R_FramePass(&pass) == MOTECH_ERR_INVALID && R_FrameEnd(&packet) == MOTECH_ERR_INVALID &&
                   api->end_frame(api->self) == MOTECH_ERR_INVALID,
               "frame calls outside a frame are refused");

    Test_Check(R_FrameBegin(1337, 777) == MOTECH_OK, "a frame begins");
    static const double bad_turns[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad_turns / sizeof bad_turns[0]; ++i)
        Test_Check(R_FrameLatch(0, bad_turns[i], 0.0) == MOTECH_ERR_INVALID &&
                       R_FrameLatch(0, 0.0, bad_turns[i]) == MOTECH_ERR_INVALID,
                   "a turn that is not finite is refused");
    static const double wide_turns[] = {1.5, -1.5, -2.234021, DBL_MAX};
    for (size_t i = 0; i < sizeof wide_turns / sizeof wide_turns[0]; ++i)
        Test_Check(R_FrameLatch(0, wide_turns[i], 0.0) == MOTECH_ERR_UNSUPPORTED &&
                       R_FrameLatch(0, 0.0, wide_turns[i]) == MOTECH_ERR_UNSUPPORTED,
                   "a turn too wide for the built frame is refused as such");
    Test_Check(R_FrameLatch(0, nextafter(1.5, 0.0), -nextafter(1.5, 0.0)) == MOTECH_OK, "a turn just under the limit");
    char error[8] = "";
    Test_Check(R_PluginSetSmp(true, error, sizeof error) == MOTECH_ERR_INVALID && error[0] != '\0' && !R_PluginSmp(),
               "no smp switch inside a frame, and the short message fits");
    Test_Check(R_FrameTextures(nullptr, &count) == MOTECH_ERR_INVALID &&
                   R_FrameTextures(&table, nullptr) == MOTECH_ERR_INVALID &&
                   R_FrameEnd(nullptr) == MOTECH_ERR_INVALID,
               "missing outputs are refused and the frame stays open");
    Test_Check(R_FramePass(nullptr) == MOTECH_ERR_INVALID, "no pass");
    R_Pass broken = pass;
    broken.projection.matrix[0] = NAN;
    Test_Check(R_FramePass(&broken) == MOTECH_ERR_INVALID, "a projection that is not finite");
    broken = pass;
    broken.viewport = (R_Viewport){0, 0, 0, 777, 0, 1, true};
    Test_Check(R_FramePass(&broken) == MOTECH_ERR_INVALID, "an empty viewport");
    broken = pass;
    broken.clear_depth = 1.001f;
    Test_Check(R_FramePass(&broken) == MOTECH_ERR_INVALID, "a clear depth past one");

    Test_Check(api->set_viewport(api->self, (MoTechViewport){0, 0, -1, 1}) == MOTECH_ERR_INVALID &&
                   api->set_viewport(api->self, (MoTechViewport){0, 0, 1, INT32_MIN}) == MOTECH_ERR_INVALID,
               "a negative viewport");
    Test_Check(api->set_camera(api->self, nullptr) == MOTECH_ERR_INVALID &&
                   api->set_camera(api->self, &(MoTechCamera){0, 0, 0}) == MOTECH_ERR_INVALID &&
                   api->set_camera(api->self, &(MoTechCamera){NAN, 0, 1}) == MOTECH_ERR_INVALID &&
                   api->set_camera(api->self, &(MoTechCamera){0, 0, INFINITY}) == MOTECH_ERR_INVALID,
               "a camera with no zoom or a value that is not finite");
    MoTechQuad quad = {{0, 0, -1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    Test_Check(api->draw_quad(api->self, nullptr) == MOTECH_ERR_INVALID &&
                   api->draw_quad(api->self, &quad) == MOTECH_ERR_INVALID &&
                   api->draw_9slice(api->self, nullptr) == MOTECH_ERR_INVALID &&
                   api->draw_mesh(api->self, nullptr) == MOTECH_ERR_INVALID,
               "missing and negative draws");

    /* A viewport larger than the surface is clipped to it, and one wholly outside draws nothing. */
    quad.dst = (MoTechRect){0, 0, 5, 5};
    Test_Check(api->set_viewport(api->self, (MoTechViewport){2000, 0, 10, 10}) == MOTECH_OK &&
                   api->draw_quad(api->self, &quad) == MOTECH_OK,
               "an outside viewport takes a quad");
    Test_Check(api->set_viewport(api->self, (MoTechViewport){1000, 500, 419, 1999}) == MOTECH_OK &&
                   api->draw_quad(api->self, &quad) == MOTECH_OK,
               "a tall viewport takes a quad");
    Test_Check(R_FramePass(&pass) == MOTECH_ERR_INVALID, "a native pass after 2D is refused");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1, "one clipped pass is recorded");
    const R_Scissor sc = packet.list.passes[0].scissor;
    Test_Check(sc.x == 1000 && sc.y == 500 && sc.width == 337 && sc.height == 277, "the scissor stays on the surface");
    R_FramePacketFree(&packet);
}

/* One second of presents at each rate over one recorded world, each with its own late latch. */
static void test_present_rates(void) {
    const MoTechRendererApi *api = R_RendererApi();
    R_Pass world;
    R_PassInit(&world);
    world.clear_flags = R_CLEAR_ALL;
    Test_Check(R_FrameBegin(419, 1999) == MOTECH_OK && R_FramePass(&world) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK,
               "a world frame presents");
    static const unsigned rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const uint32_t before = frames;
        for (unsigned i = 0; i < rates[r]; ++i) {
            Test_Check(R_FrameReplay(419, 1999) == MOTECH_OK &&
                           R_FrameLatch(0, (double)i / rates[r], 0.0) == MOTECH_OK &&
                           api->end_frame(api->self) == MOTECH_OK,
                       "a present");
        }
        Test_Check(frames - before == rates[r] && drawn_w == 419 && drawn_h == 1999, "one picture for each present");
    }
    Test_Check(R_FrameReplay(1999, 419) == MOTECH_ERR_INVALID && R_FrameReplay(0, 0) == MOTECH_ERR_INVALID,
               "a replay keeps the size of its frame");

    uint8_t pixel[4];
    uint32_t w = 0, h = 0;
    Test_Check(api->readback_rgba(api->self, nullptr, SIZE_MAX, &w, &h) == MOTECH_ERR_FULL && w == 419 && h == 1999,
               "a size query");
    Test_Check(api->readback_rgba(api->self, pixel, 0, nullptr, nullptr) == MOTECH_ERR_FULL &&
                   api->readback_rgba(api->self, pixel, sizeof pixel, &w, &h) == MOTECH_ERR_FULL,
               "a short buffer");
    R_PluginShutdown();
    Test_Check(!R_FrameReplayable() && api->readback_rgba(api->self, nullptr, 0, &w, &h) == MOTECH_ERR_INVALID,
               "a shutdown forgets the picture");
}

static int present_with(MoTechEngine *engine, const char *name, const char *value) {
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), name, value) == MOTECH_OK, "a setting is set");
    const MoTechRendererApi *api = R_RendererApi();
    static const R_Vertex corners[3] = {{.position = {0.0f, 0.0f, 0.0f}},
                                        {.position = {1.0f, 0.0f, 0.0f}},
                                        {.position = {0.0f, 1.0f, 0.0f}}};
    static const uint32_t order[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batch = {.index_count = 3};
    R_Pass world;
    R_PassInit(&world);
    world.has_mesh = true;
    world.mesh = (R_Mesh){.vertices = corners,
                          .vertex_count = 3,
                          .indices = order,
                          .index_count = 3,
                          .materials = &material,
                          .material_count = 1,
                          .batches = &batch,
                          .batch_count = 1};
    Test_Check(R_FrameBegin(1337, 777) == MOTECH_OK && R_FramePass(&world) == MOTECH_OK,
               "a settings frame begins with its world");
    return api->end_frame(api->self);
}

/* The first and last value of every picture setting, on a registry that holds any text. */
static void test_setting_limits(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "an engine");
    Sys_EngineBind(engine);
    static const char *const names[] = {"r_renderLines", "r_aaMethod", "r_msaa", "r_renderScaleSmooth"};
    static const char *const defaults[] = {"0", "0", "0", "0"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_register(motech_engine_cvars(engine), names[i], defaults[i], 0) != nullptr, "a cvar");
    Test_Check(R_PluginBind(&platform, false) == MOTECH_OK, "the platform binds");

    Test_Check(present_with(engine, "r_renderLines", "120") == MOTECH_OK && drawn_h == 120 && drawn_w == 206,
               "the fewest lines");
    Test_Check(present_with(engine, "r_renderLines", "4320") == MOTECH_OK && drawn_h == 4320 && drawn_w == 7434,
               "the most lines");
    Test_Check(size_w == 1337 && size_h == 777, "the frame size is given back");
    static const struct {
        const char *name, *value;
    } bad[] = {{"r_renderLines", "1"},   {"r_renderLines", "121x"}, {"r_renderLines", " 240"},
               {"r_renderLines", "+240"}, {"r_renderLines", "00240"}, {"r_aaMethod", "MSAA"},
               {"r_aaMethod", "ssaa "},   {"r_msaa", "1"},          {"r_msaa", "6"},
               {"r_msaa", "9"},           {"r_msaa", "-2"},         {"r_renderScaleSmooth", "-1"}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        const uint32_t before = frames;
        Test_Check(present_with(engine, bad[i].name, bad[i].value) == MOTECH_ERR_INVALID && frames == before,
                   "a value outside its setting draws nothing");
        for (size_t n = 0; n < sizeof names / sizeof names[0]; ++n)
            Test_Check(motech_cvar_set(motech_engine_cvars(engine), names[n], defaults[n]) == MOTECH_OK, "a default");
    }
    static const char *const levels[] = {"0", "2", "4", "8"};
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i)
        Test_Check(present_with(engine, "r_msaa", levels[i]) == MOTECH_OK && drawn_w == 1337, "an msaa level");
    Test_Check(present_with(engine, "r_aaMethod", "ssaa") == MOTECH_OK && samples_set == 1 && drawn_w == 3782 &&
                   drawn_h == 2198,
               "the highest supersampling level");
    Test_Check(present_with(engine, "r_msaa", "0") == MOTECH_OK && drawn_w == 1337 && drawn_h == 777,
               "supersampling with the level off keeps the size");
    R_PluginShutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
}

int main(void) {
    test_viewport_cover();
    test_pass_target();
    test_bind_and_sizes();
    test_calls_outside_and_bad_values();
    test_present_rates();
    test_setting_limits();
    return 0;
}
