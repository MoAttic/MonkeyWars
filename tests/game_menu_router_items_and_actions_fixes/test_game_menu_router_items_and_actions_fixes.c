/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Bounds and edge checks of the menu router, the row actions and the item units. The defects these
 * guard against are a row id that overflows on the way to a row number, a saved option wider than
 * the two columns its line has for it, and a default player name left without its terminator.
 */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/CHEATS.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#include "../test_check.h"

extern int Items_FormatPackedGameOption(void *field);
extern void Items_SetDefaultPlayerName(unsigned char *record);
extern int Items_CycleSceneMask(void);
extern int Option_ToggleOptionBit1(void);
extern int Option_ToggleOptionBit15(void);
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
int G_MenuTrialsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuResultsAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int G_MenuPakAction(int owner, const MwuiAction *action) {
    (void)action;
    return owner;
}
int Expansions_Action(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* The player pages. */
static int s_adjusted_row = -1;

void Players_PageEnter(bool in_match) {
    (void)in_match;
}
int Players_Player(void) {
    return 0;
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
void Players_DeviceTurn(void) {}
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
int TitleWhoosh_Start(TitleExit exit) {
    (void)exit;
    return 0;
}
void TitleWhoosh_Reset(void) {}
TitleWhooshPhase TitleWhoosh_Phase(void) {
    return TITLE_WHOOSH_IDLE;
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

/* The packed option line. The line stands in a buffer with bytes after it that no format may touch.
 */
enum { LINE_CHARS = 9, LINE_BYTES = 32 };
static char s_line[LINE_BYTES];
char *g_packedGameOptionValueText[1] = {s_line};
void *g_packedGameOptionZeroText[1];
void *g_packedGameOptionSixteenText[1];
const unsigned char g_fmtDec2Pad[5] = "%02d";

s32 Menu_CountLineChars(void *field) {
    (void)field;
    return LINE_CHARS;
}
void Defs_FormatIntegerValue(char *buffer, const char *format, s32 value) {
    (void)snprintf(buffer, 32, format, value);
}

/* The default names, as the game's resident data holds them. */
void *g_defaultPlayerNameOne = "player 1";
void *g_defaultPlayerNameTwo = "player 2";
void *g_defaultPlayerNameThree = "player 3";
void *g_defaultPlayerNameFour = "player 4";

/* Input for the scene mask row. */
static int s_left, s_right;
int Control_IsLeftPressed(struct ControllerProfile *profile) {
    (void)profile;
    return s_left;
}
int Control_IsRightPressed(struct ControllerProfile *profile) {
    (void)profile;
    return s_right;
}
unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile) {
    (void)profile;
    return 0;
}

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

/* No options page is bound, so a level that passed the range check would find no row. */
const OptPage *Options_PageFind(int owner) {
    (void)owner;
    return nullptr;
}
int Options_RowSetLevel(const OptRow *row, float level) {
    (void)row;
    (void)level;
    return MOTECH_ERR_NOT_FOUND;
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

static void check_packed_option_line(void) {
    static const unsigned values[] = {1, 99, 100, 999, 4095};
    _Alignas(16) static unsigned char field[256];

    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        memset(s_line, 0x5A, sizeof s_line);
        memcpy(s_line, "OPTION 00", LINE_CHARS + 1);
        g_gameSettings.packedOptions = (u16)(values[i] << 4u);
        (void)Items_FormatPackedGameOption(field);
        for (int at = LINE_CHARS + 1; at < LINE_BYTES; at++) {
            Test_Check(s_line[at] == 0x5A, "a packed option leaves the bytes after its line alone");
        }
        Test_Check(s_line[LINE_CHARS] == '\0', "a packed option line keeps its length");
    }
    Test_Check(strcmp(s_line, "OPTION 99") == 0,
               "a value too wide for the line shows as the largest that fits");
}

static void check_default_names(void) {
    CPlayerOptions record;

    for (int controller = -1; controller <= COM_SEAT_MAX; controller++) {
        memset(&record, 0xAA, sizeof record);
        record.controller = (s8)controller;
        Items_SetDefaultPlayerName((unsigned char *)&record);
        const bool untouched = controller >= 4;
        Test_Check(record.name[sizeof record.name - 1] == (untouched ? 0xAA : 0),
                   "a default name ends inside its nine bytes");
        Test_Check(record.statsChanged == 0xAA && record.handicap == 0xAA,
                   "a default name writes only the name");
    }
}

static void check_row_ids(void) {
    static const int ids[] = {INT_MIN, INT_MIN + 1, -1, 0, INT_MAX};

    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = ids[i]};
        s_adjusted_row = -1;
        Test_Check(G_MenuAction(PLAYERS_SCREEN_DEVICES, &press) == MOTECH_ERR_NOT_FOUND,
                   "a device row id outside the page is refused");
        Test_Check(s_adjusted_row == -1, "a refused device row turns nothing");
        Test_Check(G_MenuAction(TITLE_OWNER_SIX, &press) == MOTECH_ERR_INVALID,
                   "a six choice id outside is refused");
    }
    const MwuiAction row = {.kind = MWUI_ACT_ACTIVATE, .id = PLAYERS_ID_ROW_FIRST + 3};
    Test_Check(G_MenuAction(PLAYERS_SCREEN_DEVICES, &row) == MOTECH_OK && s_adjusted_row == 3,
               "the last row turns");
}

static void check_router(void) {
    const MwuiAction none = {.kind = MWUI_ACT_NONE};

    Test_Check(G_MenuAction(3, nullptr) == MOTECH_ERR_INVALID, "a null action is refused");
    Test_Check(G_MenuAction(-1, &none) == MOTECH_ERR_NOT_FOUND, "a negative owner has no slice");
    Test_Check(G_MenuAction(INT_MAX, &none) == MOTECH_ERR_NOT_FOUND,
               "an unknown owner has no slice");
    s_depth = 0;
    Test_Check(UI_ScreenOpen(5) == MOTECH_OK && UI_ScreenOpen(20022) == MOTECH_OK,
               "two screens open");
    G_FrontendRequestClose();
    G_FrontendRequestClose();
    Test_Check(!G_FrontendActive(), "closing the frontend again is harmless");
    G_MenuClosed(-1);
    Test_Check(s_world == 0, "no screen leaves no world behind the menu");

    const MwuiAction below = {.kind = MWUI_ACT_ACTIVATE, .id = INT_MIN};
    const MwuiAction above = {.kind = MWUI_ACT_ADJUST, .id = INT_MAX, .delta = INT_MIN};
    Test_Check(G_PauseRulesAction(&below) == MOTECH_OK && G_PauseRulesAction(&above) == MOTECH_OK &&
                   s_cheat_calls == 0,
               "a rule row outside the table touches no cheat");
    Test_Check(G_PauseRulesAction(nullptr) == MOTECH_ERR_INVALID, "a null rule action is refused");
    static const float levels[] = {NAN, INFINITY, -INFINITY, -0.5f, 1.5f};
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; i++) {
        Test_Check(G_PauseCompactSetLevel(PAUSE_ROW_GAMMA, levels[i]) == MOTECH_ERR_INVALID,
                   "a bad level is refused");
    }
}

static void check_item_units(void) {
    g_gameSettings.flags = 0;
    (void)Option_ToggleOptionBit1();
    (void)Option_ToggleOptionBit15();
    Test_Check(g_gameSettings.flags == 0x8002u, "a toggle row flips its own bit");

    s_left = 1;
    s_right = 0;
    g_gameSettings.sceneMask = 8;
    (void)Items_CycleSceneMask();
    Test_Check(g_gameSettings.sceneMask == 32, "the scene mask wraps to the left");
    s_left = 0;
    s_right = 1;
    (void)Items_CycleSceneMask();
    Test_Check(g_gameSettings.sceneMask == 8, "the scene mask wraps to the right");
    g_gameSettings.sceneMask = 0xFFFFFFFFu;
    (void)Items_CycleSceneMask();
    Test_Check(g_gameSettings.sceneMask == 0xFFFFFFFFu, "an unknown scene mask stays");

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

static void check_scene_units(void) {
    /* The session is zeroed, so no actor pool is open. */
    Menu_SetOptionsSceneSelection(INT_MAX);
    Test_Check(s_scene_selects == 0, "no camera aims at no scene");

    u32 header[7] = {1, 1, 1, 1, 1, 1, 1};
    Scene_CopySimpleModelHeader(&g_world, header, -1);
    Test_Check(header[2] == 0 && header[3] == 1, "a missing model clears only its shape word");

    static MenuModelItem item;
    Menu_PlaceLoadoutItem(nullptr, 0);
    Menu_PlaceLoadoutItem(&item, -1);
    Menu_PlaceLoadoutItem(&item, 4);
    Menu_PlaceLoadoutItem(&item, INT_MIN);
    Test_Check(s_placements == 0, "a seat outside the four places nothing");
    Menu_PlaceLoadoutItem(&item, 3);
    Test_Check(s_placements == 1, "the last seat places its item");
}

/* Runs every check, or only the one named by the first argument. */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } checks[] = {{"packed", check_packed_option_line},
                  {"names", check_default_names},
                  {"rows", check_row_ids},
                  {"router", check_router},
                  {"items", check_item_units},
                  {"scene", check_scene_units}};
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
