/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Opening the match results records the finished match once: kills and deaths, then the win and the arena of the first row,
 * then the medals, which already count this match. The real game records. The card and the screen stack are stand ins that
 * note their calls. */
#include <string.h>

#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);

enum { SLOTS = 8, ARENA = 6, BOSS_ARENA = 9, SHOTS = 80, CAP = 99999, NO_TEAM = 0xFF, MODE_TWO_PLAYER_TRIAL = 2 };

/** Medals of the match: two wins in the arena, five suicides, a thousand kills and a match with no death. */
enum { MEDAL_ARENA = ARENA, MEDAL_SUICIDES = 39, MEDAL_KILLS = 41, MEDAL_NO_DEATH = 44 };

/** The first weapon level, in profile bytes counted from the first medal bit. Two medals raise it to 2. */
enum { FIRST_WEAPON_LEVEL = 13 };

static int s_top, s_opens, s_saves;
static Profile s_saved;

int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    (void)slot;
    (void)profile;
    s_saves++;
    memcpy(&s_saved, record, sizeof s_saved);
    return MOTECH_OK;
}

int UI_ScreenTop(int layer)
{
    return layer == UI_LAYER_MENU ? s_top : -1;
}

int UI_ScreenOpen(int owner)
{
    s_top = owner;
    s_opens++;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner)
{
    (void)owner;
    s_top = -1;
    return MOTECH_OK;
}

/**
 * Reads one count of the player stats page.
 * @param player The player.
 * @param stat The count.
 * @return Its value.
 */
static int count_of(int player, int stat)
{
    int value = -1;
    Test_Check(G_BadgesStat(player, stat, &value) == MOTECH_OK, "the player stats page reads the count");
    return value;
}

/**
 * Tells whether a player holds a medal.
 * @param player The player.
 * @param medal The medal.
 * @return true when it does.
 */
static bool medal(int player, int medal)
{
    return g_localPlayerProfiles[player].achievementFlags[medal / 8] >> (medal % 8) & 1;
}

/** Ends a deathmatch of ten minutes and twenty frags on its clock, with new profiles and no player yet. */
static void match(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    for (int slot = 0; slot < SLOTS; slot++) {
        g_playerCountedShots[slot] = 0;
    }
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    g_currentResultMode.kind = RESULTS_GOAL_DEATHMATCH;
    g_selectedLevelId = ARENA;
    s_top = -1;
    s_opens = 0;
    s_saves = 0;
}

/**
 * Seats a player who fired enough shots for a medal.
 * @param slot The settings slot.
 * @param bot 1 for a bot, 0 for a human.
 * @param frags The frags.
 * @param deaths The deaths by others.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *seat(int slot, int bot, int frags, int deaths)
{
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    record->enabled = 1;
    record->locked = (u8)bot;
    record->rank = NO_TEAM;
    record->score = (s16)frags;
    record->unknown02 = (s16)deaths;
    g_playerCountedShots[slot] = SHOTS;
    return record;
}

/** The winner gets the win and the arena, a player of a card the kills and deaths, and each human its medals. */
static void two_humans(void)
{
    match();
    seat(0, 0, 12, 3);
    seat(1, 0, 5, 0)->total = 5;
    seat(7, 1, 2, 9);
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].plays[ARENA] = 1;
    g_localPlayerProfiles[0].wins = 995;
    Frontend_InitMatchResultsMenu();

    Test_Check(s_top == RESULTS_OWNER_RESULTS && s_opens == 1, "the match results open");
    Test_Check(count_of(0, BADGES_STAT_KILLS) == 1007 && count_of(0, BADGES_STAT_DEATHS) == 3, "the kills and deaths are added");
    Test_Check(count_of(1, BADGES_STAT_KILLS) == 0 && count_of(1, BADGES_STAT_DEATHS) == 0, "a guest keeps no kills or deaths");
    Test_Check(count_of(0, BADGES_STAT_WINS) == 1 && count_of(1, BADGES_STAT_WINS) == 0, "the first row wins the match");
    Test_Check(g_localPlayerProfiles[0].plays[ARENA] == 2 && g_localPlayerProfiles[1].plays[ARENA] == 0,
               "the winner counts the arena");
    Test_Check(medal(0, MEDAL_ARENA) && medal(0, MEDAL_KILLS) && count_of(0, BADGES_STAT_MEDALS) == 2,
               "the medals of the winner count this win and these kills");
    Test_Check(medal(1, MEDAL_SUICIDES) && medal(1, MEDAL_NO_DEATH) && count_of(1, BADGES_STAT_MEDALS) == 2,
               "the other human earns its own medals");
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        const u8 *bytes = (const u8 *)&g_localPlayerProfiles[player] + offsetof(Profile, achievementFlags);
        Test_Check(bytes[FIRST_WEAPON_LEVEL] == (player < 2 ? 2 : bytes[FIRST_WEAPON_LEVEL + 1]),
                   "two medals raise the first weapon and no other profile");
    }
    Test_Check(s_saves == 0, "a match that is no trial writes no card");
}

/** A bot in the first row takes no win, and the humans still earn their medals. */
static void bot_wins(void)
{
    match();
    seat(0, 0, 4, 2);
    seat(1, 0, 3, 0);
    seat(6, 1, 20, 0);
    Frontend_InitMatchResultsMenu();
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        Test_Check(count_of(player, BADGES_STAT_WINS) == 0, "no human wins a match a bot won");
    }
    Test_Check(!medal(0, MEDAL_NO_DEATH) && medal(1, MEDAL_NO_DEATH), "the medal goes to the human who never died");
}

/** One human against bots wins the match and earns no arena and no medal, which need two humans. */
static void one_human(void)
{
    match();
    seat(0, 0, 9, 0)->total = 5;
    seat(6, 1, 1, 0);
    seat(7, 1, 1, 0);
    Frontend_InitMatchResultsMenu();
    Test_Check(count_of(0, BADGES_STAT_WINS) == 1, "a win against bots is a win");
    Test_Check(g_localPlayerProfiles[0].plays[ARENA] == 0 && count_of(0, BADGES_STAT_MEDALS) == 0,
               "a match of one human gives no arena and no medal");
}

/** A two player trial adds kills and deaths, won or lost, and the card of a won one holds them. */
static void trial(void)
{
    for (int won = 0; won < 2; won++) {
        match();
        g_gameSettings.controllerMode = MODE_TWO_PLAYER_TRIAL;
        g_gameSettings.counters.humanWon = won;
        g_selectedLevelId = BOSS_ARENA;
        seat(0, 0, 12, 3);
        seat(1, 0, 5, 0);
        g_localPlayerProfiles[0].player = 0;
        Frontend_InitMatchResultsMenu();
        Test_Check(count_of(0, BADGES_STAT_KILLS) == 12 && count_of(0, BADGES_STAT_DEATHS) == 3, "a trial adds its kills and deaths");
        Test_Check(count_of(0, BADGES_STAT_WINS) == 0 && !medal(1, MEDAL_NO_DEATH), "a trial gives no match win and no match medal");
        Test_Check(s_saves == won, "only a won trial writes the card");
    }
    Test_Check(s_saved.wins == 12 && s_saved.deaths == 3, "the card holds the kills and deaths of the trial");
}

/** The counts stop at their cap, and a match with no player changes nothing. */
static void limits(void)
{
    match();
    seat(0, 0, 12, 3);
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].wins = CAP - 1;
    g_localPlayerProfiles[0].kills = CAP;
    g_localPlayerProfiles[0].deaths = CAP - 3;
    Frontend_InitMatchResultsMenu();
    Test_Check(count_of(0, BADGES_STAT_KILLS) == CAP && count_of(0, BADGES_STAT_WINS) == CAP && count_of(0, BADGES_STAT_DEATHS) == CAP,
               "each count stops at its cap");

    match();
    Frontend_InitMatchResultsMenu();
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        Test_Check(count_of(player, BADGES_STAT_WINS) == 0 && count_of(player, BADGES_STAT_MEDALS) == 0, "no player, no record");
    }
}

int main(void)
{
    two_humans();
    bot_wins();
    one_human();
    trial();
    limits();
    return 0;
}
