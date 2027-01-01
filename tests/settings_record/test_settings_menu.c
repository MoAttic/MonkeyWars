/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real menu, screen, preview and simple object units over the real records: the reset of the
 * options opens every row in g_gameSettings.unlockedLevels, the chosen video mode lands in
 * g_gameSettings.resolution and the pause of the match stops the simple objects. */
#include "CINEMA/CINEMA.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/SCREEN.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Items_ResetGameOptions(Shared_Game *game);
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

/** The reset seats character 0 in every record, and a default name lands in the name of its own seat. */
static void check_player_reset(void) {
    static const char *const names[] = {"player 1", "player 2", "player 3", "player 4"};
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Items_ResetGameOptions(&g_gameSettings);
    Test_Check(g_gameSettings.defaults.character == 0, "the default record holds character 0");
    Test_Check(g_gameSettings.defaults.enabled == 1, "the default record is in play");
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        Test_Check(seat->character == 0 && seat->slot == i && seat->enabled == 0, "a seat is reset in its own record");
        Test_Check(i >= (int)(sizeof names / sizeof names[0]) || strcmp((const char *)seat->name, names[i]) == 0,
                   "the seat of a controller has its default name");
    }
    Test_Check(g_gameSettings.laps == 10 && g_gameSettings.players == 10 && g_gameSettings.trialOther == 10 &&
                   g_gameSettings.trialScore == 10,
               "the reset gives every limit of a match");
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

/** Tells whether the camera and the record of the sequence both have a viewport. */
static bool shows_in(const GameplayCamera *camera, int width, int height, int left, int top)
{
    const Shared_MenuContext *record = g_cinemaSequenceState;
    const s32 *kept = &record->loopBounds[1];
    const bool recorded = kept[0] == width && kept[1] == height && kept[2] == left && kept[3] == top;
    const bool sized = camera->viewWidth == (f32)width && camera->viewHeight == (f32)height;
    return recorded && sized && camera->viewLeft == (f32)left && camera->viewTop == (f32)top;
}

/** A camera sequence keeps its share of the screen when the video mode changes the reference screen under it. */
static void check_sequence_viewport(void)
{
    enum { MENU, MATCH };
    static GameplayCamera camera;
    Shared_MenuContext *record = g_cinemaSequenceState;
    g_gameSession.players->active.head = &camera;
    record->sequenceStarted = 1;

    Frontend_ApplyScreenModeValue(MATCH);
    Cinema_ResetViewport();
    Frontend_ApplyScreenModeValue(MENU);
    Test_Check(shows_in(&camera, 284, 222, 0, 0), "a flight over the whole screen fills the smaller one");
    Frontend_ApplyScreenModeValue(MATCH);
    Test_Check(shows_in(&camera, 480, 360, 0, 0), "and the larger one");

    Cinema_SetViewport(120, 60, 240, 180);
    Frontend_ApplyScreenModeValue(MATCH);
    Test_Check(shows_in(&camera, 120, 60, 240, 180), "the same mode again moves no window");
    Frontend_ApplyScreenModeValue(MENU);
    Test_Check(shows_in(&camera, 71, 37, 142, 111), "a flight in a window keeps its share of the screen");

    Frontend_ApplyScreenModeValue(MATCH);
    Cinema_SetViewport(480, 360, 0, 0);
    Cinema_SuspendViewport();
    Frontend_ApplyScreenModeValue(MENU);
    Test_Check(shows_in(&camera, 1, 1, 284, 222), "a covered flight stays off the screen");
    Cinema_ResumeViewport();
    Test_Check(shows_in(&camera, 284, 222, 0, 0), "and comes back over the whole of it");

    record->sequenceStarted = 0;
    g_gameSession.players->active.head = nullptr;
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
    check_player_reset();
    check_video_mode();
    check_sequence_viewport();
    check_preview();
    check_pause();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    (void)printf(
        "settings_menu: option reset, video mode, preview and pause hold on the records\n");
    return 0;
}
