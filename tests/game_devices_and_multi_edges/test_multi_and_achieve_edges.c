/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match qualification, achievement counts and
 * screen after the results, at the bounds of their seats, scores, modes and levels. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/EFFECTRENDER.H"
#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/ui_screen.h"
#include "test_check.h"
#include "match_roles.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern s32 Achieve_CountEarnedAchievements(s32 index);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

enum { SEATS = 4, MATCH_SEATS = 8 };

static int s_opened;
static int s_character_opens;

int UI_ScreenTop(int layer)
{
    (void)layer;
    return -1;
}

int UI_ScreenOpen(int owner)
{
    s_opened = owner;
    return MOTECH_OK;
}

int G_MenuOpenCharacterSelect(void)
{
    s_character_opens++;
    return MOTECH_OK;
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of them. */
static bool same_bytes(const void *first, const void *second, size_t size)
{
    return memcmp(first, second, size) == 0;
}

static void seat(int index, int enabled, int locked, int shots)
{
    g_gameSettings.playerSettings[index].enabled = enabled;
    g_gameSettings.playerSettings[index].locked = locked;
    g_playerCountedShots[index] = shots;
}

static void reset_match(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_playerCountedShots, 0, sizeof g_playerCountedShots[0] * MATCH_SEATS);
    g_gameSettings.laps = 1;
}

static void check_match_qualifies(void)
{
    reset_match();
    Test_Check(Achieve_MatchQualifies() == 0, "no seat does not qualify");
    seat(0, 1, 0, INT_MAX);
    Test_Check(Achieve_MatchQualifies() == 0, "one seat does not qualify");
    seat(MATCH_SEATS - 1, 1, 0, 75);
    Test_Check(Achieve_MatchQualifies() == 0, "seventy five shots are too few");
    seat(MATCH_SEATS - 1, 1, 0, 76);
    Test_Check(Achieve_MatchQualifies() == 1, "two seats of seventy six shots qualify, the last one included");
    seat(MATCH_SEATS - 1, 1, 1, 76);
    Test_Check(Achieve_MatchQualifies() == 0, "a bot seat does not count");
    for (int i = 0; i < MATCH_SEATS; i++)
        seat(i, 1, 0, 76);
    Test_Check(Achieve_MatchQualifies() == 1, "a full match qualifies");
    g_gameSettings.laps = 0;
    g_gameSettings.players = 0;
    Test_Check(Achieve_MatchQualifies() == 0, "a match with no limit does not qualify");
    g_gameSettings.players = 1;
    Test_Check(Achieve_MatchQualifies() == 1, "either limit is enough");
}

static void check_match_counters(void)
{
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    reset_match();
    seat(0, 1, 0, 76);
    seat(1, 1, 0, 76);
    g_gameSettings.laps = 9;
    Match_UpdateMatchCounters(SEATS - 1, 0);
    Test_Check(g_localPlayerProfiles[SEATS - 1].plays[0] == 0, "a short match counts no play");
    g_gameSettings.laps = 10;
    for (int i = 0; i < 20; i++)
        Match_UpdateMatchCounters(SEATS - 1, 0);
    Test_Check(g_localPlayerProfiles[SEATS - 1].plays[0] == 5, "the plays of an arena stop at five");

    static Profile before[SEATS];
    memcpy(before, g_localPlayerProfiles, sizeof before);
    Match_UpdateMatchCounters(-1, 0);
    Match_UpdateMatchCounters(SEATS, 0);
    Match_UpdateMatchCounters(INT_MAX, 0);
    Test_Check(same_bytes(before, g_localPlayerProfiles, sizeof before),"a seat without a profile counts nothing");
}

static void check_achievement_counts(void)
{
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (s32 i = 0; i < SEATS; i++)
        Test_Check(Achieve_CountEarnedAchievements(i) == 0, "a new profile has none");
    for (int bit = 0; bit < 56; bit++)
        Defs_SetBitValue(g_localPlayerProfiles[SEATS - 1].achievementFlags, bit, 1);
    Test_Check(Achieve_CountEarnedAchievements(SEATS - 1) == 50, "fifty flags count and the spare bits do not");
    Test_Check(Achieve_CountEarnedAchievements(SEATS - 2) == 0, "a neighbour keeps its own count");
    Test_Check(Achieve_CountEarnedAchievements(-1) == 0 && Achieve_CountEarnedAchievements(SEATS) == 0,
               "a seat without a profile counts none");
}

static void check_post_result_screen(void)
{
    enum { MAIN = 3, CHARACTER = 0, CATALOG = 10 };
    static const struct { s32 won, level, mode, screen; } rows[] = {
        {1, 35, 1, CHARACTER}, {1, INT_MAX, 1, CHARACTER}, {1, 35, 0, MAIN},       {1, 35, 2, MAIN},
        {1, 35, 4, MAIN},      {1, 34, 1, CATALOG},        {1, 0, 1, CATALOG},     {1, INT_MIN, 1, CATALOG},
        {0, 35, 1, CATALOG},   {2, 35, 1, CATALOG},        {-1, INT_MAX, 2, CATALOG},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        memset(&g_gameSettings, 0, sizeof g_gameSettings);
        g_gameSettings.counters.humanWon = rows[i].won;
        Test_Roles(i % 2 == 0 ? ROLES_CAPTURE_THE_FLAG : ROLES_FRAG_TAG);
        g_gameSettings.controllerMode = (u8)rows[i].mode;
        g_selectedLevelId = rows[i].level;
        s_opened = 0;
        s_character_opens = 0;
        Achieve_SelectPostResultScreen();
        Test_Check(s_opened == rows[i].screen && s_character_opens == (rows[i].screen == CHARACTER),
                   "the win, level and mode pick the next screen");
        Test_Check(!G_CaptureRuns() && !G_FragTagRuns(),
                   "the match modes are cleared");
    }
}

/**
 * Runs the multiplayer and achievement checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_match_qualifies();
    check_match_counters();
    check_achievement_counts();
    check_post_result_screen();
    puts("multi and achieve edges: ok");
    return 0;
}
