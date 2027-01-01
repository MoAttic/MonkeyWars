/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module r_smp 0 against r_smp 1 on a real GPU device, with no cartridge. The scenes are shaped like the three kinds of
 * picture the game draws: a menu of quads, panels and new textures, an attract demo of one moving view, and a match of four
 * split views with a HUD each. Each frame depends on its number alone, so a picture has one right digest at any setting.
 *
 *   test_smp_parity parity  draws every frame at r_smp 0, then at r_smp 1, then with four frames ahead of the present
 *   test_smp_parity switch  turns r_smp on or off before each frame, among resizes, sample counts, worker jobs that register
 *                           textures and new GPU devices, and compares each picture with the one of r_smp 0
 *   test_smp_parity shown   captures what the MoTech device shows in windows of three shapes, at r_smp 0 and 1 and with the
 *                           CRT and OLED Care filters, and finds every pixel of the drawn picture in it with black bars around
 */
#include "motech/gpu.h"
#include "motech/render.h"
#include "motech/status.h"
#include "motech_crt.h"
#include "renderer/r_draw.h"
#include "renderer/r_host.h"
#include "renderer/r_plugin.h"
#include "renderer/r_smp.h"
#include "sys/sys_gpu.h"
#include "sys/sys_jobs.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"
#include "sys/sys_video_policy.h"
#include "test_check.h"
#include <SDL3/SDL_thread.h>
#include <math.h>
#include <string.h>

enum {
    SCENES = 3,
    FRAMES = 32,
    VIEWS = 4,
    BOXES = 10,
    BODY = 1, /* the shadow caster's id */
    BOX_CORNERS = 24,
    BOX_INDICES = 36,
    VIEW_VERTICES = (BOXES + 1) * BOX_CORNERS,
    VIEW_INDICES = (BOXES + 1) * BOX_INDICES,
    TEXTURES = 3,
    TEXTURE_SIDE = 16,
    PICTURE_MOST = 420 * 300 * 4,
    AHEAD = 4,
    SWITCH_ROUNDS = 5,
    DEVICE_EVERY = 97, /* a new device every so many frames, on either side of a switch */
    WORKERS = 4,
    ATLAS_SIDE = 256,
};

typedef enum { MENU, DEMO, SPLIT } Scene;
static const char *const scene_names[SCENES] = {"menu", "attract demo", "four split views"};

/** The arrays of one view, which the next frame writes over at once. */
typedef struct {
    R_Vertex vertices[VIEW_VERTICES];
    float normals[VIEW_VERTICES][3];
    uint32_t indices[VIEW_INDICES];
    R_Batch batches[BOXES + 1];
    size_t vertex_count, index_count, batch_count;
} View;

static View views[VIEWS][2]; /* the world of a view and the body that casts a shadow in it */
static R_Material materials[TEXTURES];
static R_DrawState states[TEXTURES];
static uint8_t texels[TEXTURES][TEXTURE_SIDE * TEXTURE_SIDE * 4];
static uint64_t expected[SCENES][FRAMES];
static uint8_t picture[PICTURE_MOST];

/** Digests bytes and a size by FNV-1a. */
static uint64_t digest(const uint8_t *bytes, size_t count, uint32_t width, uint32_t height) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325) ^ ((uint64_t)width << 32u | height);
    for (size_t i = 0; i < count; ++i)
        hash = (hash ^ bytes[i]) * UINT64_C(0x100000001b3);
    return hash;
}

static void paint(uint8_t *out, unsigned seed) {
    for (unsigned y = 0; y < TEXTURE_SIDE; ++y)
        for (unsigned x = 0; x < TEXTURE_SIDE; ++x, out += 4) {
            out[0] = (uint8_t)(x * 16u + seed * 37u);
            out[1] = (uint8_t)(y * 16u + seed * 91u);
            out[2] = (uint8_t)(((x ^ y) & 4u) ? 230u : 40u + seed);
            out[3] = 255;
        }
}

/** Registers the textures of the scenes and makes a material of each. The last one is glass. */
static void make_materials(void) {
    for (unsigned t = 0; t < TEXTURES; ++t) {
        paint(texels[t], t);
        const R_TextureHandle handle = R_RegisterTexture(TEXTURE_SIDE, TEXTURE_SIDE, texels[t]);
        Test_Check(handle != R_TEXTURE_NONE, "a texture registers");
        materials[t] = (R_Material){.texture_index = handle, .filter = t ? R_FILTER_LINEAR : R_FILTER_NEAREST};
        materials[t].alpha_mode = t == TEXTURES - 1 ? R_ALPHA_BLEND : R_ALPHA_OPAQUE;
        states[t] = R_DrawStateFromMaterial(&materials[t]);
    }
}

/** Adds one box to a view, turned by the camera of the view. */
static void add_box(View *view, const float at[3], const float half[3], float turn, uint32_t material) {
    static const int sides[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 2, 0}, {1, 0, 2}, {2, 0, 1}, {2, 1, 0}};
    const uint32_t first = (uint32_t)view->vertex_count;
    const uint32_t first_index = (uint32_t)view->index_count;
    const float c = cosf(turn), s = sinf(turn);
    for (int side = 0; side < 6; ++side) {
        const int axis = sides[side][0], u = sides[side][1], v = sides[side][2];
        for (int corner = 0; corner < 4; ++corner) {
            const float across = corner == 1 || corner == 2 ? 1.0f : -1.0f, along = corner >= 2 ? 1.0f : -1.0f;
            float local[3], normal[3] = {0, 0, 0};
            local[axis] = side % 2 ? -half[axis] : half[axis];
            local[u] = across * half[u];
            local[v] = along * half[v];
            normal[axis] = side % 2 ? -1.0f : 1.0f;
            const float x = at[0] + local[0], z = at[2] + local[2];
            R_Vertex *out = &view->vertices[view->vertex_count];
            *out = (R_Vertex){.position = {x * c - z * s, at[1] + local[1], x * s + z * c - 9.0f},
                              .color = {0.9f, 0.8f, 0.7f, material == TEXTURES - 1 ? 0.5f : 1.0f},
                              .uv = {across * 0.5f + 0.5f, along * 0.5f + 0.5f}};
            float *n = view->normals[view->vertex_count++];
            n[0] = normal[0] * c - normal[2] * s;
            n[1] = normal[1];
            n[2] = normal[0] * s + normal[2] * c;
        }
        const uint32_t base = first + (uint32_t)side * 4u;
        const uint32_t order[6] = {base, base + 1, base + 2, base, base + 2, base + 3};
        memcpy(view->indices + view->index_count, order, sizeof order);
        view->index_count += 6;
    }
    view->batches[view->batch_count++] = (R_Batch){.first_index = first_index,
                                                   .index_count = BOX_INDICES,
                                                   .material_index = material,
                                                   .draw_state_index = material};
}

static R_Mesh mesh_of(const View *view, const R_Texture *table, size_t table_count) {
    return (R_Mesh){.vertices = view->vertices,
                    .vertex_count = view->vertex_count,
                    .indices = view->indices,
                    .index_count = view->index_count,
                    .textures = table,
                    .texture_count = table_count,
                    .materials = materials,
                    .material_count = TEXTURES,
                    .batches = view->batches,
                    .batch_count = view->batch_count,
                    .normals = view->normals};
}

/** One sun with the shadow of the body of a view, and one lamp that circles. */
typedef struct {
    MoTechLightRow rows[2];
    MoTechShadowTile tile;
    R_LightSet set;
} Lights;

static void make_lights(Lights *lights, unsigned n) {
    const float turn = (float)n * 0.2f;
    *lights = (Lights){0};
    lights->rows[0] = (MoTechLightRow){.radiance = {0.4f, 0.4f, 0.3f},
                                       .direction = {0.0f, -1.0f, 0.0f},
                                       .outer_cosine = -2.0f,
                                       .inner_cosine = -1.0f,
                                       .tile_count = 1.0f};
    lights->rows[1] = (MoTechLightRow){.position = {3.0f * cosf(turn), 1.0f, 3.0f * sinf(turn) - 9.0f},
                                       .inverse_range = 0.1f,
                                       .radiance = {0.2f, 0.3f, 0.9f},
                                       .outer_cosine = -2.0f,
                                       .inner_cosine = -1.0f,
                                       .first_tile = 1.0f};
    MoTechShadowTile *tile = &lights->tile;
    /* Straight down onto the floor: x to x, z to y, and height to depth. */
    tile->world_to_clip[0] = 0.08f;
    tile->world_to_clip[6] = -0.05f;
    tile->world_to_clip[9] = 0.08f;
    tile->world_to_clip[13] = 0.72f;
    tile->world_to_clip[14] = 0.5f;
    tile->world_to_clip[15] = 1.0f;
    tile->scale = tile->strength = 1.0f;
    tile->depth_bias = 0.004f;
    tile->normal_offset = 0.02f;
    tile->far_plane = 20.0f;
    tile->caster = (float)BODY;
    tile->softness = 1.0f;
    tile->throw_length = 20.0f;
    lights->set = (R_LightSet){.lights = lights->rows,
                               .light_count = 2,
                               .world_light_count = 2,
                               .tiles = &lights->tile,
                               .tile_count = 1,
                               .atlas_side = ATLAS_SIDE,
                               .shadow_quality = 1};
}

typedef bool (*TakePass)(void *user, const R_Pass *pass);

/** What a frame of the world is made of. */
typedef struct {
    unsigned view_count, number;
    uint32_t width, height;
    const R_Texture *table;
    size_t table_count;
    const Lights *lights;
} World;

/** Builds the world passes of a frame with as many views as the scene has and gives each to take. */
static bool world_passes(const World *frame, TakePass take, void *user) {
    const unsigned n = frame->number, view_count = frame->view_count, columns = view_count > 1 ? 2 : 1;
    const uint32_t across = frame->width / columns, down = frame->height / columns;
    const float w = (float)across, h = (float)down;
    bool ok = true;
    for (unsigned v = 0; ok && v < view_count; ++v) {
        View *world = &views[v][0], *body = &views[v][1];
        world->vertex_count = world->index_count = world->batch_count = 0;
        body->vertex_count = body->index_count = body->batch_count = 0;
        const float turn = (float)n * 0.07f + (float)v * 1.3f;
        add_box(world, (const float[3]){0, -2.5f, 0}, (const float[3]){12, 0.5f, 12}, turn, 0);
        for (int b = 0; b < BOXES; ++b) {
            const float angle = (float)b * 0.63f + (float)n * 0.02f, out = 2.5f + (float)(b % 3);
            const float at[3] = {out * cosf(angle), sinf((float)(n + (unsigned)b) * 0.3f), out * sinf(angle)};
            add_box(world, at, (const float[3]){0.4f, 0.6f, 0.4f}, turn, (uint32_t)b % TEXTURES);
        }
        add_box(body, (const float[3]){0, sinf((float)n * 0.2f), 0}, (const float[3]){0.8f, 1.2f, 0.5f}, turn, 1);
        R_Pass pass;
        R_PassInit(&pass);
        const uint32_t left = v % columns * across, top = v / columns * down;
        pass.viewport = (R_Viewport){(float)left, (float)top, w, h, 0.0f, 1.0f, true};
        pass.scissor = (R_Scissor){(int32_t)left, (int32_t)top, across, down, true};
        const float f = 1.4f, near_at = 0.5f, far_at = 60.0f;
        memset(&pass.projection, 0, sizeof pass.projection);
        pass.projection.matrix[0] = f * h / w;
        pass.projection.matrix[5] = f;
        pass.projection.matrix[10] = far_at / (near_at - far_at);
        pass.projection.matrix[11] = -1.0f;
        pass.projection.matrix[14] = near_at * far_at / (near_at - far_at);
        pass.fog = (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0.1f, 0.1f, 0.2f, 1},
                                .near_plane = 0.96f, .far_plane = 1.0f};
        pass.draw_states = states;
        pass.draw_state_count = TEXTURES;
        pass.has_mesh = true;
        pass.lit = Sys_DynamicLightsSupported();
        pass.lights = pass.lit ? &frame->lights->set : nullptr;
        pass.clear_flags = v ? R_CLEAR_NONE : R_CLEAR_ALL;
        pass.clear_color[2] = 0.2f;
        pass.clear_color[3] = 1.0f;
        pass.mesh = mesh_of(world, frame->table, frame->table_count);
        ok = take(user, &pass);
        pass.clear_flags = R_CLEAR_NONE;
        pass.shadow_caster = BODY;
        pass.body = true;
        pass.mesh = mesh_of(body, frame->table, frame->table_count);
        ok = ok && take(user, &pass);
    }
    return ok;
}

static bool take_frame(void *user, const R_Pass *pass) {
    (void)user;
    return R_FramePass(pass) == MOTECH_OK;
}

static bool take_list(void *user, const R_Pass *pass) { return R_SubmitPass(user, pass); }

/** The 2D draws of a frame: a page of rows and a picture that is new in each frame for a menu, one HUD a view otherwise. */
static bool overlay(Scene scene, unsigned n, uint32_t width, uint32_t height) {
    const MoTechRendererApi *api = R_RendererApi();
    bool ok = true;
    if (scene != MENU) {
        const int columns = scene == SPLIT ? 2 : 1;
        const int w = (int)width / columns, h = (int)height / columns;
        for (int v = 0; ok && v < columns * columns; ++v) {
            const int left = v % columns * w + 6, top = v / columns * h + 6;
            const MoTechQuad health = {{(float)left, (float)top, 20.0f + (float)n, 6},
                                       {0, 0, 0, 0},
                                       nullptr,
                                       {200, (uint8_t)(40 * v), 30, 200}};
            ok = api->draw_quad(api->self, &health) == MOTECH_OK;
        }
        return ok;
    }
    static uint8_t shown[TEXTURE_SIDE * TEXTURE_SIDE * 4]; /* one address whose pixels change, as a movie or a preview */
    paint(shown, 100u + n);
    const MoTechImage fresh = {TEXTURE_SIDE, TEXTURE_SIDE, shown}, plate = {TEXTURE_SIDE, TEXTURE_SIDE, texels[1]};
    const MoTech9Slice panel = {{10, 10, (float)width - 20.0f, (float)height - 20.0f}, {4, 4, 4, 4}, &plate, {4, 4, 4, 4},
                                {255, 255, 255, 220}};
    ok = api->clear(api->self, (MoTechColor){20, 24, 40, 255}) == MOTECH_OK &&
         api->draw_9slice(api->self, &panel) == MOTECH_OK;
    for (int row = 0; ok && row < 6; ++row) {
        const bool chosen = row == (int)(n / 3u) % 6;
        const MoTechQuad line = {{24, 24.0f + (float)row * 18.0f, (float)width * 0.5f, 14}, {0, 0, 0, 0}, chosen ? &fresh : nullptr,
                                 {(uint8_t)(chosen ? 255 : 90), 120, 200, 160}};
        ok = api->draw_quad(api->self, &line) == MOTECH_OK;
    }
    const MoTechVertex cursor[3] = {{(float)(20 + n), 20, {255, 255, 0, 255}},
                                    {(float)(34 + n), 28, {255, 0, 0, 255}},
                                    {(float)(20 + n), 36, {0, 0, 0, 255}}};
    return ok && api->draw_mesh(api->self, &(MoTechMesh){cursor, 3, nullptr, 0}) == MOTECH_OK;
}

/** The target of a frame and its samples change along the scene, as a player who drags the window or an option would. */
static void lay_target(unsigned n, uint32_t *width, uint32_t *height) {
    static const uint32_t sizes[4][2] = {{320, 240}, {419, 199}, {200, 300}, {320, 240}};
    *width = sizes[n / 8u % 4u][0];
    *height = sizes[n / 8u % 4u][1];
    R_SmpDrain();
    const uint32_t samples = n >= FRAMES / 2 && Sys_MsaaSupported(4) ? 4 : 1;
    Test_Check(Sys_SetRenderSize(*width, *height) && Sys_SetMsaa(samples), "the target of the frame is set");
}

/** Draws one frame through the plugin, presents it and digests what the device drew. */
static uint64_t draw_frame(Scene scene, unsigned n) {
    const MoTechRendererApi *api = R_RendererApi();
    uint32_t width = 0, height = 0;
    lay_target(n, &width, &height);
    Test_Check(R_FrameBegin(width, height) == MOTECH_OK, "the frame begins");
    if (scene != MENU) {
        static Lights lights;
        make_lights(&lights, n);
        World world = {.view_count = scene == SPLIT ? VIEWS : 1,
                       .number = n,
                       .width = width,
                       .height = height,
                       .lights = &lights};
        Test_Check(R_FrameTextures(&world.table, &world.table_count) == MOTECH_OK &&
                       world_passes(&world, take_frame, nullptr),
                   "the world is recorded");
    }
    Test_Check(overlay(scene, n, width, height), "the 2D draws are recorded");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame is drawn and presented");
    uint32_t w = 0, h = 0;
    Test_Check(api->readback_rgba(api->self, picture, sizeof picture, &w, &h) == MOTECH_OK && w == width && h == height,
               "the picture reads back at its size");
    return digest(picture, (size_t)w * h * 4u, w, h);
}

/* The render threads are watched where the engine starts and joins them, through link wraps. */
enum { RENDER_ROOM = 4 };
static const Sys_Thread *render_threads[RENDER_ROOM];

Sys_Thread *real_thread_start(const char *name, Sys_ThreadFn run, void *context) __asm__("__real_Sys_ThreadStart");
int real_thread_join(Sys_Thread *thread) __asm__("__real_Sys_ThreadJoin");
Sys_Thread *wrap_thread_start(const char *name, Sys_ThreadFn run, void *context) __asm__("__wrap_Sys_ThreadStart");
int wrap_thread_join(Sys_Thread *thread) __asm__("__wrap_Sys_ThreadJoin");

Sys_Thread *wrap_thread_start(const char *name, Sys_ThreadFn run, void *context) {
    Sys_Thread *thread = real_thread_start(name, run, context);
    if (thread && !strcmp(name, "render")) {
        size_t slot = 0;
        while (slot < RENDER_ROOM && render_threads[slot])
            ++slot;
        Test_Check(slot < RENDER_ROOM, "the render threads fit the watch");
        render_threads[slot] = thread;
    }
    return thread;
}

int wrap_thread_join(Sys_Thread *thread) {
    for (size_t slot = 0; thread && slot < RENDER_ROOM; ++slot)
        if (render_threads[slot] == thread)
            render_threads[slot] = nullptr;
    return real_thread_join(thread);
}

static void expect_render_threads(unsigned wanted, const char *what) {
    unsigned live = 0;
    for (size_t slot = 0; slot < RENDER_ROOM; ++slot)
        live += render_threads[slot] != nullptr;
    Test_Check(live == wanted, what);
}

static void open_window(bool smp, int width, int height) {
    const Sys_Config config = {.application_id = "rage-smp-parity-test",
                               .window_title = "r_smp parity",
                               .width = width,
                               .height = height,
                               .offscreen = true};
    Test_Check(Sys_Init(&config), "the real platform opens offscreen");
    Test_Check(R_PluginBind(R_HostGetSys(), smp) == MOTECH_OK && R_PluginSmp() == smp, "the plugin binds");
    make_materials();
}

static void open_platform(bool smp) { open_window(smp, 320, 240); }

static void close_platform(void) {
    R_PluginShutdown();
    expect_render_threads(0, "no render thread outlives the plugin");
    Sys_Shutdown();
    R_RegistryClear();
}

/** Draws every scene at r_smp 0 and keeps the digests. A scene whose pictures do not move would prove nothing. */
static void draw_expected(void) {
    for (int s = 0; s < SCENES; ++s) {
        uint64_t all = 0;
        for (unsigned n = 0; n < FRAMES; ++n) {
            expected[s][n] = draw_frame((Scene)s, n);
            all = all * 31u + expected[s][n];
            for (unsigned before = 0; before < n; ++before)
                Test_Check(expected[s][before] != expected[s][n], "each frame of a scene is a picture of its own");
        }
        (void)printf("r_smp 0  %-17s %d frames, digest %016llx\n", scene_names[s], FRAMES, (unsigned long long)all);
    }
}

static void same_picture(uint64_t got, int s, unsigned n, const char *when) {
    if (got == expected[s][n])
        return;
    (void)fprintf(stderr, "%s frame %u %s: digest %016llx, r_smp 0 drew %016llx\n", scene_names[s], n, when,
                  (unsigned long long)got, (unsigned long long)expected[s][n]);
    exit(EXIT_FAILURE);
}

/** Every frame of every scene at r_smp 1, each drawn by the render thread. */
static void compare_threaded(void) {
    char error[128] = "";
    Test_Check(R_PluginSetSmp(true, error, sizeof error) == MOTECH_OK && R_PluginSmp(), "r_smp turns on");
    const R_SmpStats before = R_SmpGetStats();
    for (int s = 0; s < SCENES; ++s) {
        uint64_t all = 0;
        for (unsigned n = 0; n < FRAMES; ++n) {
            const uint64_t got = draw_frame((Scene)s, n);
            same_picture(got, s, n, "at r_smp 1");
            all = all * 31u + got;
        }
        (void)printf("r_smp 1  %-17s %d frames, digest %016llx\n", scene_names[s], FRAMES, (unsigned long long)all);
    }
    const R_SmpStats after = R_SmpGetStats();
    Test_Check(after.drawn - before.drawn == (uint64_t)SCENES * FRAMES && after.failed == before.failed,
               "the render thread drew every one of them");
}

/** Draws AHEAD frames of four views before one present, and reads the last back. */
static uint64_t draw_ahead(const R_HostSys *sys, const R_Mesh *resources, unsigned first) {
    static const float black[4] = {0, 0, 0, 1};
    static R_CommandList list;
    static Lights lights;
    bool ok = true;
    for (unsigned n = first; ok && n < first + AHEAD; ++n) {
        R_BeginKeep(&list, black);
        make_lights(&lights, n);
        const World world = {.view_count = VIEWS,
                             .number = n,
                             .width = 320,
                             .height = 240,
                             .table = resources->textures,
                             .table_count = resources->texture_count,
                             .lights = &lights};
        ok = world_passes(&world, take_list, &list) && sys->render(&list);
    }
    R_Free(&list);
    unsigned char *rgb = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(ok && sys->present() && sys->capture_to_memory(&rgb, &w, &h), "the frames ahead are drawn and read back");
    const uint64_t got = digest(rgb, (size_t)w * h * 3u, w, h);
    sys->free_capture(rgb);
    return got;
}

/** The frame thread builds the next frame over the arrays of the last while the render thread draws it. */
static void compare_ahead(void) {
    uint64_t inline_digest[FRAMES / AHEAD] = {0};
    R_Build build = {0};
    R_CommandList none = {0};
    Test_Check(R_BuildPasses(&none, &build, nullptr, 0, 320, 240, nullptr, R_TEXFILTER_HARDWARE), "the table is built");
    const R_Mesh resources = R_BuildResources(&build);
    Test_Check(Sys_SetRenderSize(320, 240) && Sys_SetMsaa(1), "the target is set");
    for (int smp = 0; smp < 2; ++smp) {
        const R_HostSys *sys = R_SmpSys(R_HostGetSys(), smp != 0);
        Test_Check((sys != R_HostGetSys()) == (smp != 0), "the table is the one r_smp asks for");
        Test_Check(sys->update_resources(&resources, 0), "the textures upload");
        for (unsigned i = 0; i < FRAMES / AHEAD; ++i) {
            const uint64_t got = draw_ahead(sys, &resources, i * AHEAD);
            if (!smp)
                inline_digest[i] = got;
            Test_Check(got == inline_digest[i], "a frame drawn ahead of the present is the frame of r_smp 0");
        }
    }
    (void)R_SmpSys(R_HostGetSys(), false);
    R_BuildRelease(&build);
    expect_render_threads(0, "the render thread ended");
    (void)printf("r_smp 1  %d frames ahead of each present, %d presents equal\n", AHEAD, FRAMES / AHEAD);
}

/** A worker decodes a picture while frames are drawn, as the image cache does. */
static void decode_job(void *context) {
    uint8_t pixels[TEXTURE_SIDE * TEXTURE_SIDE * 4];
    paint(pixels, 1000u + *(const unsigned *)context);
    pixels[3] = 7; /* unlike any picture of the scenes */
    Test_Check(R_RegisterTexture(TEXTURE_SIDE, TEXTURE_SIDE, pixels) != R_TEXTURE_NONE, "a worker registers a texture");
}

/** Closes the GPU device and opens a new one, as a change of the renderer option does. */
static void new_device(unsigned count) {
    char error[256] = "";
    R_SmpDrain();
    const bool swapped = Sys_VideoSwapBackend(count % 2u ? "auto" : SMP_TEST_RENDERER, "auto", error, sizeof error);
    if (R_PluginSmp())
        Sys_VideoUnbindThread();
    R_PluginTexturesDirty();
    if (!swapped)
        (void)fprintf(stderr, "%s\n", error);
    Test_Check(swapped, "a new device opens on the window");
}

static void switch_between_frames(void) {
    Sys_Jobs *jobs = Sys_JobsCreate(WORKERS, 0);
    Test_Check(jobs != nullptr, "the worker pool starts");
    static Sys_JobFence fence;
    static unsigned seeds[WORKERS];
    const R_SmpStats before = R_SmpGetStats();
    unsigned drawn = 0, threaded = 0, switches = 0, devices = 0;
    uint64_t slowest = 0;
    for (int round = 0; round < SWITCH_ROUNDS; ++round)
        for (int s = 0; s < SCENES; ++s)
            for (unsigned n = 0; n < FRAMES; ++n, ++drawn) {
                /* Mostly every frame, and now and then a run of frames between two switches. */
                const bool smp = drawn % 11u < 8u ? drawn % 2u == 0u : drawn % 22u < 11u;
                if (smp != R_PluginSmp()) {
                    char error[128] = "";
                    const uint64_t start = Sys_Nanoseconds();
                    Test_Check(R_PluginSetSmp(smp, error, sizeof error) == MOTECH_OK && R_PluginSmp() == smp,
                               "r_smp switches between two frames");
                    const uint64_t took = Sys_Nanoseconds() - start;
                    slowest = took > slowest ? took : slowest;
                    ++switches;
                }
                expect_render_threads(smp ? 1u : 0u, "there is one render thread at r_smp 1 and none at 0");
                if (drawn % DEVICE_EVERY == DEVICE_EVERY - 1)
                    new_device(devices++);
                for (unsigned job = 0; job < WORKERS; ++job) {
                    seeds[job] = drawn / 8u * WORKERS + job;
                    Sys_JobsSubmitOrRun(jobs, decode_job, &seeds[job], &fence);
                }
                same_picture(draw_frame((Scene)s, n), s, n, smp ? "after a switch to r_smp 1" : "after a switch to r_smp 0");
                Sys_JobsWait(jobs, &fence);
                threaded += smp ? 1u : 0u;
            }
    const R_SmpStats after = R_SmpGetStats();
    Test_Check(after.drawn - before.drawn == threaded && after.failed == before.failed,
               "the render thread drew the frames of r_smp 1 and no other");
    Sys_JobsDestroy(jobs);
    (void)printf("switch   %u switches and %u new devices over %u frames (%u on the render thread), all equal to r_smp 0, "
                 "slowest switch %llu us\n",
                 switches, devices, drawn, threaded, (unsigned long long)(slowest / 1000u));
}

#ifdef SMP_TEST_PRESENTER
/* The table of the MoTech device is watched through a link wrap: each show then also gives the output it made. */
enum { OUTPUT_MOST = 1024 * 768, CHANNEL_STEP = 2 }; /* what a driver may round a channel by */
static struct {
    SDL_ThreadID window_thread;
    MoTechGpuApi table;
    int (*show)(void *self, const MoTechGpuShow *show);
    bool on;
    unsigned shows;
    int32_t width, height;
    uint32_t pixels[OUTPUT_MOST];
    char apart[96]; /* the first pixel that the last comparison found wrong */
} watch;

const MoTechGpuApi *real_presenter(const void *device) __asm__("__real_" SMP_TEST_PRESENTER);
const MoTechGpuApi *wrap_presenter(const void *device) __asm__("__wrap_" SMP_TEST_PRESENTER);

/** Ends a capture, whose status the show returns too. */
static void captured(void *user, int status) {
    (void)user;
    (void)status;
}

static int watched_show(void *self, const MoTechGpuShow *show) {
    Test_Check(SDL_GetCurrentThreadID() == watch.window_thread, "every show runs on the thread of the window");
    ++watch.shows;
    if (!watch.on)
        return watch.show(self, show);
    const MoTechGpuReadback capture = {.rect = {0, 0, watch.width, watch.height},
                                       .pixels = watch.pixels,
                                       .pixel_count = (size_t)watch.width * (size_t)watch.height,
                                       .done = captured};
    MoTechGpuShow shown = *show;
    shown.capture = &capture;
    shown.linear = 0; /* one pixel of the picture for each of the output, so the test can name it */
    return watch.show(self, &shown);
}

const MoTechGpuApi *wrap_presenter(const void *device) {
    watch.table = *real_presenter(device);
    watch.show = watch.table.show;
    watch.table.show = watched_show;
    return &watch.table;
}

/** The pixel of the picture that an unsmoothed show puts at a pixel of the output (picture.glsl of the MoTech device). */
static size_t nearest(int at, uint32_t source, uint32_t shown) {
    return (size_t)(((float)at + 0.5f) * (float)source / (float)shown + 1.0f / 256.0f);
}

/** What the lines of the CRT filter leave of a color in a row of the picture. */
static float line_share(int down, uint32_t height) {
    const double light = motech_crt_row_light((uint32_t)down, motech_crt_rows((int32_t)height, 240), 35);
    return (float)pow(light, 1.0 / 2.2);
}

/** Whether the output holds the drawn picture at its place moved by an offset, times a brightness and with the lines of the CRT
 * filter when that is on, over black. */
static bool output_holds(uint32_t width, uint32_t height, int dx, int dy, float brightness, bool lines) {
    Sys_PresentRect place;
    Test_Check(Sys_PresentFit(width, height, (uint32_t)watch.width, (uint32_t)watch.height, &place), "the picture has a place");
    const int left = (int)place.x + dx, top = (int)place.y + dy;
    for (int y = 0; y < watch.height; ++y)
        for (int x = 0; x < watch.width; ++x) {
            const int across = x - left, down = y - top;
            const uint32_t got = watch.pixels[(size_t)y * (size_t)watch.width + (size_t)x];
            const bool inside = across >= 0 && down >= 0 && across < (int)place.width && down < (int)place.height;
            const size_t row = inside ? nearest(down, height, place.height) : 0u;
            const size_t column = inside ? nearest(across, width, place.width) : 0u;
            const size_t from = (row * width + column) * 4u;
            const float kept = inside && lines ? brightness * line_share(down, place.height) : brightness;
            for (unsigned channel = 0; channel < 3; ++channel) {
                const float wanted = inside ? (float)picture[from + channel] * kept : 0.0f;
                if (fabsf((float)(got >> channel * 8u & 255u) - wanted) <= (float)CHANNEL_STEP)
                    continue;
                Test_Check(snprintf(watch.apart, sizeof watch.apart, "pixel %d,%d is %08x, channel %u should be %.1f", x, y, got,
                                    channel, (double)wanted) > 0,
                           "the text formats");
                return false;
            }
        }
    return true;
}

/** Shows frames of every scene in one window and finds each picture in the output. The OpenGL ES device fills the display,
 * whatever size is asked for. */
static void show_in_window(int asked_width, int asked_height, bool smp) {
    uint32_t window_width = 0, window_height = 0;
    watch.on = false;
    open_window(smp, asked_width, asked_height);
    Test_Check(Sys_VideoSize(&window_width, &window_height) && (size_t)window_width * window_height <= OUTPUT_MOST,
               "the window fits the test");
    const int width = (int)window_width, height = (int)window_height;
    watch.width = width;
    watch.height = height;
    watch.on = true;
    unsigned frames = 0;
    for (int s = 0; s < SCENES; ++s)
        for (unsigned n = 0; n < FRAMES; n += 4, ++frames) {
            const unsigned before = watch.shows;
            uint32_t w = 0, h = 0;
            (void)draw_frame((Scene)s, n);
            Test_Check(Sys_RenderTargetSize(&w, &h) && watch.shows == before + 1, "a frame is shown once");
            if (!output_holds(w, h, 0, 0, 1.0f, false))
                (void)fprintf(stderr, "%s frame %u, %ux%u in %dx%d: %s\n", scene_names[s], n, w, h, width, height, watch.apart);
            Test_Check(output_holds(w, h, 0, 0, 1.0f, false), "the window holds the drawn picture between black bars");
        }
    /* OLED Care moves the picture along the edge of a square of two pixels and dims it. CRT lays its lines over the picture. */
    uint32_t w = 0, h = 0;
    for (unsigned filters = 1; filters < 4; ++filters) {
        const bool crt = filters & 1u, care = filters & 2u;
        Sys_SetCrt(crt);
        Test_Check(Sys_SetOledCare(care ? SYS_OLED_CARE_GENTLE : SYS_OLED_CARE_OFF), "the filters are set");
        (void)draw_frame(SPLIT, 0);
        Test_Check(Sys_RenderTargetSize(&w, &h) && !output_holds(w, h, 0, 0, 1.0f, false), "a filter changes what is shown");
        if (!care) {
            Test_Check(output_holds(w, h, 0, 0, 1.0f, true), "the lines lie over the whole picture");
            continue;
        }
        unsigned places = 0;
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                if (abs(dx) == 2 || abs(dy) == 2)
                    places += output_holds(w, h, dx, dy, 0.95f, crt) ? 1u : 0u;
        Test_Check(places == 1, "the filtered picture stands whole at one place of the orbit");
    }
    Sys_SetCrt(false);
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_OFF), "the filters turn off");
    (void)draw_frame(SPLIT, 0);
    Test_Check(output_holds(w, h, 0, 0, 1.0f, false), "and the picture is back");
    watch.on = false;
    close_platform();
    (void)printf("shown    %dx%d at r_smp %d, %u frames and the filters\n", width, height, smp, frames);
}

static void show_everywhere(void) {
    watch.window_thread = SDL_GetCurrentThreadID();
    static const int windows[][2] = {{320, 240}, {400, 225}, {225, 300}};
    for (size_t i = 0; i < sizeof windows / sizeof windows[0]; ++i)
        for (int smp = 0; smp < 2; ++smp)
            show_in_window(windows[i][0], windows[i][1], smp != 0);
}
#endif

int main(int argc, char **argv) {
#ifdef SMP_TEST_PRESENTER
    if (argc == 2 && !strcmp(argv[1], "shown")) {
        show_everywhere();
        (void)puts("the shown pictures passed");
        return EXIT_SUCCESS;
    }
    watch.window_thread = SDL_GetCurrentThreadID();
#endif
    const bool parity = argc == 2 && !strcmp(argv[1], "parity");
    if (!parity && (argc != 2 || strcmp(argv[1], "switch") != 0)) {
        (void)fprintf(stderr, "usage: test_smp_parity parity|switch|shown\n");
        return EXIT_FAILURE;
    }
    open_platform(false);
    Sys_GpuInfo device = {0};
    Test_Check(Sys_GpuBackend()->info(&device), "the device describes itself");
    (void)printf("device   %s, %s\n", device.renderer, device.adapter);
    draw_expected();
    if (parity) {
        compare_threaded();
        close_platform();
        /* A start with r_smp 1 has the render thread before the first frame. */
        open_platform(true);
        same_picture(draw_frame(SPLIT, 0), SPLIT, 0, "at a start with r_smp 1");
        R_PluginShutdown();
        compare_ahead();
        Sys_Shutdown();
        R_RegistryClear();
    } else {
        switch_between_frames();
        close_platform();
    }
    (void)puts("r_smp parity passed");
    return EXIT_SUCCESS;
}
