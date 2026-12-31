/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Result texts, match qualification, trial recording, cups, rule starts, text replacement, player
 * statistics and the match setup actions, each with ids, counts and texts at and past their limits.
 */
#include "../test_text.h"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/CONTROL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/HONORS_ROSTER.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "test_stops.h"
#include "ui/mwui_input.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern s32 Achieve_MatchQualifies(void);
extern s32 Match_ApplyLevelCompletionReward(s32 index);
extern char *Match_GetResultText(s32 result);
extern void Frontend_AccumulatePlayerStatistics(void);
extern void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement);
extern void Random_BeginMatch(bool teams, bool by_frags);
extern s32 Random_ChooseRandomCharacter(void);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void ScenarioSetup_SetCupStageCount(s32 value);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_IsCupComplete(void);
extern void ScenarioSetup_ClearFlagBits(void);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern int G_MenuMatchAction(int owner, const MwuiAction *action);
extern int PlayerCount_Begin(Headcount count);
extern int MatchOptions_Step(int row, int delta);
extern int Setup_Choose(int row);
extern int Setup_Confirm(void);
extern void Setup_Release(void);
extern int g_playerCountedShots[];

static const s32 k_hostile[] = {INT_MIN, INT_MIN + 1, -1000000, -1, INT_MAX - 1, INT_MAX};
enum { HOSTILE = sizeof k_hostile / sizeof k_hostile[0] };

static int s_matches_started;

/** Stands in for the start of the match, which needs a loaded level. */
void Match_StartMatchTransition(GameSession *session, s32 resource) {
    (void)session;
    (void)resource;
    s_matches_started++;
}

static void reset(void) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_playerCountedShots, 0, 8 * sizeof g_playerCountedShots[0]);
    g_selectedLevelId = 0;
}

static void check_result_texts(void) {
    static const s32 silent[] = {INT_MIN, -5001, -1,   0,    1,    5000, 5003,  5032,   5035,
                                 5036,    5038,  5051, 5054, 5056, 5058, 10001, INT_MAX};

    reset();
    for (size_t i = 0; i < sizeof silent / sizeof silent[0]; i++) {
        Test_Check(Match_GetResultText(silent[i]) == NULL,
                   "a result outside the table has no text");
    }
    for (s32 result = 5004; result <= 5031; result++) {
        Test_Check(Match_GetResultText(result) != NULL, "a listed result has a text");
    }
    /* The save slot of a card picks the progress behind result 5002: every byte value must answer.
     */
    for (int slot = 0; slot <= UINT8_MAX; slot++) {
        g_localPlayerProfiles[0].slot = (u8)slot;
        Test_Check(Match_GetResultText(5002) != NULL, "a hostile save slot still has a text");
    }
}

static void check_qualifies(void) {
    reset();
    g_gameSettings.laps = INT8_MIN;
    g_gameSettings.players = 0;
    for (int i = 0; i < 8; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_playerCountedShots[i] = INT_MAX;
    }
    Test_Check(Achieve_MatchQualifies() == 0, "a match with no limit does not count");
    g_gameSettings.players = INT8_MAX;
    Test_Check(Achieve_MatchQualifies() == 1, "eight busy humans count");
    for (int i = 0; i < 8; i++) {
        g_playerCountedShots[i] = i < 2 ? 76 : 75;
    }
    Test_Check(Achieve_MatchQualifies() == 1, "two humans with 76 shots are enough");
    g_playerCountedShots[1] = 75;
    Test_Check(Achieve_MatchQualifies() == 0, "one human is not enough");
    g_playerCountedShots[1] = INT_MIN;
    Test_Check(Achieve_MatchQualifies() == 0, "a wrapped shot count is not a busy player");
    g_playerCountedShots[1] = 76;
    g_gameSettings.playerSettings[1].locked = 1;
    Test_Check(Achieve_MatchQualifies() == 0, "a bot does not count");
    g_gameSettings.playerSettings[1].locked = 0;
    g_gameSettings.playerSettings[1].enabled = UINT8_MAX;
    Test_Check(Achieve_MatchQualifies() == 0, "a seat flag other than one is not a player");
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of
 * them. */
static bool same_bytes(const void *first, const void *second, size_t size) {
    return memcmp(first, second, size) == 0;
}

static void check_trial_record(void) {
    static Profile before[4];

    reset();
    for (int i = 0; i < 4; i++) {
        g_localPlayerProfiles[i].player = -1;
    }
    memcpy(before, g_localPlayerProfiles, sizeof before);
    static const u8 modes[] = {0, 1, 2, 3, 4, 5, UINT8_MAX};
    g_gameSettings.counters.humanWon = 0;
    for (size_t i = 0; i < sizeof modes; i++) {
        g_gameSettings.controllerMode = modes[i];
        Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "a lost trial records nothing");
    }
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.controllerMode = 0;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "a custom game records nothing");
    g_gameSettings.controllerMode = UINT8_MAX;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "an unknown mode records nothing");
    for (size_t i = 0; i < HOSTILE; i++) {
        g_gameSettings.controllerMode = 3;
        g_selectedLevelId = k_hostile[i];
        Test_Check(Achieve_RecordTrialResult() == MOTECH_ERR_NOT_FOUND,
                   "a timed level past the records is refused");
    }
    Test_Check(same_bytes(before, g_localPlayerProfiles, sizeof before),
               "no refused trial changes a profile");
    Test_Check(!Achieve_CanSavePlayers() && Achieve_SavePlayers() == MOTECH_OK,
               "nobody came from a card");
    Test_Check(Achieve_SaveText()[0] == '\0', "and nothing is said about a save");
}

static void check_reward_slots(void) {
    static Preset preset;

    reset();
    preset.recorded = 1;
    g_currentStagePreset = &preset;
    for (size_t i = 0; i < HOSTILE; i++) {
        g_selectedLevelId = k_hostile[i];
        Test_Check(Match_ApplyLevelCompletionReward(0) == -1, "a hostile level gives nothing");
    }
    /* Save slots 11 to 16 and 19 have a reward bit and no progress count: nothing past the counts
     * is written. */
    for (int slot = 0; slot <= UINT8_MAX; slot++) {
        memset(&g_localPlayerProfiles[0], 0, sizeof g_localPlayerProfiles[0]);
        g_localPlayerProfiles[0].slot = (u8)slot;
        g_selectedLevelId = 0;
        const s32 reward = Match_ApplyLevelCompletionReward(0);
        Test_Check(reward == (slot < 20 ? 5001 : -1), "only the twenty save slots are rewarded");
        Test_Check(g_localPlayerProfiles[0].rank == 0, "the byte after the progress counts stays");
    }
}

static void check_cups(void) {
    static const int counts[] = {5, 7, 17, 11};

    reset();
    for (size_t i = 0; i < HOSTILE; i++) {
        const s32 bad = k_hostile[i];
        Test_Check(ScenarioSetup_GetCategoryEntryCount(bad) == 0, "no list past the four");
        Test_Check(ScenarioSetup_CategoryToList(bad) == 0,
                   "an unknown category takes the first list");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(bad, 1) == 0,
                   "no arena for an unknown cup");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(0, bad) == 0,
                   "no arena for an unknown entry");
    }
    for (int list = 0; list < 4; list++) {
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(list, counts[list]) == 0,
                   "one past the list is no arena");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(list, 0) ==
                       ScenarioSetup_ResolveArenaFromSelection(list, 1),
                   "entry zero reads as entry one");
    }

    ScenarioSetup_SetCupCategory(-1);
    Test_Check(!ScenarioSetup_IsCupSelected() && ScenarioSetup_IsCupComplete() == 1,
               "no cup is a finished cup");
    Test_Check(ScenarioSetup_StartRandomCupStage() == 0, "no cup draws no stage");
    ScenarioSetup_SetCupCategory(INT_MIN);
    Test_Check(ScenarioSetup_IsCupSelected() && ScenarioSetup_IsCupComplete() == 1,
               "a negative cup is finished");
    ScenarioSetup_SetCupCategory(INT_MAX);
    ScenarioSetup_SetCupStageCount(INT_MIN);
    Test_Check(ScenarioSetup_StartRandomCupStage() == 0, "a cup past the four draws no stage");

    for (int cup = 0; cup < 4; cup++) {
        ScenarioSetup_SetCupCategory(cup);
        ScenarioSetup_SetCupStageCount(INT_MAX);
        Test_Check(ScenarioSetup_IsCupComplete() == 1 && ScenarioSetup_StartRandomCupStage() == 0,
                   "a stage count past the cup ends it");
        ScenarioSetup_SetCupStageCount(0);
        ScenarioSetup_ClearFlagBits();
        int stages = 0;
        s32 drawn[17];
        while (stages <= counts[cup] && ScenarioSetup_StartRandomCupStage() != 0) {
            stages++;
            for (int earlier = 0; earlier < stages - 1; earlier++) {
                Test_Check(drawn[earlier] != g_selectedLevelId, "no arena is drawn twice");
            }
            drawn[stages - 1] = g_selectedLevelId;
        }
        Test_Check(stages == counts[cup] - 1, "a cup plays each of its stages once");
    }
}

static void check_match_starts(void) {
    static Preset preset;
    CGameStatus *status = &g_gameSettings.counters;

    g_currentStagePreset = &preset;
    for (int i = 0; i < 4; i++) {
        const bool teams = i / 2 != 0, by_frags = i % 2 != 0;
        reset();
        s_matches_started = 0;
        g_gameSettings.players = INT8_MIN;
        g_gameSettings.trialScore = INT8_MAX;
        status->elapsed = 1;
        status->round = INT_MAX;
        status->scores[4] = INT_MIN;
        status->counts[4] = INT_MAX;
        Random_BeginMatch(teams, by_frags);
        Test_Check(status->timeLimit == -1.0f, "no time is no limit");
        Test_Check(status->m_FragTagLimit == INT8_MAX, "the tag limit is taken as set");
        Test_Check(status->mode == (by_frags ? INT8_MIN : 0) && status->teams == teams,
                   "the frag limit counts for frags alone");
        Test_Check(status->round == 0 && status->elapsed == 0 && status->scores[4] == 0 &&
                       status->counts[4] == 0,
                   "a match starts from empty scores");
        g_gameSettings.laps = INT8_MAX;
        Random_BeginMatch(teams, by_frags);
        Test_Check(status->timeLimit == 127.0f * 900.0f, "the longest time is scaled whole");
        g_gameSettings.controllerMode = 2;
        preset.time = INT8_MAX;
        Random_BeginMatch(teams, by_frags);
        Test_Check(status->timeLimit == (f32)preset.time * 15.0f,
                   "a trial clock takes the preset time");
        Test_Check(s_matches_started == 3, "each start begins one match");
    }
}

static void check_random_characters(void) {
    reset();
    for (int i = 0; i < 8; i++) {
        g_gameSettings.playerSettings[i].enabled = UINT8_MAX;
        g_gameSettings.playerSettings[i].character = i == 0 ? 0 : 5;
    }
    for (int i = 0; i < 1000; i++) {
        const s32 character = Random_ChooseRandomCharacter();
        Test_Check(character > 0 && character < 11 && character != 5,
                   "a taken unique character is not dealt again");
    }
}

typedef struct Replacement {
    const char *text, *find, *with, *want;
} Replacement;

static bool replaces(Replacement r) {
    char buffer[256];
    char needle[256];
    char other[256];

    Test_Text(buffer, sizeof buffer, "%s", r.text);
    Test_Text(needle, sizeof needle, "%s", r.find);
    Test_Text(other, sizeof other, "%s", r.with);
    Random_ReplaceTextOccurrences(buffer, needle, other);
    return strcmp(buffer, r.want) == 0;
}

static void replace_too_long(void) {
    char over[201];
    memset(over, 'b', sizeof over - 1);
    over[sizeof over - 1] = '\0';
    (void)replaces((Replacement){"a", "a", over, over});
}

static void check_replace_text(void) {
    Test_Check(replaces((Replacement){"", "", "x", ""}), "nothing is found in nothing");
    Test_Check(replaces((Replacement){"abc", "", "x", "abc"}), "an empty search changes nothing");
    Test_Check(replaces((Replacement){"", "a", "x", ""}), "an empty text stays empty");
    Test_Check(replaces((Replacement){"ab", "abc", "x", "ab"}),
               "a search longer than the text is not found");
    Test_Check(replaces((Replacement){"aaaa", "aa", "", ""}), "every occurrence is removed");
    Test_Check(replaces((Replacement){"aaa", "a", "aa", "aaaaaa"}),
               "the put in text is not searched again");
    Test_Check(replaces((Replacement){"\xff\x80z", "\x80", "%n", "\xff%nz"}),
               "bytes are bytes, a format mark included");

    char longest[200];
    memset(longest, 'b', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    Test_Check(replaces((Replacement){"a", "a", longest, longest}), "a result of 199 letters fits");

    Test_Check(Test_Stops(replace_too_long), "a result of 200 letters stops the run");
}

static void check_statistics(void) {
    reset();
    for (int i = 0; i < 4; i++) {
        g_localPlayerProfiles[i].player = i == 3 ? -1 : 0;
        g_gameSettings.playerSettings[i].score = INT16_MAX;
        g_gameSettings.playerSettings[i].unknown02 = INT16_MAX;
    }
    g_playerStatisticsAccumulatedKills[0][0] = 99999;
    g_playerStatisticsAccumulatedDeaths[0][0] = 99999 - INT16_MAX;
    g_playerStatisticsAccumulatedKills[1][0] = 99999 - INT16_MAX + 1;
    g_playerStatisticsAccumulatedDeaths[1][0] = INT_MIN;
    g_playerStatisticsAccumulatedKills[3][0] = 5;
    Frontend_AccumulatePlayerStatistics();
    Test_Check(g_playerStatisticsAccumulatedKills[0][0] == 99999, "a full count stays full");
    Test_Check(g_playerStatisticsAccumulatedDeaths[0][0] == 99999, "a count may reach the cap");
    Test_Check(g_playerStatisticsAccumulatedKills[1][0] == 99999,
               "a count one past the cap is capped");
    Test_Check(g_playerStatisticsAccumulatedDeaths[1][0] == INT_MIN + INT16_MAX,
               "a broken low count only adds");
    Test_Check(g_playerStatisticsAccumulatedKills[3][0] == 5,
               "a seat with no player counts nothing");
}

static void check_badges(void) {
    int value = 7;
    BadgesPlayer player;

    reset();
    for (size_t i = 0; i < HOSTILE; i++) {
        Test_Check(G_BadgesStat(k_hostile[i], BADGES_STAT_KILLS, &value) == MOTECH_ERR_INVALID,
                   "no such player");
        Test_Check(G_BadgesStat(0, k_hostile[i], &value) == MOTECH_ERR_INVALID,
                   "no such statistic");
        Test_Check(G_BadgesPlayer(k_hostile[i], &player) == MOTECH_ERR_INVALID,
                   "no record for no player");
        Test_Check(G_BadgesMedalName(k_hostile[i]) == NULL, "no name for no medal");
    }
    Test_Check(value == 7, "a refused read writes nothing");
    Test_Check(G_BadgesStat(0, BADGES_STAT_KILLS, NULL) == MOTECH_ERR_INVALID &&
                   G_BadgesPlayer(0, NULL) == MOTECH_ERR_INVALID &&
                   G_BadgesPlayer(BADGES_PLAYERS, &player) == MOTECH_ERR_INVALID,
               "no destination and one past the players are refused");
    Test_Check(G_BadgesMedalName(BADGES_MEDAL_TOTAL) == NULL, "one past the medals has no name");

    memset(g_localPlayerProfiles, 0xFF, sizeof g_localPlayerProfiles);
    HonorsRoster_Clear();
    Test_Check(HonorsRoster_Add("TEST", (const uint8_t *)&g_localPlayerProfiles[3]) == MOTECH_OK, "a saved player is listed");
    Test_Check(G_BadgesPlayer(0, &player) == MOTECH_OK && strlen(player.name) == 8,
               "a full name gets its end mark");
    Test_Check(G_BadgesStat(3, BADGES_STAT_MEDALS, &value) == MOTECH_OK &&
                   value == BADGES_MEDAL_TOTAL,
               "bits past the fifty medals are not medals");
    Test_Check(G_BadgesStat(3, BADGES_STAT_ICONS, &value) == MOTECH_OK && value == UINT8_MAX,
               "icons are unsigned");
}

static void check_match_actions(void) {
    static const struct {
        int owner;
        int (*handle)(int owner, const MwuiAction *action);
    } pages[] = {{MATCH_SCREEN_MULTIPLAYER, G_MenuMatchAction},
                 {HEADCOUNT_SCREEN, G_MenuPlayerFlowAction}};
    static const int ids[] = {INT_MIN, -1, 0, MATCH_ROW_MODE + 1, INT_MAX};

    reset();
    Setup_Release();
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_SCENARIO, NULL) == MOTECH_ERR_INVALID, "no action");
    MwuiAction action = {.kind = MWUI_ACT_ACTIVATE};
    for (size_t i = 0; i < HOSTILE; i++) {
        Test_Check(G_MenuMatchAction(k_hostile[i], &action) == MOTECH_ERR_NOT_FOUND &&
                       G_MenuPlayerFlowAction(k_hostile[i], &action) == MOTECH_ERR_NOT_FOUND,
                   "no such screen");
    }
    for (size_t o = 0; o < sizeof pages / sizeof pages[0]; o++) {
        for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
            action = (MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = ids[i]};
            Test_Check(pages[o].handle(pages[o].owner, &action) == MOTECH_ERR_NOT_FOUND,
                       "no such row");
            action.kind = MWUI_ACT_ADJUST;
            Test_Check(pages[o].handle(pages[o].owner, &action) == MOTECH_OK,
                       "a screen with no sliders ignores a turn");
        }
    }
    for (int below = -1; below < MATCH_ROW_ENTRY; below += 50) {
        action = (MwuiAction){.kind = MWUI_ACT_FOCUS, .id = below};
        Test_Check(G_MenuMatchAction(MATCH_SCREEN_SCENARIO, &action) == MOTECH_OK,
                   "a focus off the arenas");
        Test_Check(Setup_Choose(below) == MOTECH_ERR_NOT_FOUND,
                   "a row below the arenas is no arena");
    }
    Test_Check(Setup_Choose(MATCH_ROW_ENTRY + MATCH_CATEGORY_COUNT * MATCH_ENTRY_STRIDE) ==
                       MOTECH_ERR_NOT_FOUND &&
                   Setup_Choose(MATCH_ROW_ENTRY + MATCH_ENTRY_STRIDE - 1) == MOTECH_ERR_NOT_FOUND &&
                   Setup_Choose(INT_MAX) == MOTECH_ERR_NOT_FOUND,
               "a row past the arenas is no arena");
    Test_Check(Setup_Confirm() == MOTECH_ERR_INVALID, "nothing was prepared to confirm");

    for (size_t i = 0; i < HOSTILE; i++) {
        Test_Check(MatchOptions_Step(k_hostile[i], k_hostile[i]) == MOTECH_ERR_NOT_FOUND,
                   "no such option row");
        Test_Check(PlayerCount_Begin((Headcount){k_hostile[i], 0}) == MOTECH_ERR_INVALID &&
                       PlayerCount_Begin((Headcount){1, k_hostile[i]}) == MOTECH_ERR_INVALID,
                   "no such player count");
    }
    Test_Check(PlayerCount_Begin((Headcount){0, 1}) == MOTECH_ERR_INVALID &&
                   PlayerCount_Begin((Headcount){UI_SELECT_PLAYERS + 1, 0}) == MOTECH_ERR_INVALID,
               "two fighters at least and no more people than character select seats");
    g_gameSettings.controllerMode = UINT8_MAX;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_ERR_INVALID,
               "a mode that chooses no character");
}

int main(void) {
    Com_RngReseed(984);
    check_result_texts();
    check_qualifies();
    check_trial_record();
    check_reward_slots();
    check_cups();
    check_match_starts();
    check_random_characters();
    check_replace_text();
    check_statistics();
    check_badges();
    check_match_actions();
    puts("game_edges_achieve_frontend: ok");
    return 0;
}
