/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Bounds and edge checks of the menu router, the row actions and the item units. The defects these
 * guard against are a row id that overflows on the way to a row number and a default player name
 * left without its terminator.
 */
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/CHEATS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/screens/select_corners.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#include "../test_check.h"

/** Takes the actions of the page of a content pack, which no check here sends. */
int PackScreen_Action(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

extern void Items_SetDefaultPlayerName(unsigned char *record);
extern void Batch_InitEntryBatch(void *batch, int *entries, int count);
extern void Pools_InitializeGameplayCamera(GameplayCamera *camera);
extern void Menu_SetOptionsSceneSelection(int key);
extern void Scene_CopySimpleModelHeader(void *level, void *buffer, int name);

/* The game state the units read. */
Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
f32 g_cameraFramingTransitionTimer;
f32 g_cameraAspectRatios[2] = {1.0f, 4.0f / 3.0f};
void *g_cinemaSequenceState;
_Alignas(16) unsigned char g_combinedControllerProfile[4096];

/* The screen stack. */
static int s_open[8];
static int s_depth;
static int s_world;

int UI_ScreenOpen(int owner) {
    if (s_depth >= 8) {
        return MOTECH_ERR_INVALID;
    }
    s_open[s_depth++] = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    for (int i = s_depth - 1; i >= 0; i--) {
        if (s_open[i] == owner) {
            memmove(&s_open[i], &s_open[i + 1], (size_t)(s_depth - i - 1) * sizeof s_open[0]);
            s_depth--;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)how;
    s_depth = 0;
    return UI_ScreenOpen(owner);
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && s_depth > 0 ? s_open[s_depth - 1] : -1;
}

void UI_SceneSetWorld(bool world) {
    s_world = world;
}

bool G_MatchPaused(void) {
    return false;
}

/* The slices the router hands to. Only the title and player slices are real. */
int G_MenuPauseAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_PauseMatchupAction(const MwuiAction *action) {
    (void)action;
    return TRIALS_OWNER_MATCHUP;
}
int G_MenuOptionsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuSelectAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuMatchAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuPlayerFlowAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuTrialsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
static int s_maps_closed;
void G_TrialsMapClosed(void) {
    s_maps_closed++;
}
int G_MenuHonorsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int Honors_Fighter(void) {
    return 1;
}
int G_MenuResultsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuPakAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuContentAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* The player pages. */
static int s_adjusted_row = -1;
static int s_pad_turn;
static bool s_applies;

void Players_PageEnter(bool in_match) {
    (void)in_match;
}
int Players_DeviceSeat(void) {
    return 0;
}
void Players_PadTurn(int delta) {
    s_pad_turn = delta;
}
bool Players_PadApply(void) {
    return s_applies;
}
void Players_PlayerTurn(int owner, int delta) {
    (void)owner;
    (void)delta;
}
int Players_PlugTurn(void) {
    return MOTECH_OK;
}
int Players_InputTurn(int delta) {
    (void)delta;
    return MOTECH_OK;
}
void Players_InputsRefresh(void) {}
int Players_VibrationTest(void) {
    return MOTECH_OK;
}
int Players_DeviceRows(void) {
    return 4;
}
bool Players_DeviceAdjust(int row, int delta) {
    (void)delta;
    s_adjusted_row = row;
    return true;
}
void Players_CategoryTurn(int delta) {
    (void)delta;
}
void Players_PadTabTurn(void) {
}
bool Players_Capturing(void) {
    return false;
}
bool Players_CaptureCell(int row, int slot) {
    return row >= 0 && row < 4 && slot >= 0 && slot < PLAYERS_SLOTS;
}
void Players_CaptureCancel(void) {}
bool UI_BindingReset(void) {
    return true;
}
const char *UI_BindingError(void) {
    return "";
}

/* The title page. */
void Frontend_EnsureStatsProfile(void) {}
void Frontend_ResetPlayedLevels(void) {}
int Frontend_HasPlayedLevels(void) {
    return 0;
}
int Frontend_BeginModeFade(int target) {
    (void)target;
    return 0;
}
int Frontend_EndTitleFade(void) {
    return 0;
}
void G_BootPress(void) {}
int G_MenuOpenCharacterSelect(void) {
    return MOTECH_OK;
}
int G_MenuContinueTrials(void) {
    return MOTECH_OK;
}
int G_PlayerFlowProfiles(void) {
    return MOTECH_OK;
}
void G_PlayerFlowTick(double seconds) {
    (void)seconds;
}
bool menu_sweep_start(MenuCover cover, MenuSweep sweep) {
    (void)cover;
    (void)sweep;
    return false;
}
MenuSweepStage menu_sweep_step(MenuCover cover, double seconds) {
    (void)cover;
    (void)seconds;
    return MENU_SWEEP_IDLE;
}
void menu_sweep_reset(MenuCover cover) {
    (void)cover;
}
MenuSweepStage menu_sweep_stage(MenuCover cover) {
    (void)cover;
    return MENU_SWEEP_IDLE;
}
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    (void)voice;
    return MOTECH_OK;
}

/* The rule toggles of the pause pages. */
static int s_cheat_calls;

int Cheat_Locked(int i) {
    Test_Check(i >= 0 && i < PAUSE_CHEAT_COUNT, "a cheat index stays in the table");
    s_cheat_calls++;
    return 0;
}
int Cheat_IsOn(int i) {
    (void)i;
    return 0;
}
void Cheat_Set(int i, int on) {
    (void)i;
    (void)on;
}
void Random_SetMenuChoiceResult(s32 result) {
    (void)result;
}

/* The default names, as the game's resident data holds them. */
void *g_defaultPlayerNameOne = "player 1";
void *g_defaultPlayerNameTwo = "player 2";
void *g_defaultPlayerNameThree = "player 3";
void *g_defaultPlayerNameFour = "player 4";

/* The camera and entry set up. */
static int s_identities;
void Graphu64_IdentityMatrix(void *matrix) {
    (void)matrix;
    s_identities++;
}
void Map_ResetFramePool(void *batch) {
    (void)batch;
}
void Sky_InitializeLensFlareState(GameplayCamera *camera) {
    (void)camera;
}
void Gsky_SetGameplayMode(void *camera, short mode) {
    (void)camera;
    (void)mode;
}
void Gsky_ResetFadeState(void *camera) {
    (void)camera;
}
void Gsky_InitializeMessageEntryPool(void *camera) {
    (void)camera;
}
void Menu_InitMenuMessageList(void *list) {
    (void)list;
}
void List_InitializeIntrusive(void *list, s32 next, s32 previous) {
    (void)list;
    (void)next;
    (void)previous;
}

/* The scene. */
static int s_scene_selects;
static jmp_buf s_fatal;
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_fatal, 1);
}
s32 Track_RequestTrackByKey(s32 key) {
    return key;
}
s32 Cache_GetResourceActivityState(void) {
    return 1;
}
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}
void Scene_SetSelection(void *world, int selection, int flags) {
    (void)world;
    (void)selection;
    (void)flags;
    s_scene_selects++;
}
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) {
    (void)world;
    (void)id;
    return -1;
}

/* A missing model loads nothing, so reaching one of these is a failure. */
int g_constructMapObjectIndex, g_constructMapSimpModelsIndex, g_constructMapSimpleModel;
void Scene_GetIndexedModelResource(void) {
    abort();
}
void GetDirectoryEntry(void) {
    abort();
}
void LocatePackSection(void) {
    abort();
}
void Geometry_ModelKeyRegister(void) {
    abort();
}
void Geometry_ExpandModelWithSentinel(void) {
    abort();
}
void Cache_RequestResource(void) {
    abort();
}
void Cache_RequestWordCountedResource(void) {
    abort();
}
void Cache_ReleaseResource(void) {
    abort();
}

/* No options page is bound, so no preset finds a row. */
const OptRow *Options_RowFind(const char *cvar) {
    (void)cvar;
    return nullptr;
}
float Options_RowLevel(const OptRow *row) {
    (void)row;
    return 0.0f;
}
int Options_RowIndex(const OptRow *row) {
    (void)row;
    return -1;
}

/* The placement of a turning model. */
static int s_placements;
s32 Frontend_InitModelPreviewTransform(void *preview, s32 model, CVector3 scale,
                                       CVector3 position) {
    (void)preview;
    (void)model;
    (void)scale;
    (void)position;
    s_placements++;
    return 0;
}
void Frontend_SetPreviewRotation(MenuModelItem *item, CVector3 rotation) {
    (void)item;
    (void)rotation;
}
void Frontend_SetPreviewRotationSpeed(MenuModelItem *item, CVector3 speed) {
    (void)item;
    (void)speed;
}

static void check_default_names(void) {
    Shared_PlayerSettingsRecord record;

    for (int controller = -1; controller <= COM_SEAT_MAX; controller++) {
        memset(&record, 0xAA, sizeof record);
        record.slot = (u8)controller;
        Items_SetDefaultPlayerName((unsigned char *)&record);
        const bool untouched = controller >= 4;
        Test_Check(record.name[8] == (untouched ? 0xAA : 0),
                   "a default name ends inside its nine bytes");
        Test_Check(record.counted == 0xAA && record.selection == 0xAA,
                   "a default name writes only the name");
    }
}

static void check_row_ids(void) {
    static const int ids[] = {INT_MIN, INT_MIN + 1, -1, 0, INT_MAX};

    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = ids[i]};
        s_adjusted_row = -1;
        Test_Check(G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &press) == MOTECH_ERR_NOT_FOUND,
                   "a device row id outside the page is refused");
        Test_Check(s_adjusted_row == -1, "a refused device row turns nothing");
        Test_Check(G_MenuAction(TITLE_OWNER_PAIR, &press) == MOTECH_ERR_INVALID,
                   "a paired choice id outside is refused");
    }
    const MwuiAction row = {.kind = MWUI_ACT_ACTIVATE, .id = PLAYERS_ID_ROW_FIRST + 3};
    Test_Check(G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &row) == MOTECH_OK && s_adjusted_row == 3,
               "the last row turns");
}

/* The top row turns the controller by one either way, and a refused copy of the settings is no success. */
static void check_controller_rows(void) {
    MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = PLAYERS_ID_PAD, .delta = -3};
    (void)G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &turn);
    Test_Check(s_pad_turn == -1, "left turns to the controller before");
    turn.delta = 3;
    (void)G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &turn);
    Test_Check(s_pad_turn == 1, "right turns to the next controller");
    const MwuiAction apply = {.kind = MWUI_ACT_ACTIVATE, .id = PLAYERS_ID_APPLY};
    s_applies = true;
    Test_Check(G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &apply) == MOTECH_OK, "the settings are copied");
    s_applies = false;
    Test_Check(G_MenuAction(PLAYERS_SCREEN_GAMEPAD, &apply) == MOTECH_ERR_INVALID, "a refused copy is told");
}

static void check_router(void) {
    const MwuiAction none = {.kind = MWUI_ACT_NONE};

    Test_Check(G_MenuAction(3, nullptr) == MOTECH_ERR_INVALID, "a null action is refused");
    Test_Check(G_MenuAction(-1, &none) == MOTECH_ERR_NOT_FOUND, "a negative owner has no slice");
    Test_Check(G_MenuAction(INT_MAX, &none) == MOTECH_ERR_NOT_FOUND,
               "an unknown owner has no slice");
    Test_Check(G_MenuAction(HEADCOUNT_SCREEN, &none) == HEADCOUNT_SCREEN,
               "both screens that count the players go to the player flow");
    s_depth = 0;
    Test_Check(UI_ScreenOpen(5) == MOTECH_OK && UI_ScreenOpen(20022) == MOTECH_OK,
               "two screens open");
    G_FrontendRequestClose();
    G_FrontendRequestClose();
    Test_Check(!G_FrontendActive(), "closing the frontend again is harmless");
    G_MenuClosed(-1);
    Test_Check(s_world == 0, "no screen leaves no world behind the menu");
    Test_Check(s_maps_closed == 0, "no map was left");
    G_MenuClosed(10);
    G_MenuClosed(15);
    G_MenuClosed(20020);
    Test_Check(s_maps_closed == 2, "each of the two maps of the Trials forgets its stage and its drawer as it closes");

    const MwuiAction below = {.kind = MWUI_ACT_ACTIVATE, .id = INT_MIN};
    const MwuiAction above = {.kind = MWUI_ACT_ADJUST, .id = INT_MAX, .delta = INT_MIN};
    Test_Check(G_PauseRulesAction(&below) == MOTECH_OK && G_PauseRulesAction(&above) == MOTECH_OK &&
                   s_cheat_calls == 0,
               "a rule row outside the table touches no cheat");
    Test_Check(G_PauseRulesAction(nullptr) == MOTECH_ERR_INVALID, "a null rule action is refused");
}

/** The pages of the old menus are gone, and nothing takes their place. */
static void check_dead_pages(void) {
    static const int gone[] = {4, 6, 11, 13, 28, 20027, 20029, 20030, 20034, 20045, 20050};
    const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = 1};
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++)
        Test_Check(G_MenuAction(gone[i], &press) == MOTECH_ERR_NOT_FOUND, "an old page has no slice");
}

static void check_item_units(void) {
    _Alignas(16) static unsigned char batch[256];
    s_identities = 0;
    Batch_InitEntryBatch(batch, nullptr, 0);
    Batch_InitEntryBatch(batch, nullptr, INT_MIN);
    Test_Check(s_identities == 0, "an empty batch builds no matrix");

    static const int widths[] = {0, 1, 419, 1337, 16383, 16384, INT_MAX};
    static GameplayCamera camera;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
        g_hudReferenceViewportWidth = widths[i];
        Pools_InitializeGameplayCamera(&camera);
        Test_Check(camera.viewports[1].vscale[0] == (widths[i] > 16383 ? 32767 : widths[i] * 2),
                   "a wide viewport saturates its 16 bit word");
    }
}

/** Asks for the scene of a track. @return True when the game stops instead. */
static bool scene_stops(int key) {
    if (setjmp(s_fatal) != 0) {
        return true;
    }
    Menu_SetOptionsSceneSelection(key);
    return false;
}

static void check_scene_units(void) {
    /* The session is zeroed, so no camera is in the world. */
    Test_Check(scene_stops(601) && s_scene_selects == 0, "a track with no camera stops the game and loads no scene");
    static GameplayCamera camera;
    static Shared_MenuContext track = {.loopBounds = {1, 66, 79, 18, 128}};
    g_cinemaSequenceState = &track;
    g_gameSession.players->active.head = &camera;
    Test_Check(!scene_stops(601) && s_scene_selects == 1, "a camera flies the track and its scene loads");
    Test_Check(camera.viewWidth == 66.0f && camera.viewHeight == 79.0f && camera.viewLeft == 18.0f && camera.viewTop == 128.0f,
               "in the box of the sequence");
    g_gameSession.players->active.head = nullptr;

    u32 header[7] = {1, 1, 1, 1, 1, 1, 1};
    Scene_CopySimpleModelHeader(&g_world, header, -1);
    Test_Check(header[2] == 0 && header[3] == 1, "a missing model clears only its shape word");

    static MenuModelItem item;
    Menu_PlaceLoadoutItem(nullptr, 0);
    Menu_PlaceLoadoutItem(&item, -1);
    Menu_PlaceLoadoutItem(&item, SELECT_HANDS);
    Menu_PlaceLoadoutItem(&item, INT_MIN);
    Test_Check(s_placements == 0, "a seat outside the eight places nothing");
    Menu_PlaceLoadoutItem(&item, SELECT_HANDS - 1);
    Test_Check(s_placements == 1, "the last seat places its item");
}

/* Runs every check, or only the one named by the first argument. */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } checks[] = {{"names", check_default_names}, {"rows", check_row_ids},
                  {"router", check_router},       {"dead", check_dead_pages},
                  {"items", check_item_units},    {"scene", check_scene_units},
                  {"controllers", check_controller_rows}};
    int ran = 0;

    for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        if (argc < 2 || strcmp(argv[1], checks[i].name) == 0) {
            checks[i].run();
            ran++;
        }
    }
    Test_Check(ran > 0, "the named check exists");
    return 0;
}
