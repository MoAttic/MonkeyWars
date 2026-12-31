/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The parts of a fighter a menu bay shows. The model of the match also holds a flag on its back, a shield around it and a glow, and one
 * fighter has a body for each skin. The defects this guards against are a bay that draws them all at once, and one that takes the flag for
 * the top of the head and frames that. The real preview, its measure and the real part filter of the match run over a made model.
 */
#include <math.h>
#include <string.h>

#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MATCH_ROLES.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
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
Shared_Game g_gameSettings;
s32 g_geometryFogEffectEnabled = 1;
float g_frameElapsedTime;
s32 g_gameLoopFrameCount, g_lightingBufferIndex, g_menuModelFillEnabled;
f32 g_menuModelFillColor[5];
u32 g_gameFrameCounter;

/** The parts of the made model by their mode words, as the bodies of the cartridge have them, and what each one is. */
enum { BODY = 0x00, GLOW = 0x10, SKIN_THIRD = 0x18, SKIN_SECOND = 0x20, SKIN_FIRST = 0x28, FLAG = 0x30, SHIELD = 0x38 };
static const uint32_t k_modes[] = {BODY, GLOW, SKIN_THIRD, SKIN_SECOND, SKIN_FIRST, FLAG, SHIELD};
enum { PARTS = sizeof k_modes / sizeof k_modes[0], CORNERS = 6, LAST_FIGHTER = 18 };

static Pack_ModelPart s_parts[PARTS];
static R_Vertex s_vertices[PARTS * 4];
static uint16_t s_indices[PARTS * CORNERS];
static Pack_Model s_model = {.vertices = s_vertices, .vertex_count = PARTS * 4, .indices = s_indices, .index_count = PARTS * CORNERS,
                             .parts = s_parts, .part_count = PARTS};
static uint32_t s_drawn; /* a bit for each part that was drawn */
static int s_variation;

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

bool G_IsMonkey(const struct Shared_PlayerSettingsRecord *record) {
    return (void)record, false;
}

bool G_HasFlag(const struct Shared_PlayerSettingsRecord *record) {
    return (void)record, false;
}

const Pack_Model *Geometry_ModelPack(uint32_t key) {
    return (void)key, &s_model;
}

uint32_t Geometry_ModelBlockKey(const void *block) {
    return (void)block, 1;
}

void Geometry_DrawResourceParts(void **resource, void *matrix, int32_t segment, void *lights, int32_t variation, const GeometryLook *look,
                                GeometryPartFilter filter, void *context) {
    (void)resource, (void)matrix, (void)segment, (void)lights, (void)look;
    s_variation = variation;
    for (uint32_t i = 0; i < PARTS; i++) {
        if (filter == NULL || filter(s_parts[i].mode, i, context)) {
            s_drawn |= 1u << i;
        }
    }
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
void Cache_MarkResourceInUse(s32 heap, void **resource);
void Cache_MarkResourceInUse(s32 heap, void **resource) {
    (void)heap, (void)resource;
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

/** The drawer an actor of the world has of its own: it draws every part of its model, as the game does for a thing with no player. */
static void draw_whole(struct LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings) {
    (void)behavior;
    Geometry_DrawResourceParts(settings->view, actor->animationMatrices, 1, NULL, actor->renderPass, NULL, NULL, NULL);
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
    s_parts[part] = (Pack_ModelPart){.first_index = part * CORNERS, .index_count = CORNERS, .bone = part, .mode = k_modes[part]};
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

/** Draws a fighter in a skin and gives a bit for each part that came. */
static uint32_t draw_as(ModelPreview *fighter, s16 character, s32 skin) {
    ((ActorDefinitionHeader *)fighter->sub190.definition)->character = character;
    Preview_SetSkin(fighter, skin);
    s_drawn = 0;
    ++g_gameFrameCounter;
    Preview_DrawModelPreview(fighter);
    Test_Check(s_variation == skin, "the images of the skin are asked for");
    return s_drawn;
}

/** A bay shows the body alone, and of the last fighter the one body of its skin. */
static void check_drawn(ModelPreview *fighter) {
    const uint32_t extras = 1u << 5u | 1u << 6u; /* the flag and the shield */
    for (int character = 0; character < LAST_FIGHTER; character++) {
        const uint32_t drawn = draw_as(fighter, (s16)character, 1);
        Test_Check((drawn & 1u) != 0 && (drawn & (extras | 1u << 1u)) == 0, "the body shows, with no glow, no flag and no shield");
    }
    static const uint32_t bodies[] = {1u << 4u, 1u << 3u, 1u << 2u};
    for (s32 skin = 0; skin < 3; skin++) {
        Test_Check(draw_as(fighter, LAST_FIGHTER, skin) == bodies[skin], "a fighter with a body for each skin shows one of them");
    }
}

/** Measures the fighter with a head and a flag of some heights, and gives the top of the shape its bay frames. */
static float top_with(ModelPreview *fighter, float head, float flag) {
    const PreviewBay bay = {.panel = {0.5f * PREVIEW_PICTURE - 0.1f, 0.2f, 0.5f * PREVIEW_PICTURE + 0.1f, 0.8f}};
    for (uint32_t i = 0; i < PARTS; i++) {
        place(i, 0.0f, k_modes[i] == FLAG || k_modes[i] == SHIELD ? flag : head, 0.1f);
    }
    fighter->measured = false;
    Test_Check(Preview_Measure(fighter, &bay), "the fighter is measured");
    return fighter->shape.top;
}

/** The frame of a bay comes from the parts it shows: a taller head moves it, and a flag or a shield over the head moves nothing. */
static void check_measured(ModelPreview *fighter) {
    static constexpr float LOW = 0.3f, TALLER = 0.5f, FLAG_HIGH = 0.9f;
    ((ActorDefinitionHeader *)fighter->sub190.definition)->character = 0;
    const float plain = top_with(fighter, LOW, LOW);
    Test_Check(top_with(fighter, TALLER, LOW) < plain - 0.01f, "a taller head has its top higher in the picture");
    Test_Check(fabsf(top_with(fighter, LOW, FLAG_HIGH) - plain) < 1e-6f, "a flag and a shield over the head move nothing");
    Preview_SetSkin(fighter, 1);
    Test_Check(!fighter->measured, "switching skin drops the cached shape so a new body part is measured");
    ((ActorDefinitionHeader *)fighter->sub190.definition)->character = LAST_FIGHTER;
    fighter->whole = true;
    place(3, 0.0f, LOW, 0.1f);
    for (uint32_t i = 0; i < 4; i++) {
        s_vertices[3 * 4 + i].position[0] += 0.4f; /* shift skin 1 body off the panel axis */
    }
    place(5, 0.0f, FLAG_HIGH, 0.1f);
    fighter->measured = false;
    const PreviewBay bay = {.panel = {0.5f * PREVIEW_PICTURE - 0.1f, 0.2f, 0.5f * PREVIEW_PICTURE + 0.1f, 0.8f}};
    Test_Check(Preview_Measure(fighter, &bay) && fabsf(fighter->shape.top - plain) < 1e-6f,
               "whole-body measurement frames the shown skin part even off axis and ignores hidden flags");
    fighter->whole = false;
}

int main(void) {
    static ModelPreview fighter;
    static ActorDefinitionHeader definition;
    for (uint32_t i = 0; i < PARTS; i++) {
        place(i, 0.0f, 0.3f, 0.1f);
    }
    GameplayCamera *view = &g_gameSession.players->rendering;
    for (int i = 0; i < 16; i++) {
        view->viewProjection[i] = i % 5 == 0 ? 1.0f : 0.0f;
    }
    static u8 bones[PARTS * 64];
    fighter.modelLoaded = 1;
    fighter.sub190.definition = (void *)&definition;
    fighter.sub190.animationMatrices = (void *)bones;
    fighter.sub190.behavior.draw = draw_whole;
    check_drawn(&fighter);
    check_measured(&fighter);
    Test_Check(fighter.sub190.behavior.draw == draw_whole, "the actor gets its own drawer back");
    return 0;
}
