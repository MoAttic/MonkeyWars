/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The multiplayer timers, name entry and variable text, and the match qualification, achievement counts and screen
 * after the results, at the bounds of their seats, scores, modes and levels. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/ui_screen.h"
#include "test_check.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern s32 Multi_CompleteGameOverDelay(void *menu, void *list);
extern void Multi_DecreaseGameOverTimer(void *entry, void *menu, void *list);
extern char *Menu_GetDynamicItemText(MenuBuildEntry *widget);
extern s32 Setup_AppendNameCharacter(MenuBuildEntry *entry, MenuRules *rules);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);
extern s32 Achieve_CountEarnedAchievements(s32 index);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern void *g_defaultPlayerNameOne;

enum { SEATS = 4, MATCH_SEATS = 8 };

static int s_resets;
static int s_opened;
static int s_character_opens;

void Match_ResetMatchControllerState(void *session)
{
    (void)session;
    s_resets++;
}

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

static void check_game_over_timer(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    s_resets = 0;
    g_gameSettings.counters.m_GameOverTimer = 0.001f;
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 0 && s_resets == 0, "a running timer waits");
    g_frameElapsedTime = 1000.0f;
    Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "the timer stops at zero");
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 1 && s_resets == 1, "zero completes the delay");
    g_gameSettings.counters.m_GameOverTimer = -1.0f;
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 1 && s_resets == 2, "a negative timer is over");
}

static const void *s_value;

static void *read_value(void)
{
    return (void *)s_value;
}

static void check_variable_text(void)
{
    static const f32 real = -2.5f;
    static const s8 byte_low = INT8_MIN;
    static const s16 half_low = INT16_MIN;
    static const s32 word = 0;
    static const u8 byte_high = UINT8_MAX;
    static const u16 half_high = UINT16_MAX;
    static const u32 large = 1000000U;
    static const struct { u32 type; const void *value; const char *text; } rows[] = {
        {0, &real, "-2.50"},      {1, &word, "0.00"},          {3, &byte_low, "-128.00"},
        {4, &half_low, "-32768.00"}, {6, &byte_high, "255.00"}, {7, &half_high, "65535.00"},
        {8, &large, "1000000.00"}, {9, &large, "0.00"},        {UINT32_MAX, &large, "0.00"},
    };
    static Shared_DebugField field;
    static MenuBuildEntry widget;

    memset(&field, 0, sizeof field);
    memset(&widget, 0, sizeof widget);
    widget.resource = (intptr_t)&field;
    field.scale = 1.0f;
    field.get = (void *)read_value;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        field.type = rows[i].type;
        s_value = rows[i].value;
        Test_Check(strcmp(Menu_GetDynamicItemText(&widget), rows[i].text) == 0, "each value type formats its value");
    }
    s_value = nullptr;
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "no value gives no text");
    field.get = nullptr;
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "no reader gives no text");
    Test_Check(Menu_GetDynamicItemText(nullptr)[0] == '\0', "no widget gives no text");
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of them. */
static bool same_bytes(const void *first, const void *second, size_t size)
{
    return memcmp(first, second, size) == 0;
}

static void check_name_entry(void)
{
    static SharedPlayer players[SEATS + 2];
    static u8 letter = 'A';
    static void *letter_pointer = &letter;
    static u8 default_name[] = "PLAYER";
    static NameSlotModel model;
    static MenuBuildEntry entry;
    static MenuRules rules;
    static MenuBuildState menu;

    memset(&entry, 0, sizeof entry);
    memset(&rules, 0, sizeof rules);
    memset(&menu, 0, sizeof menu);
    memset(&model, 0, sizeof model);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
    g_gameSession.menu[0].m_Players = &players[1];
    g_defaultPlayerNameOne = default_name;
    entry.resource = (intptr_t)&letter_pointer;

    rules.player = &players[SEATS];
    for (int i = 0; i < 10; i++)
        Setup_AppendNameCharacter(&entry, &rules);
    Test_Check(g_multiplayerNameEntryStates[3].count == 8 && g_multiplayerNameEntryStates[3].value == 8,
               "the last seat takes eight characters and no more");
    Test_Check(strcmp((const char *)g_multiplayerNameEntryStates[3].text, "AAAAAAAA") == 0, "the name is terminated");
    Test_Check(Setup_AppendNameCharacter(nullptr, &rules) == 0 && Setup_AppendNameCharacter(&entry, nullptr) == 0,
               "a missing entry or rule is refused");

    struct NameSpinnerEntry before[SEATS];
    memcpy(before, g_multiplayerNameEntryStates, sizeof before);
    rules.player = &players[0];
    Setup_AppendNameCharacter(&entry, &rules);
    rules.player = &players[SEATS + 1];
    Setup_AppendNameCharacter(&entry, &rules);
    Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before),"a seat outside the four is refused");

    menu.entries = (MenuBuildEntry *)&model;
    menu.selectionPlayer = &players[2];
    memcpy(g_gameSettings.playerSettings[1].name, "AB C    ", 8);
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 4 && g_multiplayerNameEntryStates[1].value == 4 &&
                   strcmp((const char *)g_multiplayerNameEntryStates[1].text, "AB C") == 0,
               "trailing blanks are dropped and inner ones kept");
    memcpy(g_gameSettings.playerSettings[1].name, "        ", 8);
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 0, "a blank name is empty");
    memcpy(g_gameSettings.playerSettings[1].name, "ABCDEFGH", 8);
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 8, "a full name is kept");
    memcpy(g_gameSettings.playerSettings[1].name, "PLAYER 2", 8);
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 0, "the default name starts empty");

    g_multiplayerNameEntryStates[1].timer = 0.0f;
    g_frameElapsedTime = 0.0f;
    menu.selected = 0;
    Setup_UpdateNameCursor(nullptr, &menu);
    Test_Check(g_multiplayerNameEntryStates[1].timer == 0.0f, "no time passes on a still frame");
    Test_Check(Setup_UpdateNameCursor(nullptr, nullptr) == 0, "a missing menu is refused");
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
        g_gameSettings.counters.m_bCTFOn = 1;
        g_gameSettings.counters.m_bFragTagOn = 1;
        g_gameSettings.controllerMode = (u8)rows[i].mode;
        g_selectedLevelId = rows[i].level;
        s_opened = 0;
        s_character_opens = 0;
        Achieve_SelectPostResultScreen();
        Test_Check(s_opened == rows[i].screen && s_character_opens == (rows[i].screen == CHARACTER),
                   "the win, level and mode pick the next screen");
        Test_Check(g_gameSettings.counters.m_bCTFOn == 0 && g_gameSettings.counters.m_bFragTagOn == 0,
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
    check_game_over_timer();
    check_variable_text();
    check_name_entry();
    check_match_qualifies();
    check_match_counters();
    check_achievement_counts();
    check_post_result_screen();
    puts("multi and achieve edges: ok");
    return 0;
}
