/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frontend lookups of the game library past the ends of their indices: arena lists and cups,
 * match setup rows, the random seats, the loadout page, the badge statistics, the match end reason
 * and the fixed step. */
#include "COMMON/CONTROL.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "PORT/HONORS_ROSTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "game/src/FRONTEND/MATCH/MATCH_INTERNAL.h"
#include "match_roles.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/trials_screens.h"

#include <limits.h>
#include <math.h>
#include <string.h>

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void ScenarioSetup_ClearFlagBits(void);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void ScenarioSetup_SetCupStageCount(s32 value);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_IsCupComplete(void);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern s32 Random_ChooseRandomCharacter(void);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement);
extern int Runner_PinnedWeapon(const void *record);
extern char *Match_UpdateRankText(s32 index);
extern s32 Frontend_GetMatchEndReason(void);
extern void Frontend_AccumulatePlayerStatistics(void);
extern s32 g_selectedLevelId;

static const int k_outside[] = {INT_MIN, -1, 4, INT_MAX};
/* No player has these numbers. */
static const int k_no_player[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};

static void check_arena_lookups(void) {
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        Test_Check(ScenarioSetup_GetCategoryEntryCount(k_outside[i]) == 0, "no list past the four");
        Test_Check(ScenarioSetup_CategoryToList(k_outside[i]) == 0,
                   "an unknown category reads list 0");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(k_outside[i], 1) == 0,
                   "no arena in an unknown list");
    }
    for (int list = 0; list < 4; list++) {
        const int count = ScenarioSetup_GetCategoryEntryCount(list);
        const s32 past[] = {INT_MIN, -1, count, INT_MAX};
        for (size_t i = 0; i < COUNT_OF(past); i++) {
            Test_Check(ScenarioSetup_ResolveArenaFromSelection(list, past[i]) == 0,
                       "no arena past the list");
        }
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(list, 0) ==
                       ScenarioSetup_ResolveArenaFromSelection(list, 1),
                   "entry 0 reads as entry 1");
    }
}

static void check_cups(void) {
    static const s32 no_cup[] = {INT_MIN, -1, 4, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(no_cup); i++) {
        ScenarioSetup_SetCupCategory(no_cup[i]);
        ScenarioSetup_SetCupStageCount(0);
        Test_Check(ScenarioSetup_StartRandomCupStage() == 0,
                   "a cup of no category starts no stage");
        Test_Check(ScenarioSetup_IsCupSelected() == (no_cup[i] != -1), "only -1 is no cup");
    }
    for (int cup = 0; cup < 4; cup++) {
        const int stages = ScenarioSetup_GetCategoryEntryCount(cup) - 1;
        bool played[40] = {false};

        ScenarioSetup_ClearFlagBits();
        ScenarioSetup_SetCupCategory(cup);
        ScenarioSetup_SetCupStageCount(0);
        for (int stage = 0; stage < stages; stage++) {
            Test_Check(ScenarioSetup_IsCupComplete() == 0 &&
                           ScenarioSetup_StartRandomCupStage() == 1,
                       "a cup with stages left starts one");
            Test_Check(g_selectedLevelId >= 0 && g_selectedLevelId < 36 &&
                           !played[g_selectedLevelId],
                       "a cup stage is a level not yet played");
            played[g_selectedLevelId] = true;
        }
        Test_Check(ScenarioSetup_IsCupComplete() == 1 && ScenarioSetup_StartRandomCupStage() == 0,
                   "a finished cup starts no stage");
        ScenarioSetup_SetCupStageCount(INT_MAX);
        Test_Check(ScenarioSetup_StartRandomCupStage() == 0,
                   "an overfull stage count starts no stage");
    }
    ScenarioSetup_SetCupCategory(-1);
    Test_Check(ScenarioSetup_IsCupComplete() == 1, "no cup counts as over");
}

static void check_setup_rows(void) {
    MatchState *match = Match_StateGet();
    memset(match, 0, sizeof *match);

    Test_Check(Setup_Confirm() == MOTECH_ERR_INVALID, "nothing prepared confirms nothing");
    match->selection_count = INT_MIN;
    Test_Check(Setup_Confirm() == MOTECH_ERR_INVALID, "a negative entry count confirms nothing");

    const int rows[] = {INT_MIN + MATCH_ROW_ENTRY,
                        -1,
                        0,
                        MATCH_ROW_ENTRY - 1,
                        MATCH_ROW_ENTRY + MATCH_ENTRY_STRIDE - 1,
                        MATCH_ROW_ENTRY + MATCH_CATEGORY_COUNT * MATCH_ENTRY_STRIDE,
                        INT_MAX};
    for (size_t i = 0; i < COUNT_OF(rows); i++) {
        Test_Check(Setup_Choose(rows[i]) == MOTECH_ERR_NOT_FOUND, "a row of no arena is refused");
    }

    const int no_row[] = {INT_MIN, -1, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(no_row); i++) {
        Test_Check(MatchOptions_Step(no_row[i], 1) == MOTECH_ERR_NOT_FOUND,
                   "a row of no option is refused");
    }
    for (int limit = 0; limit < MATCH_LIMIT_COUNT; limit++) {
        match->options.limit_off[limit] = 1;
        Test_Check(MatchOptions_Step(MATCH_ROW_LIMIT + limit, -1) == MOTECH_ERR_INVALID,
                   "an unused limit stays");
    }

    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = INT_MAX};
    const int owners[] = {MATCH_SCREEN_MULTIPLAYER, HEADCOUNT_SCREEN, INT_MIN,
                          INT_MAX};
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_MULTIPLAYER, nullptr) == MOTECH_ERR_INVALID &&
                   G_MenuPlayerFlowAction(HEADCOUNT_SCREEN, nullptr) == MOTECH_ERR_INVALID,
               "a null action is refused");
    for (size_t i = 0; i < COUNT_OF(owners); i++) {
        Test_Check(G_MenuMatchAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND &&
                       G_MenuPlayerFlowAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND,
                   "an unknown row or screen is refused");
    }
}

static void check_random_seats(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].character = 0;
    g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[1].character = 5;
    for (int draw = 0; draw < 500; draw++) {
        const s32 character = Random_ChooseRandomCharacter();
        Test_Check(character > 0 && character < 11 && character != 5,
                   "a seated unique character is not drawn again");
    }

    u8 request[3] = {16, 255, 7};
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
    }
    Test_Check(Random_AddStageOpponent(request) == -1, "a full roster seats no one");
    Test_Check(Random_AddStageOpponent(nullptr) == -1, "a full roster reads no request");
    g_gameSettings.playerSettings[0].enabled = 0;
    Test_Check(Random_AddStageOpponent(request) == 0, "the one free seat is taken");
    Test_Check(g_gameSettings.playerSettings[0].team == 2 &&
                   g_gameSettings.playerSettings[0].character == 15,
               "a team past the three reads as the last");

    Test_Check(Runner_PinnedWeapon(nullptr) == -1 &&
                   Runner_PinnedWeapon(&g_gameSettings.playerSettings[7]) == -1,
               "no weapon is pinned without a runner match");

    char text[32] = "aaaa";
    char empty[] = "";
    char one[] = "a";
    char two[] = "aa";
    char absent[] = "z";
    Random_ReplaceTextOccurrences(text, empty, two);
    Random_ReplaceTextOccurrences(text, absent, two);
    Test_Check(strcmp(text, "aaaa") == 0, "an empty or absent search changes nothing");
    Random_ReplaceTextOccurrences(text, one, two);
    Test_Check(strcmp(text, "aaaaaaaa") == 0, "replaced text is not searched again");
    Random_ReplaceTextOccurrences(text, two, empty);
    Test_Check(text[0] == '\0', "every match can be removed");
    Random_ReplaceTextOccurrences(text, one, two);
    Test_Check(text[0] == '\0', "empty text stays empty");
}

static void check_loadout_page(void) {
    static EquipmentScreen screen;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_equipmentAndResultsScreen = nullptr;
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        Equip_LoadEquipmentSelections(k_no_player[i]);
        Test_Check(!Equip_PlayerIsChoosing(k_no_player[i]), "no page, no chooser");
        Test_Check(Equip_ReopenSelection(k_no_player[i]) == MOTECH_ERR_NOT_FOUND,
                   "no page reopens nothing");
    }
    Equip_ApplySelectedPlayerLoadouts();

    g_equipmentAndResultsScreen = &screen;
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        Equip_LoadEquipmentSelections(k_no_player[i]);
        Test_Check(!Equip_PlayerIsChoosing(k_no_player[i]), "a slot past the players does not choose");
        Test_Check(Equip_ReopenSelection(k_no_player[i]) == MOTECH_ERR_NOT_FOUND,
                   "a slot past the four stays");
        Test_Check(Equip_ConfirmSelection(k_no_player[i]) == MOTECH_ERR_INVALID,
                   "a slot past the four confirms nothing");
    }
    g_gameSettings.controllerMode = UCHAR_MAX;
    screen.panels[0].state = EQUIP_PANEL_CHOOSING;
    Test_Check(Equip_ConfirmSelection(0) == MOTECH_ERR_INVALID,
               "a mode with no loadout page confirms nothing");

    /* An empty roster writes no loadout, whatever the panels hold. */
    for (int player = 0; player < 4; player++) {
        screen.panels[player].mode = EQUIP_MODE_FREE;
        g_gameSettings.playerSettings[player].weapons[3] = 1;
    }
    Equip_ApplySelectedPlayerLoadouts();
    Test_Check(g_gameSettings.playerSettings[0].weapons[3] == 1 &&
                   g_gameSettings.playerSettings[0].weapons[0] == 0,
               "an unseated player keeps the record");

    static const s32 bad[] = {INT_MIN, -1, 8, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(bad); i++) {
        g_gameSettings.playerSettings[0].enabled = 1;
        for (int column = 0; column < 6; column++) {
            screen.panels[0].values[column] = bad[i];
        }
        Equip_ApplySelectedPlayerLoadouts();
        for (int weapon = 0; weapon < 22; weapon++) {
            Test_Check(g_gameSettings.playerSettings[0].weapons[weapon] == (weapon == 0),
                       "a column value past its table adds nothing");
        }
    }

    /* A player who owns nothing fills no column. */
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int column = 0; column < 6; column++) {
        screen.panels[0].values[column] = INT_MAX;
    }
    Equip_LoadEquipmentSelections(0);
    for (int column = 0; column < 6; column++) {
        Test_Check(screen.panels[0].values[column] == INT_MAX, "nothing owned fills nothing");
    }
    g_equipmentAndResultsScreen = nullptr;
}

static void check_badges_and_ranks(void) {
    int value = 123;
    BadgesPlayer player;
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        Test_Check(G_BadgesStat(k_no_player[i], BADGES_STAT_KILLS, &value) == MOTECH_ERR_INVALID,
                   "no such player");
        Test_Check(G_BadgesPlayer(k_no_player[i], &player) == MOTECH_ERR_INVALID,
                   "no such player record");
        Test_Check(Match_UpdateRankText(k_no_player[i]) == g_profileRankTitles[0],
                   "no profile reads the first rank");
    }
    const int stats[] = {INT_MIN, -1, BADGES_STAT_ICONS + 1, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(stats); i++) {
        Test_Check(G_BadgesStat(0, stats[i], &value) == MOTECH_ERR_INVALID, "no such statistic");
    }
    Test_Check(value == 123, "a refused read writes nothing");
    Test_Check(G_BadgesStat(0, BADGES_STAT_KILLS, nullptr) == MOTECH_ERR_INVALID,
               "a null count is refused");
    Test_Check(G_BadgesPlayer(0, nullptr) == MOTECH_ERR_INVALID, "a null record is refused");

    /* A name that fills its eight bytes still ends, and every medal bit set counts the medals only.
     */
    unsigned char *record = ProfileStorage() + (size_t)3 * 400;
    memset(record, 'A', 8);
    memset(record + 0x4A, 0xFF, 8);
    HonorsRoster_Clear();
    Test_Check(HonorsRoster_Add("TEST", record) == MOTECH_OK, "a saved player is listed");
    Test_Check(G_BadgesPlayer(0, &player) == MOTECH_OK && strcmp(player.name, "AAAAAAAA") == 0,
               "a full name ends");
    Test_Check(G_BadgesStat(3, BADGES_STAT_MEDALS, &value) == MOTECH_OK &&
                   value == BADGES_MEDAL_TOTAL,
               "medals stop at the total");

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    /* The slot bytes start part way into the first record, so each one is written by itself. */
    for (int slot = 0; slot < 4; slot++) {
        ProfilePlayerBytes()[(size_t)slot * 400] = (signed char)(slot == 0 ? 0 : -1);
    }
    g_gameSettings.playerSettings[0].score = 5;
    Test_Check(G_BadgesStat(0, BADGES_STAT_KILLS, &value) == MOTECH_OK, "a first player has kills");
    g_playerStatisticsAccumulatedKills[0][0] = 99998;
    g_playerStatisticsAccumulatedKills[1][0] = 99998;
    Frontend_AccumulatePlayerStatistics();
    Test_Check(g_playerStatisticsAccumulatedKills[0][0] == 99999, "a total stops at its cap");
    Test_Check(g_playerStatisticsAccumulatedKills[1][0] == 99998,
               "a player out of play gains nothing");
}

static void check_match_end_reason(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    /* A team match with no score limit keeps the score check off the options. */
    g_gameSettings.counters.teams = 1;

    g_gameSettings.laps = 1;
    g_gameSettings.counters.timeLimit = 0.0f;
    Test_Check(Frontend_GetMatchEndReason() == MATCH_END_TIME_UP,
               "a timed match out of time ends by time");
    g_gameSettings.counters.timeLimit = -1.0f;
    g_currentResultMode.kind = INT_MAX;
    Test_Check(Frontend_GetMatchEndReason() == 0, "a clock with no limit is not up");

    static const s8 untimed[] = {SCHAR_MIN, -1, 0};
    g_gameSettings.counters.timeLimit = 0.0f;
    for (size_t i = 0; i < COUNT_OF(untimed); i++) {
        g_gameSettings.laps = untimed[i];
        Test_Check(Frontend_GetMatchEndReason() == 0, "an untimed match does not end by time");
    }
    static const int kinds[] = {INT_MIN, -1, 0, 1, 2, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(kinds); i++) {
        g_currentResultMode.kind = kinds[i];
        Test_Check(Frontend_GetMatchEndReason() == 0, "no target, no players, no end");
    }
    g_currentResultMode.kind = 0;
    g_gameSettings.counters.otherLimit = 10;
    g_gameSettings.playerSettings[0].rank = 2;
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_TeamTotal(2, 0, 10);
    Test_Check(G_MatchReached(0), "a team at the flag limit ends the match");
    G_RolesEnd();
    Test_Check(Frontend_GetMatchEndReason() == MATCH_END_POINT_TARGET,
               "the results know the limit when the match is gone");
}

/* The simulation steps by the length of any tick, and refuses a length that is none. */
static void check_tick_length(void) {
    static const double rates[] = {1.0, 30.0, 37.0, 60.0, 120.0, 240.0, 984.0};
    for (size_t i = 0; i < COUNT_OF(rates); i++) {
        Test_Check(Game_IsTickLength(1.0 / rates[i]), "any tick rate is taken");
        Test_Check(fabs((double)Game_StepUnits(1.0 / rates[i]) * rates[i] - 15.0) < 1e-4,
                   "a second of ticks passes fifteen units");
    }
    static const double none[] = {0.0, -1.0 / 60.0, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < COUNT_OF(none); i++) {
        Test_Check(!Game_IsTickLength(none[i]), "a tick of no length is refused");
    }
}

int main(void) {
    /* The cup draws and the random seats read the shared generator, seeded so every run draws the
     * same. */
    Com_RngReseed(7);
    check_arena_lookups();
    check_cups();
    check_setup_rows();
    check_random_seats();
    check_loadout_page();
    check_badges_and_ranks();
    check_match_end_reason();
    check_tick_length();
    return 0;
}
