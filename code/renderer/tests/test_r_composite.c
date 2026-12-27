/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Under a fixed render resolution the 3D world is drawn at that many lines and the HUD and the menus at the size
 * of the window, on a fake platform.
 */
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <stdlib.h>

/** Passes a drawn list is remembered with. */
enum { SEEN = 16 };

static uint32_t size_w, size_h;
/* What the platform was asked to draw last: the target, the world size, and each pass. */
static uint32_t target_w, target_h, world_w, world_h;
/* What the test reads of a drawn pass. */
typedef struct Seen {
    R_Viewport viewport;
    uint32_t clear_flags;
    bool ui, composite, has_mesh;
    uint32_t combiner, filter; /* of the first draw state, 0 for a pass that names none */
} Seen;
static Seen seen[SEEN];
static size_t seen_count;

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
    target_w = size_w;
    target_h = size_h;
    world_w = commands->world_width;
    world_h = commands->world_height;
    seen_count = commands->pass_count;
    for (size_t i = 0; i < seen_count && i < SEEN; ++i)
        seen[i] = (Seen){.viewport = commands->passes[i].viewport,
                         .clear_flags = (uint32_t)commands->passes[i].clear_flags,
                         .ui = commands->passes[i].ui,
                         .composite = commands->passes[i].composite,
                         .has_mesh = commands->passes[i].has_mesh,
                         .combiner = commands->passes[i].draw_state_count ? commands->passes[i].draw_states[0].combiner_mode : 0,
                         .filter = commands->passes[i].draw_state_count ? commands->passes[i].draw_states[0].sampler.filter : 0};
    return R_Validate(commands);
}

static bool fake_present(void) { return true; }

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = nullptr;
    *width = *height = 0;
    return false;
}

static void fake_free_capture(unsigned char *rgb) { free(rgb); }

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
                                   .set_world_smooth = fake_set_world_smooth,
                                   .set_render_size = fake_set_render_size};

static const uint32_t order[3] = {0, 1, 2};
static const R_Material material = {.texture_index = R_TEXTURE_NONE};
static const R_Batch batch = {.index_count = 3};
/* A triangle over the whole viewport, and one in the left tenth of it. */
static const R_Vertex whole[3] = {{.position = {-1.0f, -1.0f, 0.0f}},
                                  {.position = {3.0f, -1.0f, 0.0f}},
                                  {.position = {-1.0f, 3.0f, 0.0f}}};
static const R_Vertex corner[3] = {{.position = {-1.0f, -1.0f, 0.0f}},
                                   {.position = {-0.8f, -1.0f, 0.0f}},
                                   {.position = {-1.0f, -0.8f, 0.0f}}};

/* A mesh pass in a viewport of the frame. */
static R_Pass mesh_pass(const R_Vertex *vertices, float x, float width, float height, bool ui) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.ui = ui;
    pass.viewport = (R_Viewport){x, 0.0f, width, height, 0.0f, 1.0f, true};
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = vertices,
                         .vertex_count = 3,
                         .indices = order,
                         .index_count = 3,
                         .materials = &material,
                         .material_count = 1,
                         .batches = &batch,
                         .batch_count = 1};
    return pass;
}

static void menu_quad(float width, float height) {
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad full = {{0, 0, width, height}, {0, 0, 0, 0}, nullptr, {9, 9, 9, 255}};
    Test_Check(api->draw_quad(api->self, &full) == MOTECH_OK, "a menu quad");
}

/* One world, one menu quad over it. */
static void match_frame(uint32_t width, uint32_t height) {
    const MoTechRendererApi *api = R_RendererApi();
    const R_Pass world = mesh_pass(whole, 0.0f, (float)width, (float)height, false);
    Test_Check(R_FrameBegin(width, height) == MOTECH_OK && R_FramePass(&world) == MOTECH_OK, "a match frame begins");
    menu_quad((float)width, (float)height);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "a match frame presents");
}

/* The drawn list: the world pass scaled to the world size, the composite quad, then the menu at the window's size. */
static void shows(uint32_t width, uint32_t height, uint32_t lines_w, uint32_t lines_h) {
    Test_Check(target_w == width && target_h == height, "the UI target has the window's size");
    Test_Check(world_w == lines_w && world_h == lines_h, "the world target has the render resolution");
    Test_Check(seen_count == 3 && !seen[0].composite && seen[1].composite && seen[2].ui,
               "world, composite, menu");
    Test_Check(fabsf(seen[0].viewport.width - (float)lines_w) < 0.01f &&
                   fabsf(seen[0].viewport.height - (float)lines_h) < 0.01f,
               "the world is drawn in the world target");
    Test_Check(!seen[2].viewport.enabled ||
                   (fabsf(seen[2].viewport.width - (float)width) < 0.01f &&
                    fabsf(seen[2].viewport.height - (float)height) < 0.01f),
               "the menu is drawn at the window's size");
    uint32_t read_w = 0, read_h = 0;
    Test_Check(R_RendererApi()->readback_rgba(nullptr, nullptr, 0, &read_w, &read_h) == MOTECH_ERR_FULL &&
                   read_w == width && read_h == height,
               "a capture has the window's size");
}

static void lines_and_window_change_live(MoTechCvarRegistry *cvars) {
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "240") == MOTECH_OK, "240 lines");
    match_frame(1920, 1080);
    shows(1920, 1080, 427, 240);
    Test_Check(R_FrameReplay(1920, 1080) == MOTECH_OK, "a replay begins");
    menu_quad(1920.0f, 1080.0f);
    Test_Check(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "a replay presents");
    shows(1920, 1080, 427, 240);
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "480") == MOTECH_OK, "480 lines");
    match_frame(1920, 1080);
    shows(1920, 1080, 853, 480);
    match_frame(1280, 1024);
    shows(1280, 1024, 600, 480);
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "0") == MOTECH_OK, "the window's lines");
    match_frame(1280, 1024);
    Test_Check(world_w == 0 && target_w == 1280 && target_h == 1024, "one target at the window's lines");
}

/* Edge smoothing draws the world into a target of its own at any lines, and only the composite smooths. */
static void edges_smooth_on_the_way_over(MoTechCvarRegistry *cvars) {
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "0") == MOTECH_OK, "the window's lines");
    match_frame(1280, 720);
    Test_Check(world_w == 0, "no smoothing needs no world target");
    Test_Check(motech_cvar_set(cvars, "r_aaMethod", "fxaa") == MOTECH_OK, "edge smoothing");
    match_frame(1280, 720);
    shows(1280, 720, 1280, 720);
    Test_Check(seen[1].combiner == R_COMBINER_FXAA &&
                   seen[1].filter == R_FILTER_LINEAR,
               "the composite smooths and reads between the pixels");
    Test_Check(R_FrameReplay(1280, 720) == MOTECH_OK, "a replay begins");
    menu_quad(1280.0f, 720.0f);
    Test_Check(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "a replay presents");
    shows(1280, 720, 1280, 720);
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "240") == MOTECH_OK, "240 lines");
    match_frame(1280, 720);
    shows(1280, 720, 427, 240);
    Test_Check(seen[1].combiner == R_COMBINER_FXAA, "fixed lines smooth too");
    Test_Check(motech_cvar_set(cvars, "r_aaMethod", "0") == MOTECH_OK, "smoothing off");
    match_frame(1280, 720);
    Test_Check(seen[1].combiner == R_COMBINER_MODULATE, "off, the composite only copies");
}

static void a_menu_alone_has_no_world_target(MoTechCvarRegistry *cvars) {
    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "240") == MOTECH_OK, "240 lines");
    Test_Check(R_FrameBegin(1920, 1080) == MOTECH_OK, "a menu frame begins");
    menu_quad(1920.0f, 1080.0f);
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "a menu frame presents");
    Test_Check(world_w == 0 && target_w == 1920 && target_h == 1080 && seen_count == 1, "the menu fills the window");
}

/* Split screen: a background fill lies under its view's world and stays with it, a HUD corner over a view does not, and
 * a depth clear counts for both. */
static void hud_keeps_its_place(void) {
    const MoTechRendererApi *api = R_RendererApi();
    const R_Pass fill = mesh_pass(whole, 960.0f, 960.0f, 1080.0f, true);
    const R_Pass left = mesh_pass(whole, 0.0f, 960.0f, 1080.0f, false);
    const R_Pass hud = mesh_pass(corner, 0.0f, 960.0f, 1080.0f, true);
    const R_Pass right = mesh_pass(whole, 960.0f, 960.0f, 1080.0f, false);
    R_Pass clear;
    R_PassInit(&clear);
    clear.ui = true;
    clear.clear_flags = R_CLEAR_DEPTH;
    Test_Check(R_FrameBegin(1920, 1080) == MOTECH_OK && R_FramePass(&left) == MOTECH_OK &&
                   R_FramePass(&hud) == MOTECH_OK && R_FramePass(&clear) == MOTECH_OK &&
                   R_FramePass(&fill) == MOTECH_OK && R_FramePass(&right) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK,
               "a split frame presents");
    Test_Check(seen_count == 7, "four world passes, the composite and two UI passes");
    Test_Check(!seen[0].ui && seen[1].clear_flags == R_CLEAR_DEPTH && !seen[1].has_mesh && seen[2].ui &&
                   !seen[3].ui,
               "the world keeps the fill under the right view");
    Test_Check(seen[4].composite && seen[5].ui && seen[5].has_mesh && seen[6].clear_flags == R_CLEAR_DEPTH &&
                   !seen[6].has_mesh,
               "the left view's HUD is drawn over the composite");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "an engine");
    Sys_EngineBind(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    static const char *const names[] = {"r_renderLines", "r_aaMethod", "r_msaa", "r_renderScaleSmooth"};
    static const char *const defaults[] = {"0", "0", "0", "0"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_register(cvars, names[i], defaults[i], 0) != nullptr, "a cvar");
    Test_Check(R_PluginBind(&platform, false) == MOTECH_OK, "the platform binds");

    lines_and_window_change_live(cvars);
    edges_smooth_on_the_way_over(cvars);
    a_menu_alone_has_no_world_target(cvars);
    hud_keeps_its_place();

    R_PluginShutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
