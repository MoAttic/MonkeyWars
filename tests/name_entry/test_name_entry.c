/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The name entry of the multiplayer setup: eight characters at most, a cursor inside them and spinners for four players
 * only. Its blink timer and the game over timer run for the same time at a high and a low frame rate. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

extern s32 Setup_AppendNameCharacter(MenuBuildEntry *textEntry, MenuRules *menuRules);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);
extern char *Menu_GetDynamicItemText(MenuBuildEntry *widget);

/* One player more than there are spinners, so that the fifth is a real player with none. */
enum { PLAYERS = 5, SPINNERS = 4, HIGHLIGHT = 0x1800000 };

static int s_left, s_right, s_resets;

/** Stands in for the left key. */
int Control_IsLeftPressed(struct ControllerProfile *object)
{
    (void)object;
    return s_left;
}

/** Stands in for the right key. */
int Control_IsRightPressed(struct ControllerProfile *object)
{
    (void)object;
    return s_right;
}

/** Stands in for the reset of the match. */
void Match_ResetMatchControllerState(void *session)
{
    (void)session;
    s_resets++;
}

static SharedPlayer players[PLAYERS];
static NameSlotModel model;
static MenuBuildState menu;

static void reset(int player)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
    memset(&model, 0, sizeof model);
    memset(&menu, 0, sizeof menu);
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = PLAYERS;
    menu.selectionPlayer = &players[player];
    menu.entries = (MenuBuildEntry *)&model;
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of them. */
static bool same_bytes(const void *first, const void *second, size_t size)
{
    return memcmp(first, second, size) == 0;
}

static void append(int player, char letter)
{
    static u8 text;
    static void *resource;
    static MenuBuildEntry entry;
    static MenuRules rules;

    text = (u8)letter;
    resource = &text;
    entry.resource = (intptr_t)&resource;
    rules.player = &players[player];
    (void)Setup_AppendNameCharacter(&entry, &rules);
}

static void check_append(void)
{
    reset(1);
    for (int i = 0; i < 20; i++)
        append(1, (char)('A' + i));
    Test_Check(g_multiplayerNameEntryStates[1].count == 8 && g_multiplayerNameEntryStates[1].value == 8,
               "a name stops at eight characters");
    Test_Check(memcmp(g_multiplayerNameEntryStates[1].text, "ABCDEFGH", 9) == 0, "the first eight are kept");

    static NameSpinnerEntry before[SPINNERS];
    g_multiplayerNameEntryStates[2].value = 1000;
    memcpy(before, g_multiplayerNameEntryStates, sizeof before);
    append(2, 'Z');
    append(PLAYERS - 1, 'Z');
    Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before),
               "a bad cursor or a player with no spinner writes nothing");
    (void)Setup_AppendNameCharacter(nullptr, nullptr);
}

static void spin(int player, const char *name)
{
    reset(player);
    if (player < SPINNERS) {
        memset(g_gameSettings.playerSettings[player].name, ' ', 8);
        memcpy(g_gameSettings.playerSettings[player].name, name, strlen(name));
    }
    Setup_SetupNameSpinner(&menu);
}

static void check_spinner(void)
{
    spin(2, "ABC");
    Test_Check(g_multiplayerNameEntryStates[2].count == 3 && g_multiplayerNameEntryStates[2].value == 3,
               "trailing blanks are dropped");
    Test_Check(memcmp(g_multiplayerNameEntryStates[2].text, "ABC", 4) == 0, "the name is copied and ended");
    for (int part = 0; part < SPINNERS; part++)
        Test_Check(model.part[part].flags == (part == 2 ? HIGHLIGHT : 0), "only the player's slot is highlighted");

    spin(0, "ABCDEFGH");
    Test_Check(g_multiplayerNameEntryStates[0].count == 8 && g_multiplayerNameEntryStates[0].text[8] == 0,
               "a full name is kept whole");
    spin(0, "");
    Test_Check(g_multiplayerNameEntryStates[0].count == 0, "a blank name is empty");
    spin(0, "pat");
    Test_Check(g_multiplayerNameEntryStates[0].count == 0, "a name that starts like the default one is empty");

    reset(PLAYERS - 1);
    static NameSpinnerEntry before[SPINNERS];
    memset(g_multiplayerNameEntryStates, 0x5A, sizeof g_multiplayerNameEntryStates);
    memcpy(before, g_multiplayerNameEntryStates, sizeof before);
    Setup_SetupNameSpinner(&menu);
    (void)Setup_UpdateNameCursor(nullptr, &menu);
    Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before), "a fifth player has no spinner");
    Setup_SetupNameSpinner(nullptr);
    (void)Setup_UpdateNameCursor(nullptr, nullptr);
}

static void check_cursor(void)
{
    spin(1, "AB");
    menu.selected = 1;
    s_right = 1;
    (void)Setup_UpdateNameCursor(nullptr, &menu);
    Test_Check(g_multiplayerNameEntryStates[1].value == 2, "the cursor stops after the name");
    s_right = 0;
    s_left = 1;
    for (int i = 0; i < 5; i++)
        (void)Setup_UpdateNameCursor(nullptr, &menu);
    Test_Check(g_multiplayerNameEntryStates[1].value == 0, "the cursor stops at the start");
    s_left = 0;
}

/** The blink timer wraps each second and the game over timer of two seconds stops at zero, at any frame rate. */
static void check_rate(int hz)
{
    const float units = (float)GAME_TIME_UNITS_PER_SECOND;

    spin(0, "A");
    g_frameElapsedTime = units / (float)hz;
    for (int frame = 0; frame < hz * 5 / 2; frame++)
        (void)Setup_UpdateNameCursor(nullptr, &menu);
    const float timer = g_multiplayerNameEntryStates[0].timer;
    const float expected = units * (float)((hz * 5 / 2) % hz) / (float)hz;
    Test_Check(fabsf(timer - expected) < 0.05f, "the blink timer keeps the time of the frames");

    s_resets = 0;
    g_gameSettings.counters.m_GameOverTimer = 2.0f * units;
    for (int frame = 0; frame < hz; frame++)
        Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    Test_Check(fabsf(g_gameSettings.counters.m_GameOverTimer - units) < 0.05f, "half the delay is left after a second");
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 0 && s_resets == 0, "the match waits for the delay");
    for (int frame = 0; frame <= hz; frame++)
        Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "the delay stops at zero");
    Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 1 && s_resets == 1, "the match resets after the delay");
}

static s32 s_number = 10;

static void *number(void)
{
    return &s_number;
}

static void check_debug_text(void)
{
    static Shared_DebugField field;
    static MenuBuildEntry widget;

    field.type = 1;
    field.scale = 2.0f;
    field.get = (void *)number;
    widget.resource = (intptr_t)&field;
    Test_Check(strcmp(Menu_GetDynamicItemText(&widget), "5.00") == 0, "the value is scaled and formatted");
    static const int unknown[] = {-1, 9, INT32_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++) {
        field.type = unknown[i];
        Test_Check(strcmp(Menu_GetDynamicItemText(&widget), "0.00") == 0, "a value of no known type reads as zero");
    }
    field.get = nullptr;
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "a field with no reader has no text");
    Test_Check(Menu_GetDynamicItemText(nullptr)[0] == '\0', "no item has no text");
}

/** A damaged spinner, a player before the list and a menu with no entries write no name. */
static void check_hostile(void)
{
    static NameSpinnerEntry before[SPINNERS];
    static const s32 damaged[][2] = {{-1, 0}, {0, -1}, {INT32_MIN, 0}, {0, INT32_MAX}, {8, 0}, {0, 8}};
    for (size_t i = 0; i < sizeof damaged / sizeof damaged[0]; i++) {
        reset(0);
        g_multiplayerNameEntryStates[0].count = damaged[i][0];
        g_multiplayerNameEntryStates[0].value = damaged[i][1];
        memcpy(before, g_multiplayerNameEntryStates, sizeof before);
        append(0, 'Z');
        Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before), "a damaged spinner takes no character");
    }

    reset(0);
    g_gameSession.menu[0].m_Players = &players[1];
    memset(g_multiplayerNameEntryStates, 0x5A, sizeof g_multiplayerNameEntryStates);
    memcpy(before, g_multiplayerNameEntryStates, sizeof before);
    append(0, 'Z');
    Setup_SetupNameSpinner(&menu);
    (void)Setup_UpdateNameCursor(nullptr, &menu);
    Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before), "a player before the list has no spinner");
    Test_Check(model.part[0].flags == HIGHLIGHT, "and the first slot is highlighted");

    reset(0);
    menu.entries = nullptr;
    memcpy(before, g_multiplayerNameEntryStates, sizeof before);
    Setup_SetupNameSpinner(&menu);
    static MenuBuildEntry empty;
    static MenuRules rules;
    rules.player = &players[0];
    (void)Setup_AppendNameCharacter(&empty, &rules);
    Test_Check(same_bytes(before, g_multiplayerNameEntryStates, sizeof before), "a menu or an entry with nothing writes nothing");

    spin(0, "AB");
    menu.selected = 0;
    s_left = 1;
    (void)Setup_UpdateNameCursor(nullptr, &menu);
    s_left = 0;
    Test_Check(g_multiplayerNameEntryStates[0].value == 2, "the keys move no cursor on another row");

    g_gameSettings.counters.m_GameOverTimer = (float)GAME_TIME_UNITS_PER_SECOND;
    g_frameElapsedTime = 0.0f;
    Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == (float)GAME_TIME_UNITS_PER_SECOND, "no time passes in no time");
    g_frameElapsedTime = INFINITY;
    Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
    Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "an endless frame stops at zero");
    g_frameElapsedTime = 0.0f;
}

/**
 * Runs the name entry checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_append();
    check_spinner();
    check_cursor();
    check_rate(984);
    check_rate(37);
    check_debug_text();
    check_hostile();
    puts("name entry: ok");
    return 0;
}
