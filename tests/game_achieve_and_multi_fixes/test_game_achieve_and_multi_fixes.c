/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The win counter at the end of its range, the name entry with short names and a cursor inside
 * them, and the edges of the trial, result and timer rules around them. */
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "motech/status.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern s32 Setup_AppendNameCharacter(MenuBuildEntry *textEntry, MenuRules *menuRules);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern char *Match_UpdateRankText(s32 index);
extern s32 g_playerCountedShots[];

enum { PLAYERS = 4, TRIALS = 36, WIN_CAP = 99999 };

static int s_left, s_right, s_resets;

/** Stands in for the left key. */
int Control_IsLeftPressed(struct ControllerProfile *object) {
    (void)object;
    return s_left;
}

/** Stands in for the right key. */
int Control_IsRightPressed(struct ControllerProfile *object) {
    (void)object;
    return s_right;
}

/** Stands in for the reset of the match. */
void Match_ResetMatchControllerState(void *session) {
    (void)session;
    s_resets++;
}

/** Stands in for the level data of the pack: no level has any. */
void *Scene_GetBlLevelData(void *table, s32 key) {
    (void)table;
    (void)key;
    return nullptr;
}

static SharedPlayer s_players[PLAYERS];
static NameSlotModel s_model;
static MenuBuildState s_menu;

static void reset(void) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
    memset(&s_model, 0, sizeof s_model);
    memset(&s_menu, 0, sizeof s_menu);
    g_gameSession.menu[0].m_Players = s_players;
    g_gameSession.menu[0].count = PLAYERS;
    s_menu.selectionPlayer = &s_players[0];
    s_menu.entries = (MenuBuildEntry *)&s_model;
    s_left = 0;
    s_right = 0;
    g_selectedLevelId = 0;
}

static void check_win_counter(void) {
    static const struct {
        s32 before, after;
    } counts[] = {
        {0, 1},
        {WIN_CAP - 1, WIN_CAP},
        {WIN_CAP, WIN_CAP},
        {INT_MAX, WIN_CAP},
    };
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        reset();
        g_localPlayerProfiles[3].kills = counts[i].before;
        Match_UpdateMatchCounters(3, 0);
        Test_Check(g_localPlayerProfiles[3].kills == counts[i].after,
                   "the win count rises up to its cap");
    }

    reset();
    g_gameSettings.playerSettings[1].locked = 1;
    Match_UpdateMatchCounters(1, 0);
    Test_Check(g_localPlayerProfiles[1].kills == 0, "a bot counts no win");

    static const s32 outside[] = {INT_MIN, -1, TRIALS, INT_MAX};
    reset();
    g_gameSettings.laps = 10;
    for (int i = 0; i < 2; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_playerCountedShots[i] = 76;
    }
    Test_Check(Achieve_MatchQualifies() == 1, "two players with enough shots qualify");
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Match_UpdateMatchCounters(0, outside[i]);
    }
    for (int i = 0; i < TRIALS; i++) {
        Test_Check(g_localPlayerProfiles[0].plays[i] == 0,
                   "a trial past the counters counts no play");
    }
    g_localPlayerProfiles[0].plays[TRIALS - 1] = UINT8_MAX;
    Match_UpdateMatchCounters(0, TRIALS - 1);
    Test_Check(g_localPlayerProfiles[0].plays[TRIALS - 1] == 5, "a play count never passes five");
}

static void spin(const void *name, size_t size) {
    reset();
    memset(g_gameSettings.playerSettings[0].name, 'Z',
           sizeof g_gameSettings.playerSettings[0].name);
    memcpy(g_gameSettings.playerSettings[0].name, name, size);
    Setup_SetupNameSpinner(&s_menu);
}

static bool spinner_holds(const char *name) {
    const NameSpinnerEntry *entry = &g_multiplayerNameEntryStates[0];
    const s32 length = (s32)strlen(name);
    return entry->count == length && entry->value == length &&
           memcmp(entry->text, name, strlen(name) + 1) == 0;
}

static void check_short_names(void) {
    spin("AB", 3);
    Test_Check(spinner_holds("AB"), "a name ends at its end mark");
    spin("AB  ", 5);
    Test_Check(spinner_holds("AB"), "blanks before the end mark are dropped");
    spin("", 1);
    Test_Check(spinner_holds(""), "a name of only an end mark is empty");
    spin("ABCDEFGH", 8);
    Test_Check(spinner_holds("ABCDEFGH"), "a name of eight characters needs no end mark");
}

static void append(char letter) {
    static u8 text;
    static void *resource;
    static MenuBuildEntry entry;
    static MenuRules rules;

    text = (u8)letter;
    resource = &text;
    entry.resource = (intptr_t)&resource;
    rules.player = &s_players[0];
    (void)Setup_AppendNameCharacter(&entry, &rules);
}

static void check_overwrite(void) {
    NameSpinnerEntry *entry = &g_multiplayerNameEntryStates[0];

    spin("ABC", 4);
    s_menu.selected = 1;
    s_left = 1;
    (void)Setup_UpdateNameCursor(nullptr, &s_menu);
    (void)Setup_UpdateNameCursor(nullptr, &s_menu);
    s_left = 0;
    append('X');
    Test_Check(entry->value == 2 && entry->count == 3, "a replaced character adds no length");
    Test_Check(memcmp(entry->text, "AXC", 4) == 0, "the character under the cursor is replaced");
    s_right = 1;
    for (int i = 0; i < 8; i++) {
        (void)Setup_UpdateNameCursor(nullptr, &s_menu);
    }
    s_right = 0;
    Test_Check(entry->value == 3, "the cursor stops after the last character");
    for (int i = 0; i < 8; i++) {
        append('Y');
    }
    Test_Check(entry->count == 8 && memcmp(entry->text, "AXCYYYYY", 9) == 0,
               "the name still fills to eight");
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of
 * them. */
static bool same_bytes(const void *first, const void *second, size_t size) {
    return memcmp(first, second, size) == 0;
}

static void check_trials(void) {
    static const s32 outside[] = {INT_MIN, -1, TRIALS, INT_MAX};
    static Profile before[PLAYERS];

    reset();
    g_gameSettings.controllerMode = 3;
    g_gameSettings.counters.humanWon = 1;
    memcpy(before, g_localPlayerProfiles, sizeof before);
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        g_selectedLevelId = outside[i];
        Test_Check(Achieve_RecordTrialResult() == MOTECH_ERR_NOT_FOUND,
                   "a trial past the times is refused");
    }
    g_selectedLevelId = 0;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_ERR_NOT_FOUND,
               "a trial with no preset is refused");
    Test_Check(same_bytes(before, g_localPlayerProfiles, sizeof before),
               "a refused trial changes no profile");
    Test_Check(Match_GetResultText(INT_MIN) == nullptr && Match_GetResultText(INT_MAX) == nullptr,
               "an unknown result has no text");
    Test_Check(Match_UpdateRankText(INT_MIN) != nullptr && Match_UpdateRankText(INT_MAX) != nullptr,
               "a seat without a profile has a rank title");
}

/** A delay of two seconds of game time ends after two seconds of frames, whatever their rate. */
static void check_rate(int hz) {
    reset();
    s_resets = 0;
    g_frameElapsedTime = (float)GAME_TIME_UNITS_PER_SECOND / (float)hz;
    g_gameSettings.counters.m_GameOverTimer = 2.0f * (float)GAME_TIME_UNITS_PER_SECOND;
    for (int frame = 0; frame < (2 * hz) - 1; frame++) {
        Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    }
    if (hz > 1) {
        Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 0,
                   "the match waits for the delay");
    }
    for (int frame = 0; frame < 2; frame++) {
        Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    }
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "the delay stops at zero");
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 1 && s_resets == 1,
               "the match resets after the delay");
}

/**
 * Runs the checks.
 *
 * @return 0 when every check holds.
 */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*check)(void);
    } groups[] = {
        {"wins", check_win_counter},
        {"names", check_short_names},
        {"overwrite", check_overwrite},
        {"trials", check_trials},
    };
    for (size_t i = 0; i < sizeof groups / sizeof groups[0]; i++) {
        if (argc < 2 || strcmp(argv[1], groups[i].name) == 0) {
            groups[i].check();
        }
    }
    check_rate(1);
    check_rate(37);
    check_rate(984);
    puts("game achieve and multi fixes: ok");
    return 0;
}
