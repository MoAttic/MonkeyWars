/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Models, animated textures, sky layers, the marker and flare draw styles and the HUD of one to
 * four split screen views, through r_model.c, r_hud.c and r_plugin.c on a fake platform, the same
 * bits over poisoned fresh runs. */
#include "determinism.h"
#include "renderer/r_hud.h"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "renderer/r_present.h"

enum { OWNER = 77, IMAGES = 3, FRAME_TICKS = 2, MAX_PLAYERS = 4 };

typedef struct {
    Det_Case at;
    uint32_t players;
} Scene;

static uint32_t size_w, size_h;
static uint64_t rendered;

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
    return resources && keep <= resources->texture_count;
}
static bool fake_render(const R_CommandList *commands) {
    Det d = det_start();
    det_list(&d, commands);
    rendered = d.hash;
    return R_Validate(commands);
}
static bool fake_present(void) {
    return true;
}
static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}
static void fake_free_capture(unsigned char *rgb) {
    free(rgb);
}

static const R_HostSys fake_sys = {.present = fake_present,
                                   .capture_to_memory = fake_capture,
                                   .free_capture = fake_free_capture,
                                   .render_target_size = fake_render_target_size,
                                   .update_resources = fake_update_resources,
                                   .render = fake_render,
                                   .set_render_size = fake_set_render_size};

static int image_load(void *user, const char *path, Pack_Image *out) {
    (void)user;
    out->width = 2;
    out->height = 2;
    out->rgba = malloc(16);
    if (!out->rgba)
        return MOTECH_ERR_NOMEM;
    for (int i = 0; i < 16; ++i)
        out->rgba[i] = (uint8_t)(path[0] * 17 + i);
    return MOTECH_OK;
}
static void image_release(void *user, Pack_Image *image) {
    (void)user;
    free(image->rgba);
    *image = (Pack_Image){0};
}

static void scene_reset(void) {
    R_PluginShutdown();
    R_ModelShutdown();
    R_InterpGlobalReset();
    R_LightsReset();
    R_RegistryClear();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "fog off");
    size_w = size_h = 0;
    rendered = 0;
}

static void translation(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

static R_Vertex corners[4] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                              {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                              {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}},
                              {{1, 1, 0}, {1, 1, 1, 1}, {1, 1}}};

/* Part 0 is flat on bone 0, part 1 cycles three images on bone 1. */
static R_ModelHandle register_model(void) {
    uint16_t indices[6] = {0, 1, 2, 1, 3, 2};
    Pack_ModelPart parts[2] = {{.first_index = 0, .index_count = 3, .material = 0, .bone = 0},
                               {.first_index = 3, .index_count = 3, .material = 1, .bone = 1}};
    char images[IMAGES][PACK_IMAGE_PATH_BYTES] = {"a.png", "b.png", "c.png"};
    R_MaterialDef materials[2] = {{0},
                                  {.images = images,
                                   .image_count = IMAGES,
                                   .frame_ticks = FRAME_TICKS,
                                   .filter = R_FILTER_LINEAR}};
    const Pack_Model model = {.vertices = corners,
                              .vertex_count = 4,
                              .indices = indices,
                              .index_count = 6,
                              .parts = parts,
                              .part_count = 2,
                              .materials = materials,
                              .material_count = 2,
                              .bone_count = 2};
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){image_load, image_release, NULL}) ==
                   MOTECH_OK,
               "the image source binds");
    const R_ModelHandle handle = R_ModelRegister(&model);
    Test_Check(handle != R_MODEL_INVALID, "the model registers");
    return handle;
}

/* The split of the screen for one to four players. Three players leave the fourth quarter empty. */
static R_Viewport split(const Scene *s, uint32_t player) {
    const float w = s->players > 2 ? (float)s->at.width / 2.0f : (float)s->at.width;
    const float h = s->players > 1 ? (float)s->at.height / 2.0f : (float)s->at.height;
    const float x = s->players > 2 ? (float)(player % 2) * w : 0.0f;
    const float y = (float)(s->players > 2 ? player / 2 : player) * h;
    return (R_Viewport){x, y, w, h, 0.0f, 1.0f, true};
}

/* The panels cover the whole target, but for the empty quarter of three players. */
static void check_split(const Scene *s) {
    uint64_t covered = 0;
    for (uint32_t i = 0; i < s->players; ++i) {
        R_Scissor cover;
        const R_Viewport view = split(s, i);
        Test_Check(R_ViewportCover(&view, &cover), "a panel has a cover");
        Test_Check(cover.x >= 0 && cover.y >= 0 && (uint64_t)cover.x + cover.width <= s->at.width &&
                       (uint64_t)cover.y + cover.height <= s->at.height,
                   "a panel stays on the target");
        covered += (uint64_t)cover.width * cover.height;
    }
    const uint64_t whole = (uint64_t)s->at.width * s->at.height;
    Test_Check(s->players == 3 ? covered >= whole / 4 * 3 : covered >= whole,
               "rounding outward leaves no pixel of a panel out");
}

/* What every view of a frame draws with. */
typedef struct {
    R_ModelHandle model;
    R_MaterialHandle flare;
    R_TextureHandle sky;
    uint32_t tick;
} Assets;

static void draw_view(const Scene *s, const Assets *assets, uint32_t player) {
    const R_ModelHandle model = assets->model;
    const uint32_t tick = assets->tick;
    const R_Viewport view = split(s, player);
    float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    projection[10] = -1.0f;
    projection[11] = -1.0f;
    projection[14] = -0.5f;
    translation(modelview, (float)player * 0.25f, (float)tick * 0.001f, -4.0f);
    Test_Check(R_ViewSet((int)player, projection, modelview) == MOTECH_OK, "the view is set");

    R_ModelState state;
    memset(&state, det_poison, sizeof state);
    state = (R_ModelState){
        .view = view, .zbuffer = true, .variation = R_VARIATION_CYCLE, .clock = tick};
    memset(state.prim, 255, sizeof state.prim);
    R_Vertex dome[4];
    memcpy(dome, corners, sizeof dome);
    /* Two sky layers, the second scrolled by the clock and blended over the first. */
    Test_Check(R_SkyDraw(dome, 4, assets->sky, &state) == MOTECH_OK, "the far sky layer draws");
    for (int i = 0; i < 4; ++i)
        dome[i].uv[0] += (float)(tick % 256) / 256.0f;
    R_ModelState layer = state;
    layer.blend = R_BLEND_ALPHA;
    Test_Check(R_SkyDraw(dome, 4, assets->sky, &layer) == MOTECH_OK, "the near sky layer draws");

    R_ModelState body = state;
    body.lights = (R_LightState){.enabled = true,
                                 .ambient = {0.25f, 0.25f, 0.25f},
                                 .diffuse_color = {0.5f, 0.5f, 0.5f},
                                 .diffuse_direction = {0, 0, 1}};
    float bones[2][16];
    translation(bones[0], 0.5f, 0, 0);
    translation(bones[1], 0, 0.5f, (float)tick * 0.01f);
    Test_Check(R_ModelDrawStatic(model, bones[0], &body) == MOTECH_OK, "a static model draws");
    body.owner = OWNER;
    for (uint32_t part = 0; part < 2; ++part)
        Test_Check(R_ModelDraw(model, part, (const float (*)[16])bones, 2, &body) == MOTECH_OK,
                   "an interpolated part draws");

    /* The marker over a player: flat red, over everything. */
    R_ModelState marker = state;
    marker.mix = R_MIX_FLAT;
    marker.prim[1] = marker.prim[2] = 0;
    marker.zbuffer = false;
    Test_Check(R_ModelDraw(model, 0, (const float (*)[16])bones, 2, &marker) == MOTECH_OK,
               "the marker draws");
    R_ModelState glow = state;
    glow.blend = R_BLEND_ADDITIVE;
    Test_Check(R_RibbonDraw(corners, 4, assets->flare, &glow) == MOTECH_OK, "the flare draws");
    R_ModelState preview = state;
    preview.overlay = true;
    Test_Check(R_ModelDrawStatic(model, bones[0], &preview) == MOTECH_OK, "an overlay draws");
}

static void draw_hud(const Scene *s, uint32_t player, R_TextureHandle icon, uint32_t tick) {
    const R_Viewport view = split(s, player);
    const uint8_t white[4] = {255, 255, 255, 255}, red[4] = {255, 0, 0, 128};
    Test_Check(R_HudBegin((int)player, &view) == MOTECH_OK, "the HUD opens");
    Test_Check(R_HudFill(4, 4, view.width / 3.0f, 12, red) == MOTECH_OK, "a fill");
    const R_Quad quad = {(float)(tick % 32), 16, (float)(tick % 32) + 24, 40, 0, 0, 1, 1};
    Test_Check(R_HudImage(icon, &quad, white, R_BLEND_ALPHA) == MOTECH_OK, "an image");
    Test_Check(R_HudDepthClear() == MOTECH_OK, "a depth clear");
    Test_Check(R_HudFill(view.width - 20, view.height - 20, view.width - 2, view.height - 2,
                         white) == MOTECH_OK,
               "a fill after the clear");
    Test_Check(R_HudEnd() == MOTECH_OK, "the HUD closes");
}

/* The frame of one instant of the match. The rate sets the tick it falls on and how far into the
 * next it is. */
static uint64_t scene_scenario(const void *input) {
    const Scene *s = input;
    check_split(s);
    Test_Check(R_PluginBind(&fake_sys, false) == MOTECH_OK, "the fake platform binds");
    const R_ModelHandle model = register_model();
    uint8_t texels[4 * 4 * 4];
    for (size_t i = 0; i < sizeof texels; ++i)
        texels[i] = (uint8_t)(i * 5u);
    const R_TextureHandle icon = R_RegisterTexture(4, 4, texels);
    R_MaterialSpec spec = R_MaterialDefault(icon);
    const R_MaterialHandle flare = R_RegisterMaterial(&spec);
    Test_Check(icon != R_TEXTURE_NONE && flare != R_MATERIAL_NONE, "the textures register");

    const double when = 1.2345 * s->at.hz;
    const uint32_t tick = (uint32_t)when;
    for (uint32_t t = tick - 1; t <= tick; ++t) {
        R_InterpGlobalBeginTick();
        for (uint32_t bone = 0; bone < 2; ++bone) {
            float pose[16];
            translation(pose, (float)t * 0.02f, (float)bone, 0);
            R_InterpGlobalRecord(OWNER, R_INTERP_ACTOR_BONE, bone, 1, 0x1000u + bone * 64u, pose,
                                 R_INTERP_FLAG_NONE);
        }
    }

    Test_Check(R_FrameBegin(s->at.width, s->at.height) == MOTECH_OK, "the frame opens");
    R_LightsBeginFrame();
    R_LightsAdd(0.5f, 0.5f, 1.0f, 40, 1, 0.5f, 0.25f, 2, R_LIGHT_ROCKET | R_LIGHT_SHADOW);
    R_LightsAdd(9, 0, 0, 20, 1, 1, 1, 1, R_LIGHT_MUZZLE | R_LIGHT_VIEWMODEL);
    R_LightsAddCaster(0, 0, 0, 12);
    R_LightsCommitFrame();
    Test_Check(R_ModelAlphaSet((float)(when - tick)) == MOTECH_OK, "the alpha is set");
    for (uint32_t player = 0; player < s->players; ++player) {
        R_ModelWeaponSet(false);
        draw_view(s, &(Assets){model, flare, icon, tick}, player);
        draw_hud(s, player, icon, tick);
    }

    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame ends");
    const uint64_t shown = rendered;
    Det d = det_start();
    det_u64(&d, shown);

    /* A replay draws the recorded passes again, and a late look turns only the replay it was
     * latched on. */
    Test_Check(R_FrameReplay(s->at.width, s->at.height) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK && rendered == shown,
               "a replay draws the same bits");
    Test_Check(R_FrameReplay(s->at.width, s->at.height) == MOTECH_OK &&
                   R_FrameLatch(0.25, -0.125) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK && rendered != shown,
               "a latched replay turns the view");
    det_u64(&d, rendered);
    Test_Check(R_FrameReplay(s->at.width, s->at.height) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK && rendered == shown,
               "the latch leaves the recorded passes alone");
    return d.hash;
}

/* The image a cycling material shows follows the game clock and wraps after the last one. */
static uint64_t animation_scenario(const void *input) {
    const uint32_t *clock = input;
    Test_Check(R_PluginBind(&fake_sys, false) == MOTECH_OK, "the fake platform binds");
    const R_ModelHandle model = register_model();
    float projection[16], modelview[16], world[16];
    R_MatrixIdentity(projection);
    R_MatrixIdentity(modelview);
    R_MatrixIdentity(world);
    Test_Check(R_FrameBegin(640, 480) == MOTECH_OK, "the frame opens");
    Test_Check(R_ViewSet(0, projection, modelview) == MOTECH_OK, "the view is set");
    R_ModelState state = {.variation = R_VARIATION_CYCLE, .clock = *clock, .zbuffer = true};
    memset(state.prim, 255, sizeof state.prim);
    Test_Check(R_ModelDrawStatic(model, world, &state) == MOTECH_OK, "the model draws");
    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame ends");
    return rendered;
}

int main(void) {
    det_check_poison();
    uint64_t digests[DET_SIZES * DET_RATES + MAX_PLAYERS];
    size_t n = 0;
    for (size_t size = 0; size < DET_SIZES; ++size)
        for (size_t rate = 0; rate < DET_RATES; ++rate)
            digests[n++] =
                det_agree(scene_scenario, scene_reset, &(Scene){det_case(size, rate), 1});
    for (uint32_t players = 2; players <= MAX_PLAYERS; ++players)
        digests[n++] = det_agree(scene_scenario, scene_reset, &(Scene){det_case(1, 1), players});
    det_distinct(digests, n, "another size, rate or split draws other bits");

    /* Each image shows for FRAME_TICKS clocks, IMAGES of them in turn. */
    uint64_t phase[2 * IMAGES * FRAME_TICKS];
    for (uint32_t clock = 0; clock < DET_COUNT(phase); ++clock)
        phase[clock] = det_agree(animation_scenario, scene_reset, &clock);
    for (uint32_t i = 0; i < DET_COUNT(phase); ++i)
        for (uint32_t j = 0; j < DET_COUNT(phase); ++j)
            Test_Check((phase[i] == phase[j]) ==
                           (i / FRAME_TICKS % IMAGES == j / FRAME_TICKS % IMAGES),
                       "the texture phase advances every second clock and wraps");
    return 0;
}
