/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real menu, screen, preview and simple object units over the real records: the reset of the
 * options opens every row in g_gameSettings.unlockedLevels, the chosen video mode lands in
 * g_gameSettings.resolution and the pause of the match stops the simple objects. */
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Items_ResetGameOptions(void *options);
extern void Frontend_UpdateScreenMode(void);
extern void Scene_InitPreview(Shared_World *world, s32 level);
extern void Simpinst_UpdateModelAndScale(void *object);
extern int Control_IsSnapshotActive(void);
extern float g_frameElapsedTime;

static const u32 EVERY_ROW = 0xFFFFU;

enum { PREVIEW_TICKS = 21, COUNTDOWN = 20, SCALING = 0x10 };

/** The reset of the options opens every row of the record. */
static void check_option_reset(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Items_ResetGameOptions(&g_gameSettings);
    Test_Check(((u32)g_gameSettings.unlockedLevels & EVERY_ROW) == EVERY_ROW,
               "the reset of the options opens every row");
}

/** The first choice of a video mode is saved in the record, and a mode already chosen leaves the saved one. */
static void check_video_mode(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.resolution = 9;
    g_selectionMessageStage = COUNTDOWN;
    g_frontendCurrentVideoModeIndex = -1;
    Frontend_UpdateScreenMode();
    Test_Check(g_frontendCurrentVideoModeIndex == 1, "the first choice is the high resolution mode");
    Test_Check(g_gameSettings.resolution == 1, "the first choice is saved in the record");
    g_gameSettings.resolution = 9;
    Frontend_UpdateScreenMode();
    Test_Check(g_gameSettings.resolution == 9, "a mode already chosen leaves the saved one");
}

/** The preview of a level starts from the option flags of the record. */
static void check_preview(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.unlockedLevels = 0x1234;
    g_world.previewState = 5;
    /* An active snapshot keeps the pack buffers, so the preview needs no pack. */
    g_controllerActorSnapshot.active = 1;
    Test_Check(Control_IsSnapshotActive() != 0, "the snapshot is active");
    Scene_InitPreview(&g_world, 0);
    g_controllerActorSnapshot.active = 0;
    Test_Check(g_world.previewStart == 0x1234, "the preview starts from the option flags of the record");
    Test_Check(g_world.previewState == 0 && g_world.previewTimer == PREVIEW_TICKS, "the preview starts over");
}

/** A paused match holds the growth of a simple object, and the running match goes on with it. */
static void check_pause(void)
{
    static u16 models[8];
    static PropGeometry geometry = {.kind = 1, .variant = 3, .material = 4};
    static StaticObject object;
    object.type = &geometry;
    object.flags = SCALING;
    object.scene = 77;
    g_world.modelIds = models;
    g_frameElapsedTime = 1.0f;

    g_gameSession.simFrozen = 1;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.model == 3 && object.material == 4, "a paused object keeps its model");
    Test_Check(object.scaleTime == 0.0f && object.scale == 0.0f && object.scene == 77, "a paused object does not grow");

    g_gameSession.simFrozen = 0;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.scaleTime > 0.0f && object.scale > 0.0f && object.scene == g_defaultCameraSurfaceType,
               "the object grows once the match runs");
    const f32 grown = object.scaleTime;

    g_gameSession.simFrozen = 1;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(fabsf(object.scaleTime - grown) == 0.0f, "the next pause holds the object where it was");
    g_gameSession.simFrozen = 0;
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "the engine is created");
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the cvar table registers");
    Sys_EngineBind(engine);
    check_option_reset();
    check_video_mode();
    check_preview();
    check_pause();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    (void)printf(
        "settings_menu: option reset, video mode, preview and pause hold on the records\n");
    return 0;
}
