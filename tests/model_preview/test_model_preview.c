/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The 3D fighter of a menu bay as its model is handed to the drawer. The defects this guards against are a fighter lit by the
 * level around it in the place of the menu's own lights, and one that loses its tilt or lets time run over a paused match.
 */
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "motech/viewport.h"
#include "ui/preview_bay.h"

#include "../test_check.h"

/** The flags of a menu preview actor and the tilt of the fighter under test. */
enum { OWN_LIGHTS = 0x8, NO_CULL = 0x200000, TILT = 20 };

R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;
Shared_World g_world;
GameSession g_gameSession;
s32 g_geometryFogEffectEnabled = 1;
float g_frameElapsedTime;
s32 g_gameLoopFrameCount, g_lightingBufferIndex;
u32 g_gameFrameCounter;

/** The light of a bay: the fill, the key and the way to it, then the light behind the fighter and the way to that. */
static const unsigned char k_menu_lights[24] = {62,  68,  79,  0, 62, 68, 79, 0,   186, 189, 194,  0,
                                                186, 189, 194, 0, 34, 92, 70, 255, 42,  74,  0xAC, 0};
static const void *s_owner;
static int s_draws, s_built, s_tilted;

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    (void)player;
    (void)projection;
    (void)modelview;
    return MOTECH_OK;
}

void Graphu64_TransformPoint(void *matrix, void *point, void *out);
void Graphu64_TransformPoint(void *matrix, void *point, void *out) {
    (void)matrix;
    memcpy(out, point, sizeof(CVector3));
}

int Cache_GetResourceActivityState(void) {
    return 1;
}

void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

s32 Scene_FindModelIdIndex(void *world, s32 id);
s32 Scene_FindModelIdIndex(void *world, s32 id) {
    (void)world, (void)id;
    return 0;
}

void Combine_ConfigurePrimitiveRenderFlags(s32 flags);
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    (void)flags;
}

void Geometry_InitializeModelRenderState(void) {
}

void Geometry_BeginModelBatch(void) {
}

void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    s_owner = owner;
}

void Geometry_FlushModelBatch(void) {
}

s32 Gobjinst_RotatePoseMatrixBuffers(void *actor);
s32 Gobjinst_RotatePoseMatrixBuffers(void *actor) {
    (void)actor;
    return 0;
}

/** The transform builder of the actor, which knows nothing of the tilt. */
static void build(struct LevelActor *actor, struct Dest *behavior) {
    (void)actor;
    (void)behavior;
    ++s_built;
    s_tilted = 0;
}

s32 Gobjinst_UpdateActorRootDisplacement(void *actor, f32 frameStep);
s32 Gobjinst_UpdateActorRootDisplacement(void *actor, f32 frameStep) {
    LevelActor *model = actor;
    Test_Check(frameStep > 0.0f, "the pose takes a step of its own while the match stands still");
    model->behavior.callback11C(model, (struct Dest *)&model->behavior);
    return 0;
}

s32 PitchMatrixLocal(void *matrix, f32 angle);
s32 PitchMatrixLocal(void *matrix, f32 angle) {
    (void)matrix;
    s_tilted = angle > 0.0f;
    return 0;
}

void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights, int32_t variation);
void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights, int32_t variation) {
    (void)resource, (void)record, (void)matrix, (void)lights, (void)variation;
    Test_Check(false, "the fake draw of an actor stops before its drawer");
}

/** Does what the game's drawer does over a paused match: it builds the transform again and then reads the lights. */
s32 Gobjinst_DrawVisibleCachedActor(void *actor, void *camera);
s32 Gobjinst_DrawVisibleCachedActor(void *actor, void *camera) {
    LevelActor *model = actor;
    (void)camera;
    if (g_gameSession.simFrozen != 0) {
        model->behavior.callback11C(model, (struct Dest *)&model->behavior);
    }
    Test_Check(s_tilted == 1, "the fighter keeps its tilt");
    Test_Check(s_owner != NULL, "the poses of the fighter have an owner");
    Test_Check(((u32)model->flags & (u32)OWN_LIGHTS) != 0u, "the pose samples no light from the level");
    Test_Check(((u32)model->flags & (u32)NO_CULL) != 0u, "the preview skips world frustum culling and match cheat scaling");
    for (int i = 0; i < 2; i++) {
        Test_Check(memcmp(&model->lighting[i], k_menu_lights, sizeof k_menu_lights) == 0, "the lights of the menu stand before the draw");
    }
    ++s_draws;
    return 0;
}

/**
 * Draws a fighter in the menus and over a paused match.
 * @return 0 when every check passed
 */
int main(void) {
    static ModelPreview fighter;
    fighter.modelLoaded = 1;
    fighter.pitchDegrees = TILT;
    fighter.sub190.behavior.callback11C = build;
    for (s32 paused = 0; paused < 2; paused++) {
        g_gameSession.simFrozen = paused;
        for (int frame = 0; frame < 3; frame++) {
            ++g_gameFrameCounter;
            memset(fighter.sub190.lighting, 1, sizeof fighter.sub190.lighting); /* what the level around it would leave */
            s_draws = s_built = 0;
            Preview_DrawModelPreview(&fighter);
            Test_Check(s_draws == 1 && s_built == 1, "one draw, and its transform is built once");
            Test_Check(s_owner == NULL, "the owner ends with the draw");
            Test_Check(g_gameSession.simFrozen == paused && g_frameElapsedTime == 0.0f, "the clock of the match is left alone");
            Test_Check(fighter.sub190.behavior.callback11C == build && g_geometryFogEffectEnabled == 1, "the actor gets its builder back");
        }
    }
    fighter.modelLoaded = 0;
    s_draws = 0;
    Preview_DrawModelPreview(&fighter);
    Test_Check(s_draws == 0, "a bay with no model draws nothing");
    return 0;
}
