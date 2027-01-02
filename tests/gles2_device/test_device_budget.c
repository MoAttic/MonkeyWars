/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a frame may cost on the OpenGL ES 3.0 device, which Android runs. It draws a lit room with a body that casts a
 * shadow, a fence that drops pixels and a bar of the HUD, and counts the driver calls. A frame in play makes no program, uploads
 * no texture, reads nothing back, draws each batch once and the body once more for its shadow, and drops its depth. The GPU time of
 * each pass reaches the profiler by its name. The numbers
 * do not depend on the speed of the machine.
 *
 * The device is compiled into this program with the profiler marks on, whatever the build, and this unit sends the marks to the
 * frame meter of MoTech, which holds each frame to the budget.
 */
#include "motech/frame_budget.h"
#include "motech/profiler.h"
#include "motech/shadow.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "sys/sys_gpu_reach.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <GLES3/gl3.h>
#include <SDL3/SDL_video.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { WIDTH = 320, HEIGHT = 240, FRAMES = 4, IMAGE = 8, ATLAS = 2048, TILE = 256 };
enum { FLOOR, BODY, FENCE, BAR, PASSES };
enum { FAR_LAMPS = 60 };
/* Each batch once, the body once for its shadow, and the engine's show where its marks are on. */
enum { FRAME_DRAWS = PASSES + 1 + TEST_SHOW_DRAWS };

static MoTechFrameMeter *meter;
static unsigned dropped; /* framebuffers whose depth was dropped */

void motech_profile_count(uint32_t counter, uint64_t amount) {
    const MoTechProfilerApi *api = motech_frame_meter_api(meter);
    api->count(api->self, counter, amount);
}
void motech_profile_frame_end(void) {
    const MoTechProfilerApi *api = motech_frame_meter_api(meter);
    api->frame_end(api->self);
}
void motech_profile_zone_begin(const MoTechProfileSite *site) { (void)site; }
void motech_profile_zone_end(const MoTechProfileSite *site) { (void)site; }
void motech_profile_arena(const MoTechProfileSite *site, uint64_t used, uint64_t capacity) {
    (void)site;
    (void)used;
    (void)capacity;
}
void motech_profile_gpu_time(uint64_t ns) { (void)ns; }
void motech_profile_stack(const void *stack) { (void)stack; }
uint64_t motech_profile_compile_begin(const MoTechProfileSite *site) {
    (void)site;
    return 0;
}
void motech_profile_compile_end(const MoTechProfileSite *site, uint64_t began_ns, uint32_t bits) {
    (void)site;
    (void)began_ns;
    (void)bits;
}
void motech_profile_send(const void *key) { (void)key; }
void motech_profile_take(const MoTechProfileSite *site, const void *key) {
    (void)site;
    (void)key;
}
uint64_t motech_profile_now(void) { return Sys_Nanoseconds(); }
uint32_t motech_profile_gpu_breaks(bool broke) {
    static uint32_t breaks;
    breaks += broke;
    return breaks;
}

/** The passes that the GPU of the test is timed in, and how often each came. */
static struct {
    const char *name;
    unsigned times;
} gpu_passes[] = {{"Shadow Atlas Draw", 0}, {"Scene Depth Draw", 0}, {"World Draw", 0}, {"Picture Draw", 0}, {"MSAA Resolve", 0},
                  {"Picture Show", 0}};
enum { GPU_PASSES = sizeof gpu_passes / sizeof *gpu_passes };

void motech_profile_gpu_pass(const MoTechProfileSite *site, uint64_t start_ns, uint64_t ns) {
    size_t at = 0;
    while (at < GPU_PASSES && strcmp(gpu_passes[at].name, site->name) != 0)
        ++at;
    Test_Check(at < GPU_PASSES, "a pass of the GPU has a known name");
    const uint64_t now = Sys_Nanoseconds();
    const bool can_be = start_ns <= now && ns < 60000000000u;
    if (!can_be)
        (void)fprintf(stderr, "%s: start %llu, now %llu, took %llu ns\n", site->name, (unsigned long long)start_ns,
                      (unsigned long long)now, (unsigned long long)ns);
    Test_Check(can_be, "a pass has a time that can be");
    ++gpu_passes[at].times;
}

/** Each pass of the frames of this test was timed. The times come late, so the device is closed first. */
static void timed_passes(void) {
    for (size_t at = 0; at < GPU_PASSES; ++at) {
        (void)printf("gpu pass %s: %u\n", gpu_passes[at].name, gpu_passes[at].times);
        /* The mark of the show is in the engine, whose marks are on in a profile build alone. */
        const bool marked = strcmp(gpu_passes[at].name, "Picture Show") != 0 || TEST_SHOW_DRAWS;
        Test_Check((gpu_passes[at].times > 0) == marked, "a pass of the GPU is timed");
    }
}

static uint64_t cpu_ns(void) { return (uint64_t)clock() * (1000000000u / CLOCKS_PER_SEC); }

/** A meter with the budget of a frame of the room. Its times have no limit, since the GPU of a test machine is often software. */
static void make_meter(uint32_t samples) {
    MoTechFrameMeterConfig config = {.table = MOTECH_TABLE_HEADER(MoTechFrameMeterConfig),
                                     .budget = motech_frame_budget_unlimited(),
                                     .wall_ns = Sys_Nanoseconds,
                                     .cpu_ns = cpu_ns};
    config.budget.of[MOTECH_PROFILE_PIPELINE_CREATES] = 0;
    config.budget.of[MOTECH_PROFILE_READBACKS] = 0;
    config.budget.of[MOTECH_PROFILE_TEXTURE_BYTES] = 0;
    config.budget.of[MOTECH_PROFILE_DRAWS] = FRAME_DRAWS;
    config.budget.of[MOTECH_PROFILE_PASSES] = PASSES + 1; /* those of the list and the shadow pass */
    config.budget.of[MOTECH_PROFILE_TARGET_BINDS] = 2;    /* the shadow atlas and the picture */
    config.budget.of[MOTECH_PROFILE_COPIES] = samples > 1 ? 1 : 0;
    config.budget.of[MOTECH_PROFILE_PIPELINE_CHANGES] = 4; /* the lit, the combiner, the fence and the flat program */
    motech_frame_meter_destroy(meter);
    meter = nullptr;
    Test_Check(motech_frame_meter_create(&config, &meter) == MOTECH_OK, "the frame meter is made");
}

/** Every frame so far was in the budget, and each drew all there is. */
static void in_budget(void) {
    MoTechFrameReport report;
    char line[512];
    const int status = motech_frame_meter_result(meter, &report);
    Test_Check(motech_frame_report_text(&report, line, sizeof line) == MOTECH_OK, "the report fits a line");
    (void)printf("%s\n", line);
    Test_Check(status == MOTECH_OK, line);
    Test_Check(report.peak.of[MOTECH_PROFILE_DRAWS] == FRAME_DRAWS, "no draw is lost");
    Test_Check(dropped == report.frames, "each picture drops its depth");
}

SDL_FunctionPointer real_find(const char *name) __asm__("__real_SDL_GL_GetProcAddress");
SDL_FunctionPointer wrap_find(const char *name) __asm__("__wrap_SDL_GL_GetProcAddress");

/** Counts the depths that the MoTech device drops, and drops them. */
static void GL_APIENTRY count_invalidate(GLenum target, GLsizei count, const GLenum *attachments) {
    typedef void(GL_APIENTRY * Invalidate)(GLenum, GLsizei, const GLenum *);
    const Invalidate real = (Invalidate)real_find("glInvalidateFramebuffer");
    Test_Check(real != nullptr, "the driver drops a framebuffer");
    for (GLsizei i = 0; i < count; ++i)
        dropped += attachments[i] == GL_DEPTH_ATTACHMENT;
    real(target, count, attachments);
}

/* The build sends every search for a function of the driver here (CMakeLists.txt). */
SDL_FunctionPointer wrap_find(const char *name) {
    return strcmp(name, "glInvalidateFramebuffer") == 0 ? (SDL_FunctionPointer)count_invalidate
                                                        : real_find(name);
}

static GLsizei atlas_rows; /* the height of the shadow atlas that was made last */

/* The build sends the device's glTexImage2D here too. */
void GL_APIENTRY glTexImage2D(GLenum target, GLint level, GLint kept, GLsizei width, GLsizei height, GLint border,
                              GLenum format, GLenum type, const void *pixels) {
    typedef void(GL_APIENTRY * Image)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
    const Image real = (Image)SDL_GL_GetProcAddress("glTexImage2D");
    Test_Check(real != nullptr, "the driver makes an image");
    if (kept == GL_DEPTH_COMPONENT24 && width == ATLAS)
        atlas_rows = height;
    real(target, level, kept, width, height, border, format, type, pixels);
}

static uint8_t texels[IMAGE * IMAGE * 4], bumps[IMAGE * IMAGE * 4];
static const R_Texture images[2] = {{.width = IMAGE, .height = IMAGE, .rgba8 = texels, .serial = 1},
                                    {.width = IMAGE, .height = IMAGE, .rgba8 = bumps, .serial = 2}};
static const R_Material bumpy = {.texture_index = 0, .normal_map = 1, .filter = R_FILTER_NEAREST};
static const R_Material material = {.texture_index = 0, .filter = R_FILTER_NEAREST};
static const uint32_t order[6] = {0, 1, 2, 0, 2, 3};
static const float normals[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
static const R_Batch batch = {.index_count = 6};
static R_Vertex corners[PASSES][4];
static R_DrawState states[PASSES];

static void make_quad(R_Vertex out[4], float left, float bottom, float right, float top, float z) {
    const float x[4] = {left, right, right, left}, y[4] = {top, top, bottom, bottom};
    for (int i = 0; i < 4; ++i)
        out[i] = (R_Vertex){.position = {x[i], y[i], z}, .color = {0.8f, 0.8f, 0.8f, 1},
                            .uv = {i == 1 || i == 2 ? 1.0f : 0.0f, i >= 2 ? 1.0f : 0.0f}};
}

/** A pass with one quad. The scene lies in a box of 200 units and the eye looks along -z. */
static R_Pass quad_pass(int which, const R_LightSet *lights, uint32_t compare) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.clear_flags = which == FLOOR ? R_CLEAR_ALL : R_CLEAR_NONE;
    pass.mesh = (R_Mesh){.vertices = corners[which], .vertex_count = 4, .indices = order, .index_count = 6,
                         .normals = normals, .textures = images, .texture_count = 2, .materials = &material,
                         .material_count = 1, .batches = &batch, .batch_count = 1};
    pass.has_mesh = true;
    states[which] = R_DrawStateFromMaterial(&material);
    states[which].depth_test = states[which].depth_write = which != BAR;
    states[which].alpha_compare = compare;
    if (which == BODY) { /* texel times shade, as a combiner program */
        static const uint32_t inputs[4] = {R_CI_TEXEL, R_CI_ZERO, R_CI_SHADE, R_CI_ZERO};
        states[which].combiner_mode = R_COMBINER_GUEST;
        for (uint32_t slot = 0; slot < 4; ++slot)
            states[which].combine[R_COMBINE_SLOT(0, 0, slot)] = states[which].combine[R_COMBINE_SLOT(0, 1, slot)] = inputs[slot];
    }
    states[which].alpha_cutoff = 0.0f; /* no alpha lies under it, so a compare drops nothing */
    pass.draw_states = &states[which];
    pass.draw_state_count = 1;
    memset(pass.model, 0, sizeof pass.model);
    pass.model[0] = pass.model[5] = pass.model[10] = pass.model[15] = 1.0f;
    memset(pass.projection.matrix, 0, sizeof pass.projection.matrix);
    pass.projection.matrix[0] = pass.projection.matrix[5] = 0.01f;
    pass.projection.matrix[10] = -0.005f;
    pass.projection.matrix[14] = 0.5f;
    pass.projection.matrix[15] = 1.0f;
    pass.ui = which == BAR;
    if (which == FLOOR || which == BODY) {
        pass.lit = pass.rig = true;
        pass.lights = lights;
        pass.shadow_caster = which == BODY ? 1u : 0u;
    }
    return pass;
}

/** One frame, and its picture, freed with Sys_FreeCapture. The meter judges the draw alone. */
static unsigned char *draw_frame(const R_LightSet *lights, uint32_t compare) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list = {0};
    R_Begin(&list, black);
    for (int which = 0; which < PASSES; ++which) {
        const R_Pass pass = quad_pass(which, lights, which == FENCE ? (uint32_t)R_ALPHA_COMPARE_NONE + 1u : compare);
        Test_Check(R_SubmitPass(&list, &pass), "a pass is valid");
    }
    motech_frame_meter_play(meter, true);
    Test_Check(Sys_Render(&list), "the frame is drawn");
    motech_profile_frame_end();
    motech_frame_meter_play(meter, false); /* the read of the picture belongs to the test */
    unsigned char *rgb = nullptr;
    uint32_t width = 0, height = 0;
    Test_Check(Sys_Present() && Sys_CaptureFrameToMemory(&rgb, &width, &height), "the frame is shown and read back");
    R_Free(&list);
    return rgb;
}

/** A baked wall alone, outside of play. Its picture is freed with Sys_FreeCapture. */
static unsigned char *draw_wall(const R_LightSet *set) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list = {0};
    R_Pass pass = quad_pass(FLOOR, set, R_ALPHA_COMPARE_NONE);
    pass.baked = true;
    R_Begin(&list, black);
    unsigned char *rgb = nullptr;
    uint32_t width = 0, height = 0;
    Test_Check(R_SubmitPass(&list, &pass) && Sys_Render(&list) && Sys_Present(), "the wall is drawn");
    Test_Check(Sys_CaptureFrameToMemory(&rgb, &width, &height), "the wall reads back");
    R_Free(&list);
    return rgb;
}

/**
 * Draws the views of a split screen with smoke in each, behind a pass that only clears, as a level follows the clear of its
 * frame. A phone stores and loads a target that is left and bound again, so the picture is bound once: two binds in all, or one
 * without smoke.
 */
static void smoke_binds(int views, float soft, uint64_t binds) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list = {0};
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = R_CLEAR_ALL;
    R_Begin(&list, black);
    Test_Check(R_SubmitPass(&list, &clear), "the clear is a valid pass");
    for (int view = 0; view < views; ++view)
        for (int which = FENCE; which <= BAR; ++which) {
            R_Pass pass = quad_pass(which, nullptr, R_ALPHA_COMPARE_NONE);
            static R_DrawState smoke;
            pass.clear_flags = which == FENCE ? R_CLEAR_DEPTH : R_CLEAR_NONE;
            pass.viewport = (R_Viewport){.x = (float)(view * WIDTH / views), .width = (float)(WIDTH / views), .height = HEIGHT,
                                         .max_depth = 1, .enabled = true};
            if (which == BAR) {
                smoke = states[BAR];
                smoke.blend_mode = R_BLEND_ALPHA;
                smoke.soft = soft;
                pass.draw_states = &smoke;
                pass.ui = false;
            }
            Test_Check(R_SubmitPass(&list, &pass), "a pass of the smoke is valid");
        }
    MoTechFrameMeterConfig config = {.table = MOTECH_TABLE_HEADER(MoTechFrameMeterConfig),
                                     .budget = motech_frame_budget_unlimited(), .wall_ns = Sys_Nanoseconds, .cpu_ns = cpu_ns};
    motech_frame_meter_destroy(meter);
    meter = nullptr;
    Test_Check(motech_frame_meter_create(&config, &meter) == MOTECH_OK, "the meter of the smoke is made");
    motech_frame_meter_play(meter, true);
    Test_Check(Sys_Render(&list), "the smoke is drawn");
    motech_profile_frame_end();
    motech_frame_meter_play(meter, false);
    MoTechFrameReport report;
    Test_Check(motech_frame_meter_result(meter, &report) == MOTECH_OK, "the meter reports");
    (void)printf("%d views, soft %.0f: %llu target binds\n", views, (double)soft,
                 (unsigned long long)report.peak.of[MOTECH_PROFILE_TARGET_BINDS]);
    Test_Check(report.peak.of[MOTECH_PROFILE_TARGET_BINDS] == binds, "the picture is bound once");
    Test_Check(Sys_Present(), "the smoke is shown");
    R_Free(&list);
}

/** What a batch of a level can be, as the lit programs are split. */
typedef enum Taker { TAKER_WALL, TAKER_BODY, TAKER_WEAPON, TAKERS } Taker;

/**
 * A wall, a body or the weapon of a level, alone and outside of play. Its picture is freed with Sys_FreeCapture. Relief makes a body
 * a thing, whose program works out what it is, so both draw the same. A wall is always a wall and the weapon the weapon.
 */
static unsigned char *draw_taker(const R_LightSet *set, Taker taker, uint32_t combiner, bool whole) {
    static const float black[4] = {0, 0, 0, 1};
    static const R_BodyLight around = {.air = {{0.2f, 0.1f, 0.1f}, {0.1f, 0.2f, 0.1f}, {0.1f, 0.1f, 0.2f}, {0.2f, 0.2f, 0.1f},
                                               {0.1f, 0.2f, 0.2f}, {0.2f, 0.1f, 0.2f}},
                                       .share = {0.8f, 0.6f}, .level = 0.9f};
    R_CommandList list = {0};
    R_Pass pass = quad_pass(combiner == R_COMBINER_GUEST ? BODY : FLOOR, set, R_ALPHA_COMPARE_NONE);
    pass.mesh.vertices = corners[FLOOR];
    pass.mesh.materials = &bumpy;
    pass.clear_flags = R_CLEAR_ALL;
    pass.shadow_caster = 0;
    pass.baked = taker == TAKER_WALL;
    pass.body = taker == TAKER_BODY;
    pass.weapon_pass = taker == TAKER_WEAPON;
    pass.body_light = pass.baked ? nullptr : &around;
    pass.relief = whole;
    for (size_t i = 0; i < 3; ++i)
        pass.lighting.ambient[i] = 0.5f;
    const Sys_GpuRole role = Sys_GpuRoleOf(set, &pass, &bumpy, 2);
    Test_Check((role == SYS_ROLE_THING) == (whole && taker == TAKER_BODY), "the pass takes the program that the test means");
    R_Begin(&list, black);
    unsigned char *rgb = nullptr;
    uint32_t width = 0, height = 0;
    Test_Check(R_SubmitPass(&list, &pass) && Sys_Render(&list) && Sys_Present(), "the surface is drawn");
    Test_Check(Sys_CaptureFrameToMemory(&rgb, &width, &height), "the surface reads back");
    R_Free(&list);
    return rgb;
}

/** The program of a body draws what that of a thing does, and each is lit, under a sun with a shadow and a lamp. */
static void split_programs(const R_LightSet *set) {
    static const char *const names[TAKERS] = {"wall", "body", "weapon"};
    static const uint32_t combiners[2] = {R_COMBINER_MODULATE, R_COMBINER_GUEST};
    for (Taker taker = TAKER_WALL; taker < TAKERS; ++taker)
        for (size_t i = 0; i < 2; ++i) {
            unsigned char *split = draw_taker(set, taker, combiners[i], false);
            unsigned char *whole = draw_taker(set, taker, combiners[i], true);
            int most = 0, low = 255, high = 0;
            for (size_t at = 0; at < (size_t)WIDTH * HEIGHT * 3u; ++at)
                most = SDL_max(most, abs(split[at] - whole[at]));
            for (int x = WIDTH / 10; x < WIDTH * 9 / 10; ++x) {
                const int value = split[((size_t)(HEIGHT / 2) * WIDTH + (size_t)x) * 3u];
                low = SDL_min(low, value);
                high = SDL_max(high, value);
            }
            (void)printf("%s, combiner %u: apart %d, from %d to %d\n", names[taker], combiners[i], most, low, high);
            Test_Check(most <= 1, "both programs draw the same");
            Test_Check(high > low + 10, "the lights shade the surface");
            Sys_FreeCapture(split);
            Sys_FreeCapture(whole);
        }
}

/** Draws a world of half the size and the pass that lays it over the picture, outside of play. */
static void world_frame(void) {
    static const float black[4] = {0, 0, 0, 1};
    R_CommandList list = {0};
    R_Begin(&list, black);
    list.world_width = WIDTH / 2;
    list.world_height = HEIGHT / 2;
    R_Pass world = quad_pass(FENCE, nullptr, R_ALPHA_COMPARE_NONE);
    world.clear_flags = R_CLEAR_ALL;
    R_Pass laid = quad_pass(BAR, nullptr, R_ALPHA_COMPARE_NONE);
    laid.composite = true;
    Test_Check(R_SubmitPass(&list, &world) && R_SubmitPass(&list, &laid), "the passes of the world are valid");
    Test_Check(Sys_Render(&list) && Sys_Present(), "the world is drawn and shown");
    R_Free(&list);
}

int main(void) {
    const Sys_Config config = {.application_id = "rage-device-budget-test", .window_title = "device budget",
                               .width = WIDTH, .height = HEIGHT, .offscreen = true};
    memset(texels, 200, sizeof texels);
    for (size_t i = 0; i < sizeof bumps; i += 4)
        memcpy(bumps + i, (const uint8_t[4]){150, 110, 240, 255}, 4);
    make_quad(corners[FLOOR], -90, -90, 90, 90, 0);
    make_quad(corners[BODY], -20, -20, 20, 20, 40);
    make_quad(corners[FENCE], 40, -80, 80, -40, 60);
    make_quad(corners[BAR], -90, 70, 0, 80, 80);
    /* A device that opens in play makes its programs there, and the budget refuses that. */
    make_meter(1);
    motech_frame_meter_play(meter, true);
    Test_Check(Sys_Init(&config) && Sys_SetRenderSize(WIDTH, HEIGHT), "the device opens offscreen");
    motech_profile_frame_end();
    MoTechFrameReport opening;
    Test_Check(motech_frame_meter_result(meter, &opening) == MOTECH_ERR_FULL &&
                   (opening.over & 1u << MOTECH_PROFILE_PIPELINE_CREATES) != 0,
               "a program that is made in play breaks the budget");
    make_meter(1);
    dropped = 0;
    const R_Pass first = quad_pass(FLOOR, nullptr, R_ALPHA_COMPARE_NONE);
    Test_Check(Sys_SetRenderResources(&first.mesh), "the texture uploads");

    const MoTechLight sun = {.type = MOTECH_LIGHT_DIRECTIONAL, .direction = motech_vec3_normalize((MoTechVec3){1, 0, -1}),
                             .color = {1, 1, 1}, .intensity = 2.0f};
    const MoTechShadowCaster caster = {.center = {0, 0, 40}, .radius = 30.0f, .id = 1};
    const MoTechVec3 eye = {0, 0, 200};
    const MoTechShadowRequest request = {.lights = &sun, .casters = &caster, .eyes = &eye, .light_count = 1, .caster_count = 1,
                                         .eye_count = 1,
                                         .budget = {.atlas_side = ATLAS, .tile_side_max = TILE, .tile_side_min = TILE,
                                                    .tile_count = 64, .tiles_per_caster = 1, .throw_length = 300.0f}};
    MoTechShadowPlan plan = {0};
    MoTechLightRow rows[1 + FAR_LAMPS] = {0};
    Test_Check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 1, "the shadow has a tile");
    Test_Check(motech_light_pack(&sun, 0, nullptr, &plan, &rows[0]) == MOTECH_OK, "the sun packs");
    R_LightSet lights = {.lights = rows, .light_count = 1, .world_light_count = 1, .tiles = plan.tiles,
                               .tile_count = plan.tile_count, .atlas_side = ATLAS, .rig_count = 1,
                               .rig_sky = {0.2f, 0.2f, 0.2f}, .rig_ground = {0.2f, 0.2f, 0.2f}, .rig_ceiling = 1.0f,
                               .rig_on = true, .shadow_quality = R_SHADOW_HIGH};
    unsigned char *solid = nullptr;
    for (int frame = 0; frame < FRAMES; ++frame) {
        Sys_FreeCapture(solid);
        solid = draw_frame(&lights, R_ALPHA_COMPARE_NONE);
    }
    /* The programs without a discard give the picture of those with one. */
    unsigned char *compared = draw_frame(&lights, (uint32_t)R_ALPHA_COMPARE_NONE + 1u);
    Test_Check(memcmp(solid, compared, (size_t)WIDTH * HEIGHT * 3u) == 0, "a program that keeps every pixel draws the same");
    /* The shadow of the body lies on the floor to its right, so the lit program ran with its tile. */
    const size_t middle = (size_t)(HEIGHT / 2) * WIDTH;
    const size_t shaded = (middle + WIDTH / 2 + WIDTH / 5) * 3u, bright = (middle + WIDTH / 2 - WIDTH / 5) * 3u;
    (void)printf("shadow %d, light %d\n", solid[shaded], solid[bright]);
    Test_Check(solid[shaded] + 20 < solid[bright], "the body throws its shadow");
    Sys_FreeCapture(compared);
    /* An atlas has the rows of its tiles alone, and the shadow is the same wherever its tile stands. */
    Test_Check(atlas_rows == TILE, "one tile makes an atlas of its own height");
    for (int row = 1; row < ATLAS / TILE; row = row * 2 + 1) {
        plan.tiles[0].offset[1] = (float)(row * TILE) / (float)ATLAS;
        unsigned char *lower = draw_frame(&lights, R_ALPHA_COMPARE_NONE);
        Test_Check(atlas_rows == (row + 1) * TILE, "a lower tile makes a taller atlas");
        Test_Check(memcmp(solid, lower, (size_t)WIDTH * HEIGHT * 3u) == 0, "a shadow is the same from an atlas of any height");
        Sys_FreeCapture(lower);
    }
    plan.tiles[0].offset[1] = 0.0f;
    atlas_rows = 0;
    for (int i = 1; i <= FAR_LAMPS; ++i)
        rows[i] = (MoTechLightRow){.position = {1000.0f + 10.0f * (float)i, 0, 0}, .inverse_range = 0.01f,
                                   .radiance = {1e6f, 1e6f, 1e6f}, .outer_cosine = -2.0f};
    lights.light_count = lights.world_light_count = 1 + FAR_LAMPS;
    unsigned char *crowded = draw_frame(&lights, R_ALPHA_COMPARE_NONE);
    Test_Check(memcmp(solid, crowded, (size_t)WIDTH * HEIGHT * 3u) == 0, "lamps out of reach change no pixel");
    Test_Check(atlas_rows == 0, "the atlas of a height is made once");
    Sys_FreeCapture(solid);
    Sys_FreeCapture(crowded);
    in_budget(); /* before the walls, whose frames are not in play */
    rows[1] = (MoTechLightRow){.inverse_range = 0.001f, .outer_cosine = -2.0f};
    R_LightSet baked = {.lights = rows + 1, .rig_ceiling = 0.9f, .rig_on = true, .linear = true, .exposure = 1.5f,
                        .bake_scale = 2.0f, .shadow_quality = R_SHADOW_HIGH};
    unsigned char *quiet = draw_wall(&baked);
    baked.light_count = baked.world_light_count = 1;
    unsigned char *lit = draw_wall(&baked);
    Test_Check(memcmp(quiet, lit, (size_t)WIDTH * HEIGHT * 3u) == 0, "the wall program draws what the lit one does");
    Test_Check(quiet[middle * 3u + WIDTH * 3u / 2u] > 40, "the wall is lit by its bake");
    Sys_FreeCapture(quiet);
    Sys_FreeCapture(lit);
    rows[1] = (MoTechLightRow){.position = {-40, 30, 60}, .inverse_range = 0.005f, .radiance = {4000, 3000, 2000},
                               .source_radius = 1.0f, .outer_cosine = -2.0f};
    R_LightSet level = lights;
    level.light_count = level.world_light_count = level.rig_count = 2;
    level.linear = true;
    level.exposure = 1.0f;
    level.bake_scale = 0.3f;
    split_programs(&level);
    smoke_binds(1, 0.0f, 1);
    smoke_binds(1, 20.0f, 2);
    smoke_binds(4, 20.0f, 2);
    Test_Check(Sys_SetMsaa(4), "the device takes four samples");
    make_meter(4);
    dropped = 0;
    Sys_FreeCapture(draw_frame(&lights, R_ALPHA_COMPARE_NONE));
    in_budget();
    world_frame();
    Sys_Shutdown();
    timed_passes();
    motech_frame_meter_destroy(meter);
    return EXIT_SUCCESS;
}
