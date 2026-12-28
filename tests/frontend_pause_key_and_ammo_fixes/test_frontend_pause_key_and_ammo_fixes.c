/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Edge cases of the pause bay actions, the roster lookups, the resident event dispatch and the
 * ammunition tables.
 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "include_asm.h"
#include "motech/status.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

#include "test_check.h"

s32 Frontend_DispatchResidentActorTableEvent(ActorDefinitionHeader *actor, s32 event, s32 eventArg2,
                                             s32 eventArg3, s32 eventArg4);
s32 Key_FindKeyIndex(s32 character);
s32 Key_FindCharacterPreviewRow(s32 key);
s32 Key_GetCharacterPreviewModel(s32 key);

Shared_Game g_gameSettings;
Shared_World g_world;
GameSession g_gameSession;

/* ---- the units the pause actions call ---- */

static int s_calls;        /* every call that changes something outside the pause unit */
static int s_opened;       /* the last screen opened */
static int s_close_answer; /* what closing a screen answers */

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fputs(format, stderr);
    exit(EXIT_FAILURE);
}

int UI_Options_GetPauseLoadout(const struct Shared_PlayerSettingsRecord *record, int *weapons_out,
                               int max_weapons) {
    (void)record;
    (void)weapons_out;
    (void)max_weapons;
    return 0;
}

/** The fighter in the pause bay is a picture, which no check here reads. */
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record);
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record) {
    (void)record;
}

/** The sweep ends at once: what it leads to runs. */
int G_PauseSweep(MenuGo go, PauseArrival *arrival) {
    (void)go;
    return arrival();
}

void G_PauseHoldBlack(void) {}

/** The sweep ends at once: the page it leads to opens. */
int G_PauseSweepTo(int page) {
    return UI_ScreenOpen(page);
}

int S_GameplayHold(bool held) {
    (void)held;
    s_calls++;
    return MOTECH_OK;
}

int IN_Rumble(int player, float strength, uint32_t milliseconds) {
    (void)player;
    (void)strength;
    (void)milliseconds;
    return MOTECH_OK;
}

void G_MusicPlay(uint32_t track) {
    (void)track;
    s_calls++;
}

int UI_ScreenOpen(int owner) {
    s_opened = owner;
    s_calls++;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    (void)owner;
    s_calls++;
    return s_close_answer;
}

void Frontend_RequestScreenMode(s32 value) {
    (void)value;
    s_calls++;
}

int Frontend_ShuffleQuickmatch(void);
int Frontend_ShuffleQuickmatch(void) {
    s_calls++;
    return 1;
}

int Menu_IsQuickmatchMatch(void) {
    return 0;
}

s32 ScenarioSetup_IsCupSelected(void) {
    return 0;
}

s32 ScenarioSetup_StartRandomCupStage(void);
s32 ScenarioSetup_StartRandomCupStage(void) {
    s_calls++;
    return 0;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    s_calls++;
}

void Scene_LoadLevelResources(void *world, s32 level, s32 flags);
void Scene_LoadLevelResources(void *world, s32 level, s32 flags) {
    (void)world;
    (void)level;
    (void)flags;
    s_calls++;
}

void Pools_ResetActorPools(void *pools, s32 keep);
void Pools_ResetActorPools(void *pools, s32 keep) {
    (void)pools;
    (void)keep;
}

void Player_InitializePlayerPool(void *pool, s32 first, s32 second);
void Player_InitializePlayerPool(void *pool, s32 first, s32 second) {
    (void)pool;
    (void)first;
    (void)second;
}

s32 Cache_GetResourceActivityState(void);
s32 Cache_GetResourceActivityState(void) {
    return 1;
}

void Cache_SetResourceActivityState(unsigned int state);
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

void Control_SaveControllerSetup(void);
void Control_SaveControllerSetup(void) {}

void Control_RestoreControllerSetup(void);
void Control_RestoreControllerSetup(void) {}

void G_FrontendSetModeOne(int flag) {
    (void)flag;
}

int Menu_ResolveMatchExitScreen(int screen) {
    return screen;
}

int G_PauseMatchAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

int G_PauseRulesAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

int G_PauseStartAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_OK;
}

/* ---- pause actions ---- */

/**
 * Sends one action to a screen of a paused match, with the call count cleared first.
 * @return The status of G_MenuPauseAction.
 */
static int act(int owner, MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    G_PauseReason(MOTECH_PAUSE_MENU, true);
    s_calls = 0;
    s_opened = -1;
    return G_MenuPauseAction(owner, &action);
}

/** No action, a screen of another slice, a row that is not there and a kind that is not an
 * activation do nothing. */
static void pause_refuses_what_it_does_not_own(void) {
    static const int foreign[] = {INT_MIN, -1, 0, 2, 3, PAUSE_PAGE_OPTIONS, INT_MAX};
    static const int rows[] = {INT_MIN, -1, 0, PAUSE_ROW_RESUME - 1, PAUSE_ROW_QUIT + 1, INT_MAX};
    static const int owners[] = {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP};
    s_calls = 0;
    Test_Check(G_MenuPauseAction(PAUSE_SCREEN_ROOT, nullptr) == MOTECH_ERR_INVALID && s_calls == 0,
               "no action is refused");
    for (size_t i = 0; i < sizeof foreign / sizeof foreign[0]; i++) {
        Test_Check(act(foreign[i], MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_ERR_NOT_FOUND &&
                       s_calls == 0,
                   "a screen of another slice is refused");
    }
    for (size_t o = 0; o < sizeof owners / sizeof owners[0]; o++) {
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
            Test_Check(act(owners[o], MWUI_ACT_ACTIVATE, rows[i]) == MOTECH_OK && s_calls == 0 &&
                           G_MatchPaused(),
                       "a row that is not there does nothing");
        }
        Test_Check(act(owners[o], (MwuiActionKind)-1, PAUSE_ROW_YES) == MOTECH_OK && s_calls == 0 &&
                       G_MatchPaused(),
                   "a kind that is no activation does nothing");
    }
    /* A confirmation row sent to the root, or a root row sent to a confirmation, is a row that is
     * not there. */
    Test_Check(act(PAUSE_SCREEN_ROOT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_OK &&
                   s_calls == 0,
               "the root has no yes row");
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_QUIT) == MOTECH_OK &&
                   s_calls == 0,
               "a confirmation has no quit row");
}

/** Every game mode, known or not, quits to a screen. A screen that is not open is fine and another
 * refusal stops it. */
static void pause_quits_from_any_mode(void) {
    static const struct {
        int mode, screen;
    } exits[] = {{0, PAUSE_EXIT_MULTIPLAYER_SETUP}, {1, PAUSE_EXIT_TRIAL_CATALOG},
                 {2, PAUSE_EXIT_TRIAL_MAP},         {3, PAUSE_EXIT_TRIAL_CATALOG},
                 {4, PAUSE_EXIT_TRIAL_CATALOG},     {5, PAUSE_EXIT_MULTIPLAYER_SETUP},
                 {-1, PAUSE_EXIT_MULTIPLAYER_SETUP}};
    s_close_answer = MOTECH_ERR_NOT_FOUND;
    for (size_t i = 0; i < sizeof exits / sizeof exits[0]; i++) {
        g_gameSettings.controllerMode = exits[i].mode;
        Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_OK &&
                       s_opened == exits[i].screen && !G_MatchPaused(),
                   "a quit leaves for the screen of its mode");
    }
    s_close_answer = MOTECH_ERR_NOMEM;
    Test_Check(act(PAUSE_SCREEN_QUIT, MWUI_ACT_ACTIVATE, PAUSE_ROW_YES) == MOTECH_ERR_NOMEM &&
                   s_opened == -1,
               "a screen that will not close stops the exit and reports why");
    s_close_answer = MOTECH_OK;
}

/* ---- roster lookups ---- */

enum { ROSTER = 17, FIRST_KEY = 128 };

CharacterRosterRow g_frontendKeyEntries[ROSTER];

/** Every key and character of the roster is found, and anything outside it answers row 0 or no
 * model. */
static void roster_lookups_stay_in_the_table(void) {
    static const s32 missing[] = {INT32_MIN, -1, FIRST_KEY - 1, FIRST_KEY + ROSTER, INT32_MAX};
    for (s32 i = 0; i < ROSTER; i++) {
        g_frontendKeyEntries[i].key = FIRST_KEY + i;
        g_frontendKeyEntries[i].characterIndex = i + 1;
    }
    for (s32 i = 0; i < ROSTER; i++) {
        Test_Check(Key_FindCharacterPreviewRow(FIRST_KEY + i) == i, "a key finds its row");
        Test_Check(Key_GetCharacterPreviewModel(FIRST_KEY + i) == i + 1, "a key finds its model");
        Test_Check(Key_FindKeyIndex(i + 1) == i, "a character finds its row");
    }
    for (size_t i = 0; i < sizeof missing / sizeof missing[0]; i++) {
        Test_Check(Key_FindCharacterPreviewRow(missing[i]) == 0, "a missing key answers row 0");
        Test_Check(Key_GetCharacterPreviewModel(missing[i]) == 0, "a missing key has no model");
        Test_Check(Key_FindKeyIndex(missing[i]) == 0, "a missing character answers row 0");
    }
}

/* ---- resident event dispatch ---- */

enum { ANY_ACTOR = 30000, KIND = 5, EVENT = 7 };

/** Answers the three event arguments in one number, negated by the handler for any actor. */
static s32 exact_handler(void *actor, s32 event, s32 a, s32 b, s32 c) {
    (void)actor;
    (void)event;
    return a * 100 + b * 10 + c;
}

static s32 any_handler(void *actor, s32 event, s32 a, s32 b, s32 c) {
    return -exact_handler(actor, event, a, b, c);
}

ResidentEventHandlerEntry g_residentEventEntries[4];

/** The first matching row answers, the null handler ends the table and an actor is read only for a
 * matching event. */
static void dispatch_stops_at_the_table_end(void) {
    static ActorDefinitionHeader actor;
    actor.character = KIND;
    Test_Check(Frontend_DispatchResidentActorTableEvent(nullptr, EVENT, 1, 2, 3) == 0,
               "an empty table answers 0");

    g_residentEventEntries[0] = (ResidentEventHandlerEntry){EVENT, KIND, exact_handler};
    g_residentEventEntries[1] = (ResidentEventHandlerEntry){EVENT, ANY_ACTOR, any_handler};
    g_residentEventEntries[2] = (ResidentEventHandlerEntry){0};
    g_residentEventEntries[3] = (ResidentEventHandlerEntry){EVENT + 1, ANY_ACTOR, any_handler};
    Test_Check(Frontend_DispatchResidentActorTableEvent(&actor, EVENT, 1, 2, 3) == 123,
               "the first matching row answers with the arguments in order");
    actor.character = KIND + 1;
    Test_Check(Frontend_DispatchResidentActorTableEvent(&actor, EVENT, 1, 2, 3) == -123,
               "a row for any actor takes another kind");
    Test_Check(Frontend_DispatchResidentActorTableEvent(&actor, EVENT + 1, 1, 2, 3) == 0,
               "no row past the null handler is read");
    Test_Check(Frontend_DispatchResidentActorTableEvent(nullptr, -1, 1, 2, 3) == 0,
               "an unknown event reads no actor");
}

/* ---- ammunition tables ---- */

#define CAPACITIES_15_TO_29(X)                                                                     \
    X(15) X(16) X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29)
#define CAPACITIES_30_TO_44(X)                                                                     \
    X(30) X(31) X(32) X(33) X(34) X(35) X(36) X(37) X(38) X(39) X(40) X(41) X(42) X(43) X(44)
#define CAPACITIES_45_TO_59(X)                                                                     \
    X(45) X(46) X(47) X(48) X(49) X(50) X(51) X(52) X(53) X(54) X(55) X(56) X(57) X(58) X(59)
#define CAPACITIES(X) CAPACITIES_15_TO_29(X) CAPACITIES_30_TO_44(X) CAPACITIES_45_TO_59(X)
#define DECLARE_CAPACITY(row) extern unsigned short g_weaponAmmoSlotCapacity##row[2];
#define LIST_CAPACITY(row) g_weaponAmmoSlotCapacity##row,
CAPACITIES(DECLARE_CAPACITY)

/** A full load of any slot, picked up twice, still fits the signed 16 bit ammunition count. */
static void ammo_capacities_fit_16_bits(void) {
    static const unsigned short *const rows[] = {CAPACITIES(LIST_CAPACITY)};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        Test_Check(rows[i][1] > 0 && rows[i][1] <= INT16_MAX / 2,
                   "a capacity leaves room for one more load");
    }
}

int main(void) {
    G_PauseStateReset();
    pause_refuses_what_it_does_not_own();
    pause_quits_from_any_mode();
    roster_lookups_stay_in_the_table();
    dispatch_stops_at_the_table_end();
    ammo_capacities_fit_16_bits();
    return 0;
}
