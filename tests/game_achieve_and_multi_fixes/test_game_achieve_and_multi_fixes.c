/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The win counter at the end of its range, and the edges of the trial, result and timer rules
 * around it. */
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
#include "motech/status.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern char *Match_UpdateRankText(s32 index);
extern s32 g_playerCountedShots[];

enum { PLAYERS = 4, TRIALS = 36, WIN_CAP = 99999 };

static int s_resets;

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

static void reset(void) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSession.menu[0].m_Players = s_players;
    g_gameSession.menu[0].count = PLAYERS;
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
