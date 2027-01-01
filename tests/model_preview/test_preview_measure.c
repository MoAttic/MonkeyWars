/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The bust of a fighter in a menu bay: its bay frames it by the points of its own model, posed, and it is drawn by the drawer its actor
 * has, in the images of the cartridge. The real preview and its measure run over a made model.
 */
#include <math.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "motech/viewport.h"
#include "renderer/r_model.h"
#include "ui/preview_bay.h"

#include "../test_check.h"

R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;
Shared_World g_world;
GameSession g_gameSession;
s32 g_geometryFogEffectEnabled = 1;
float g_frameElapsedTime;
s32 g_gameLoopFrameCount, g_lightingBufferIndex;
u32 g_gameFrameCounter;

/** The parts of the made model: a body and a head over it. */
enum { BODY = 0, HEAD = 1, PARTS = 2, CORNERS = 6 };

static Pack_ModelPart s_parts[PARTS];
static R_Vertex s_vertices[PARTS * 4];
static uint16_t s_indices[PARTS * CORNERS];
static Pack_Model s_model = {.vertices = s_vertices, .vertex_count = PARTS * 4, .indices = s_indices, .index_count = PARTS * CORNERS,
                             .parts = s_parts, .part_count = PARTS};
/** How often the bust was drawn, and the images it was drawn in last. */
static int s_draws;
static s8 s_variation;

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

const Pack_Model *Geometry_ModelPack(uint32_t key) {
    return (void)key, &s_model;
}

uint32_t Geometry_ModelBlockKey(const void *block) {
    return (void)block, 1;
}

int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    return (void)player, (void)projection, (void)modelview, MOTECH_OK;
}

void Graphu64_TransformPoint(void *matrix, void *point, void *out);
void Graphu64_TransformPoint(void *matrix, void *point, void *out) {
    (void)matrix;
    memcpy(out, point, sizeof(CVector3));
}

void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) {
    (void)record;
    for (int i = 0; i < 16; i++) {
        matrix[i] = i % 5 == 0 ? 1.0f : 0.0f;
    }
}

int Cache_GetResourceActivityState(void) {
    return 1;
}
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}
void Combine_ConfigurePrimitiveRenderFlags(s32 flags);
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    (void)flags;
}
void Geometry_InitializeModelRenderState(void) {
}
void Geometry_BeginModelBatch(void) {
}
void Geometry_FlushModelBatch(void) {
}
void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    (void)owner;
}
s32 Gobjinst_RotatePoseMatrixBuffers(void *actor);
s32 Gobjinst_RotatePoseMatrixBuffers(void *actor) {
    return (void)actor, 0;
}
s32 Gobjinst_UpdateActorRootDisplacement(void *actor, f32 step);
s32 Gobjinst_UpdateActorRootDisplacement(void *actor, f32 step) {
    return (void)actor, (void)step, 0;
}

s32 PitchMatrixLocal(void *matrix, f32 angle);
s32 PitchMatrixLocal(void *matrix, f32 angle) {
    return (void)matrix, (void)angle, 0;
}

/** The drawer the actor of a bust has of its own. */
static void draw_whole(struct LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings) {
    (void)behavior, (void)settings;
    s_variation = actor->renderPass;
    ++s_draws;
}

/** Hands the actor to the drawer it has, as the draw of a posed actor does. */
s32 Gobjinst_DrawVisibleCachedActor(void *actor, void *camera);
s32 Gobjinst_DrawVisibleCachedActor(void *actor, void *camera) {
    static void *block = &s_model;
    struct ActorRenderSettings settings;
    (void)camera;
    memset(&settings, 0, sizeof settings);
    settings.drawModel = 1;
    settings.view = &block;
    ((LevelActor *)actor)->behavior.draw(actor, &((LevelActor *)actor)->behavior, &settings);
    return 0;
}

/** Gives a part a square between two heights of the picture, around its middle. */
static void place(uint32_t part, float low, float high, float half) {
    static const uint16_t corners[CORNERS] = {0, 1, 2, 2, 1, 3};
    s_parts[part] = (Pack_ModelPart){.first_index = part * CORNERS, .index_count = CORNERS, .bone = part};
    for (uint32_t i = 0; i < 4; i++) {
        float *at = s_vertices[part * 4 + i].position;
        at[0] = i % 2 != 0 ? half : -half;
        at[1] = i / 2 != 0 ? high : low;
        at[2] = 0.0f;
    }
    for (uint32_t i = 0; i < CORNERS; i++) {
        s_indices[part * CORNERS + i] = (uint16_t)(part * 4 + corners[i]);
    }
}

/** Measures a bust whose head ends at a height, and gives the top of the shape its bay frames. */
static float top_with(ModelPreview *bust, float head) {
    const PreviewBay bay = {.panel = {0.5f * PREVIEW_PICTURE - 0.1f, 0.2f, 0.5f * PREVIEW_PICTURE + 0.1f, 0.8f}};
    place(BODY, 0.0f, 0.1f, 0.1f);
    place(HEAD, 0.1f, head, 0.1f);
    bust->measured = false;
    Test_Check(Preview_Measure(bust, &bay) && bust->measured && s_draws == 0, "the bust is measured and not drawn");
    return bust->shape.top;
}

/** The frame of a bay comes from the model itself: a taller head moves it. */
static void check_measured(ModelPreview *bust) {
    static constexpr float LOW = 0.3f, TALLER = 0.5f;
    const float plain = top_with(bust, LOW);
    Test_Check(top_with(bust, TALLER) < plain - 0.01f && fabsf(top_with(bust, LOW) - plain) < 1e-6f, "a taller head has its top higher in the picture");
}

/** A swarm is measured by everything it shows, a part far off the line of the faces too. */
static void check_swarm(ModelPreview *bust) {
    const PreviewBay bay = {.panel = {0.5f * PREVIEW_PICTURE - 0.1f, 0.2f, 0.5f * PREVIEW_PICTURE + 0.1f, 0.8f}};
    place(BODY, 0.0f, 0.1f, 0.4f);
    place(HEAD, -0.2f, 0.0f, 0.05f);
    for (uint32_t i = 0; i < 4; i++) {
        s_vertices[HEAD * 4 + i].position[0] += 0.6f; /* one of the swarm, high up and far aside */
    }
    bust->swarm = true;
    bust->measured = false;
    Test_Check(Preview_Measure(bust, &bay) && bust->shape.swarm, "the swarm is measured");
    const float left = (0.5f - 0.5f * 0.4f) * PREVIEW_PICTURE, right = (0.5f + 0.5f * 0.65f) * PREVIEW_PICTURE;
    Test_Check(fabsf(bust->shape.left - left) < 1e-5f && fabsf(bust->shape.right - right) < 1e-5f &&
                   fabsf(bust->shape.top - 0.45f) < 1e-5f && fabsf(bust->shape.floor - 0.6f) < 1e-5f,
               "its box holds every part");
    bust->swarm = false;
}

/** A bust is drawn by the drawer its actor has, in the images its actor stands in: it has one skin, and one of its images moves. */
static void check_drawn(ModelPreview *bust) {
    enum { CYCLES = -1 };
    bust->sub190.renderPass = CYCLES;
    ++g_gameFrameCounter;
    Preview_DrawModelPreview(bust);
    Test_Check(s_draws == 1 && s_variation == CYCLES && bust->sub190.renderPass == CYCLES, "one draw, whose moving image moves on");
}

int main(void) {
    static ModelPreview bust;
    GameplayCamera *view = &g_gameSession.players->rendering;
    for (int i = 0; i < 16; i++) {
        view->viewProjection[i] = i % 5 == 0 ? 1.0f : 0.0f;
    }
    static u8 bones[PARTS * 64];
    bust.modelLoaded = 1;
    bust.sub190.animationMatrices = (void *)bones;
    bust.sub190.behavior.draw = draw_whole;
    check_measured(&bust);
    check_swarm(&bust);
    check_drawn(&bust);
    Test_Check(bust.sub190.behavior.draw == draw_whole, "the actor gets its own drawer back");
    return 0;
}
