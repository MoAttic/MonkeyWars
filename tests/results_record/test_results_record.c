/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Opening the match results records the finished match once: kills and deaths, then the win and the arena of the first row,
 * then the medals, which already count this match and show in the table until the next match. The real game records. The card
 * and the screen stack are stand ins that note their calls. */
#include <string.h>

#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "audio/s_events.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

extern void Player_InitializeProfiles(void);
extern void G_ResultsFrameTick(double seconds);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

enum { SLOTS = 8, ARENA = 6, BOSS_ARENA = 9, SHOTS = 80, CAP = 99999, NO_TEAM = 0xFF, MODE_TWO_PLAYER_TRIAL = 2 };

/** Medals of the match: two wins in the arena, five suicides, a thousand kills and a match with no death. */
enum { MEDAL_ARENA = ARENA, MEDAL_SUICIDES = 39, MEDAL_KILLS = 41, MEDAL_NO_DEATH = 44 };

/** The menu archive pictures of those medals. */
enum { PICTURE_ARENA = 113, PICTURE_SUICIDES = 146, PICTURE_KILLS = 148, PICTURE_NO_DEATH = 105 };

/** The first weapon level, in profile bytes counted from the first medal bit. Two medals raise it to 2. */
enum { FIRST_WEAPON_LEVEL = 13 };

static int s_top, s_opens, s_saves, s_cuts, s_cue;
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
    if (owner == s_top) {
        s_top = -1;
    }
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how)
{
    (void)how;
    s_cuts += owner == RESULTS_OWNER_WIPE;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner)
{
    Test_Check(owner == RESULTS_OWNER_WIPE, "only the sweep is rebuilt");
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice)
{
    (void)source;
    (void)voice;
    s_cue = (int)cue;
    return MOTECH_OK;
}

/** Ends the match and steps the sweep over it until the results page opens. */
static void open_results(void)
{
    const int opens = s_opens;
    const int cuts = s_cuts;
    s_cue = 0;
    Frontend_InitMatchResultsMenu();
    Test_Check(s_cuts == cuts + 1 && s_cue == 3715, "the whoosh sweeps the finished match");
    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); frame++) {
        G_ResultsFrameTick(SWEEP_FRAME);
        Test_Check(s_opens == opens, "no page opens under the sweep");
    }
    G_ResultsFrameTick(SWEEP_FRAME);
    Test_Check(s_opens == opens + 1, "the page opens when the sweep ends");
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
    return ((unsigned)g_localPlayerProfiles[player].achievementFlags[medal / 8] >> (unsigned)(medal % 8) & 1U) != 0;
}

/**
 * Requires the new medals of one row of the results table.
 * @param row The row, 0 for the best player.
 * @param first The picture of the first medal, or 0 for none.
 * @param second The picture of the second medal, or 0 for none.
 */
static void row_medals(int row, int first, int second)
{
    ResultsView view;
    G_ResultsSnapshot(&view);
    Test_Check(row < view.seats, "the table holds the row");
    const ResultsSeat *seat = &view.seat[row];
    Test_Check(seat->medals == (first != 0) + (second != 0) && seat->medal[0] == first && seat->medal[1] == second,
               "the row shows the medals this match gave");
}

/**
 * Requires the title under the name of one row of the results table.
 * @param row The row, 0 for the best player.
 * @param title The title.
 */
static void row_title(int row, const char *title)
{
    ResultsView view;
    G_ResultsSnapshot(&view);
    Test_Check(row < view.seats && strcmp(view.seat[row].title, title) == 0, title);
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

/** What a seat did in the match: frags and deaths by others. */
typedef struct {
    int frags, deaths;
} Tally;

/**
 * Seats a player who fired enough shots for a medal.
 * @param slot The settings slot.
 * @param bot 1 for a bot, 0 for a human.
 * @param tally The frags and deaths.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *seat(int slot, int bot, Tally tally)
{
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    record->enabled = 1;
    record->locked = (u8)bot;
    record->rank = NO_TEAM;
    record->score = (s16)tally.frags;
    record->unknown02 = (s16)tally.deaths;
    g_playerCountedShots[slot] = SHOTS;
    return record;
}

/** The winner gets the win and the arena, a player of a card the kills and deaths, and each human its medals. */
static void two_humans(void)
{
    match();
    seat(0, 0, (Tally){12, 3});
    seat(1, 0, (Tally){5, 0})->total = 5;
    seat(7, 1, (Tally){2, 9});
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].plays[ARENA] = 1;
    g_localPlayerProfiles[0].wins = 995;
    open_results();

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
    row_medals(0, PICTURE_ARENA, PICTURE_KILLS);
    row_medals(1, PICTURE_SUICIDES, PICTURE_NO_DEATH);
    row_medals(2, 0, 0);
    row_title(0, "NEWCOMER");
    row_title(1, "NEWCOMER");
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        const u8 *bytes = (const u8 *)&g_localPlayerProfiles[player] + offsetof(Profile, achievementFlags);
        Test_Check(bytes[FIRST_WEAPON_LEVEL] == (player < 2 ? 2 : bytes[FIRST_WEAPON_LEVEL + 1]),
                   "two medals raise the first weapon and no other profile");
    }
    Test_Check(s_saves == 0, "a match that is no trial writes no card");

    open_results();
    row_medals(0, 0, 0);
    row_medals(1, 0, 0);
}

/** Two teams of one total tie: the win goes to the first row, the human of the lower slot, whatever the team numbers are. */
static void tied_teams(void)
{
    match();
    g_currentResultMode.kind = RESULTS_GOAL_TEAM_FRAGS;
    seat(0, 0, (Tally){4, 2})->rank = 1;
    seat(1, 0, (Tally){9, 2})->rank = 0;
    g_gameSettings.counters.scores[0] = 9;
    g_gameSettings.counters.scores[1] = 9;
    open_results();
    Test_Check(count_of(0, BADGES_STAT_WINS) == 1 && count_of(1, BADGES_STAT_WINS) == 0, "the lower slot stands first in a tie");
}

/** The medals of a profile raise its title through all twenty, at the counts the cartridge uses. */
static void titles(void)
{
    static const struct {
        const char *title;
        int medals; /* the lowest count that gives it */
    } ranks[] = {
        {"NOVICE", 0},     {"NEWCOMER", 2},   {"GRUNT", 4},     {"SCOUT", 6},     {"BRAVE", 8},
        {"TRACKER", 10},   {"HUNTER", 12},    {"WARRIOR", 14},  {"DARKLING", 16}, {"SEEKER", 18},
        {"ASSASSIN", 20},  {"BANE", 22},      {"WARLORD", 25},  {"DEATHWIND", 28}, {"CONQUEROR", 31},
        {"MASTER", 34},    {"TYRANT", 37},    {"WARSLAVE", 40}, {"GODHAND", 45},  {"CHIEFTAIN", 50},
    };
    match();
    seat(0, 0, (Tally){0, 0});
    int held = 0;
    for (size_t i = 0; i < sizeof ranks / sizeof ranks[0]; i++) {
        for (; held < ranks[i].medals; held++) {
            Defs_SetBitValue(g_localPlayerProfiles[0].achievementFlags, held, 1);
        }
        row_title(0, ranks[i].title);
    }
}

/** A bot in the first row takes no win, and the humans still earn their medals. */
static void bot_wins(void)
{
    match();
    seat(0, 0, (Tally){4, 2});
    seat(1, 0, (Tally){3, 0});
    seat(6, 1, (Tally){20, 0});
    open_results();
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        Test_Check(count_of(player, BADGES_STAT_WINS) == 0, "no human wins a match a bot won");
    }
    Test_Check(!medal(0, MEDAL_NO_DEATH) && medal(1, MEDAL_NO_DEATH), "the medal goes to the human who never died");
    row_medals(0, 0, 0);
    row_medals(1, 0, 0);
    row_medals(2, PICTURE_NO_DEATH, 0);
}

/** One human against bots wins the match and earns no arena and no medal, which need two humans. */
static void one_human(void)
{
    match();
    seat(0, 0, (Tally){9, 0})->total = 5;
    seat(6, 1, (Tally){1, 0});
    seat(7, 1, (Tally){1, 0});
    open_results();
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
        seat(0, 0, (Tally){12, 3});
        seat(1, 0, (Tally){5, 0});
        g_localPlayerProfiles[0].player = 0;
        open_results();
        Test_Check(count_of(0, BADGES_STAT_KILLS) == 12 && count_of(0, BADGES_STAT_DEATHS) == 3, "a trial adds its kills and deaths");
        Test_Check(count_of(0, BADGES_STAT_WINS) == 0 && !medal(1, MEDAL_NO_DEATH), "a trial gives no match win and no match medal");
        row_medals(0, 0, 0);
        row_medals(1, 0, 0);
        Test_Check(s_saves == won, "only a won trial writes the card");
    }
    Test_Check(s_saved.wins == 12 && s_saved.deaths == 3, "the card holds the kills and deaths of the trial");
}

/** The counts stop at their cap, and a match with no player changes nothing. */
static void limits(void)
{
    match();
    seat(0, 0, (Tally){12, 3});
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].wins = CAP - 1;
    g_localPlayerProfiles[0].kills = CAP;
    g_localPlayerProfiles[0].deaths = CAP - 3;
    open_results();
    Test_Check(count_of(0, BADGES_STAT_KILLS) == CAP && count_of(0, BADGES_STAT_WINS) == CAP && count_of(0, BADGES_STAT_DEATHS) == CAP,
               "each count stops at its cap");

    match();
    open_results();
    for (int player = 0; player < BADGES_PLAYERS; player++) {
        Test_Check(count_of(player, BADGES_STAT_WINS) == 0 && count_of(player, BADGES_STAT_MEDALS) == 0, "no player, no record");
    }
}

int main(void)
{
    two_humans();
    tied_teams();
    titles();
    bot_wins();
    one_human();
    trial();
    limits();
    return 0;
}
