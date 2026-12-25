/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real menu, screen, preview and simple object units over the real records: an option row opens with its bit of
 * g_gameSettings.unlockedLevels, a menu without a player edits g_gameSettings.defaults, the chosen video mode lands in
 * g_gameSettings.resolution and the pause of the match stops the simple objects. */
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern s32 Option_UpdateOptionBit0Item(TextBoundsText *item);
extern s32 Option_RefreshOptionBit1Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit2Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit3Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit4Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit5Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit6Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit7Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit8Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit9Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit10Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit11Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit12Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit13Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit14Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit15Item(struct MenuOptionLabelView *item);
extern char *Items_GetPlayerSettingsText(MenuBuildState *menu);
extern s32 Items_AdjustPlayerOption7B(void *item, MenuBuildState *menu);
extern s32 Items_AdjustPlayerOption7C(void *item, MenuBuildState *menu);
extern s32 Items_AdjustPlayerOption7D(void *item, MenuBuildState *menu);
extern s32 Items_AdjustPlayerOption7E(void *item, MenuBuildState *menu);
extern void Items_ResetGameOptions(void *options);
extern void Frontend_UpdateScreenMode(void);
extern void Scene_InitPreview(Shared_World *world, s32 level);
extern void Simpinst_UpdateModelAndScale(void *object);
extern int Control_IsSnapshotActive(void);
extern float g_frameElapsedTime;

/* The texts the rows point at. The game library holds no copy of them. */
s32 g_menuOptionBit0EnabledText, g_menuOptionBit0DisabledText, g_menuOptionBit1EnabledText, g_menuOptionBit1DisabledText;
#define ROW_TEXTS(bit) char g_menuOptionBit##bit##EnabledText[1], g_menuOptionBit##bit##DisabledText[1]
ROW_TEXTS(2);
ROW_TEXTS(3);
ROW_TEXTS(4);
ROW_TEXTS(5);
ROW_TEXTS(6);
ROW_TEXTS(7);
ROW_TEXTS(8);
ROW_TEXTS(9);
ROW_TEXTS(10);
ROW_TEXTS(11);
ROW_TEXTS(12);
ROW_TEXTS(13);
ROW_TEXTS(14);
ROW_TEXTS(15);
u8 g_sceneMaskLabelTable8[1], g_sceneMaskLabelTable0x10[1], g_sceneMaskLabelTable0x20[1];
char g_gameOptionOneFZeroText, g_gameOptionOneFOneText;
s32 g_controllerPakProbeState;

enum { ROW_OPEN = 0x01000000, ROWS = 16, PAD_RIGHT = 1, PREVIEW_TICKS = 21, COUNTDOWN = 20, SCALING = 0x10 };

/** Refreshes one option row over the real unit and tells whether it is open. */
static bool row_is_open(int bit)
{
    TextBoundsText first = {0};
    struct MenuOptionLabelView label = {0};
    switch (bit) {
    case 0: Option_UpdateOptionBit0Item(&first); return first.flags == ROW_OPEN;
    case 1: Option_RefreshOptionBit1Item(&label); break;
    case 2: Option_UpdateOptionBit2Item(&label); break;
    case 3: Option_UpdateOptionBit3Item(&label); break;
    case 4: Option_UpdateOptionBit4Item(&label); break;
    case 5: Option_UpdateOptionBit5Item(&label); break;
    case 6: Option_UpdateOptionBit6Item(&label); break;
    case 7: Option_UpdateOptionBit7Item(&label); break;
    case 8: Option_UpdateOptionBit8Item(&label); break;
    case 9: Option_UpdateOptionBit9Item(&label); break;
    case 10: Option_UpdateOptionBit10Item(&label); break;
    case 11: Option_UpdateOptionBit11Item(&label); break;
    case 12: Option_UpdateOptionBit12Item(&label); break;
    case 13: Option_UpdateOptionBit13Item(&label); break;
    case 14: Option_UpdateOptionBit14Item(&label); break;
    default: Option_UpdateOptionBit15Item(&label); break;
    }
    return label.flags == ROW_OPEN;
}

/** Each option row follows its own bit of the record, and the reset of the options opens every row. */
static void check_option_rows(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int bit = 0; bit < ROWS; ++bit) {
        g_gameSettings.unlockedLevels = (s32)(1U << (unsigned)bit);
        for (int row = 0; row < ROWS; ++row)
            Test_Check(row_is_open(row) == (row == bit), "an option row opens with its own bit of the record");
    }
    g_gameSettings.unlockedLevels = 0;
    Items_ResetGameOptions(&g_gameSettings);
    for (int row = 0; row < ROWS; ++row)
        Test_Check(row_is_open(row), "the reset of the options opens every row");
}

/** A menu without a player edits the defaults, and a menu of a player edits only the record of the player. */
static void check_player_defaults(void)
{
    static SharedPlayer player;
    static struct ControllerProfile pad;
    static MenuBuildState menu;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    pad.buttonState = PAD_RIGHT;
    menu.input = &pad;
    Shared_PlayerSettingsRecord *defaults = &g_gameSettings.defaults;

    for (int step = 1; step >= 0; --step) {
        Items_AdjustPlayerOption7B(NULL, &menu);
        Items_AdjustPlayerOption7C(NULL, &menu);
        Items_AdjustPlayerOption7D(NULL, &menu);
        Items_AdjustPlayerOption7E(NULL, &menu);
        Test_Check(defaults->profileMode == step && defaults->remap == step && defaults->pitchMode == step &&
                       defaults->aimActive == step,
                   "a menu without a player steps the defaults of the record");
    }
    Test_Check(Items_GetPlayerSettingsText(&menu) == (char *)defaults, "a menu without a player shows the defaults");

    menu.selectionPlayer = &player;
    Test_Check(Items_GetPlayerSettingsText(&menu) == (char *)defaults, "a player without a record shows the defaults");
    player.record = &g_gameSettings.playerSettings[2];
    Items_AdjustPlayerOption7B(NULL, &menu);
    Items_AdjustPlayerOption7C(NULL, &menu);
    Items_AdjustPlayerOption7D(NULL, &menu);
    Items_AdjustPlayerOption7E(NULL, &menu);
    Test_Check(player.record->profileMode == 1 && player.record->remap == 1 && player.record->pitchMode == 1 &&
                   player.record->aimActive == 1,
               "the menu of a player steps the record of the player");
    Test_Check(defaults->profileMode == 0 && defaults->remap == 0 && defaults->pitchMode == 0 && defaults->aimActive == 0,
               "the menu of a player leaves the defaults");
    Test_Check(Items_GetPlayerSettingsText(&menu) == (char *)player.record, "the menu of a player shows its record");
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

    g_gameSession.clockPaused = 1;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.model == 3 && object.material == 4, "a paused object keeps its model");
    Test_Check(object.scaleTime == 0.0f && object.scale == 0.0f && object.scene == 77, "a paused object does not grow");

    g_gameSession.clockPaused = 0;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(object.scaleTime > 0.0f && object.scale > 0.0f && object.scene == g_defaultCameraSurfaceType,
               "the object grows once the match runs");
    const f32 grown = object.scaleTime;

    g_gameSession.clockPaused = 1;
    Simpinst_UpdateModelAndScale(&object);
    Test_Check(fabsf(object.scaleTime - grown) == 0.0f, "the next pause holds the object where it was");
    g_gameSession.clockPaused = 0;
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "the engine is created");
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the cvar table registers");
    Sys_EngineBind(engine);
    check_option_rows();
    check_player_defaults();
    check_video_mode();
    check_preview();
    check_pause();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    (void)printf("settings_menu: rows, defaults, video mode, preview and pause hold on the records\n");
    return 0;
}
