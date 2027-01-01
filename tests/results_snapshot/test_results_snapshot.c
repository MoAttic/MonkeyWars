/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real results snapshot of a finished match: bots stand in the table beside humans, every number comes from the record
 * the cartridge page reads, the best player stands first for each goal, and tied teams stay in slot order. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/ARENA_ROTATION.H"
#include "assets/pack_cast.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/screens/results_screens.h"

enum { ROSTER = 17, NO_TEAM = 0xFF, BOT_TEAM = 4, EASY = 0, MEDIUM = 1, HARD = 2 };

/* The state the unit reads. */
Shared_World g_world;
struct Shared_Game g_gameSettings;
LevelGoal g_currentResultMode;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
struct PlayerSettingsOptionRow g_characterPortraitRecords[ROSTER];
static const char *s_lord = "LORD OF THE DEAD";
struct ResultsHeadingCharacter g_resultCharacterHeadings[ROSTER] = {[6] = {.name = (void *)&s_lord}};
int g_playerHitCounts[COM_SEAT_MAX];
int g_playerCountedShots[COM_SEAT_MAX];
int g_resultAchievementBadgeImages[52];

static const char *s_easy = "EASY", *s_medium = "MEDIUM", *s_hard = "HARD";
void *g_resultsRankTexts[] = {(void *)&s_easy, (void *)&s_medium, (void *)&s_hard};

static s32 s_reason;
static int s_quickmatch;

int Menu_IsQuickmatchMatch(void) {
    return s_quickmatch;
}

s32 Frontend_GetMatchEndReason(void) {
    return s_reason;
}

s32 Fighter_RosterRow(s32 character) {
    return character;
}

/** The profile rank of a human, one word per slot. */
char *Match_UpdateRankText(s32 index) {
    static char ranks[4][8] = {"NOVICE", "SCOUT", "HUNTER", "ELITE"};
    return ranks[index];
}

static const char *s_saved = "";
static TrialOutcome s_outcome;
static bool s_rotates, s_leads;

const char *Achieve_SaveText(void) {
    return s_saved;
}

const TrialOutcome *Achieve_TrialOutcome(void) {
    return &s_outcome;
}

bool Rotation_Runs(void) {
    return s_rotates;
}

bool Rotation_Leads(void) {
    return s_rotates && s_leads;
}

/**
 * Clears the match and picks its goal.
 * @param goal The goal.
 */
static void match(ResultsGoal goal) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(g_playerHitCounts, 0, sizeof g_playerHitCounts);
    memset(g_playerCountedShots, 0, sizeof g_playerCountedShots);
    for (int i = 0; i < ROSTER; i++) {
        g_characterPortraitRecords[i].portrait = RESULTS_PORTRAIT_FIRST + i;
    }
    Com_Text((char *)g_world.resources.levelNameBuffer, sizeof g_world.resources.levelNameBuffer, "Bomb Shelter");
    g_currentResultMode.kind = goal;
    s_reason = MATCH_END_TIME_UP;
}

/**
 * Seats a human.
 * @param slot The settings slot, which is the profile too.
 * @param name The profile name.
 * @param frags The frags.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *human(int slot, const char *name, int frags) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    record->enabled = 1;
    record->character = (s8)slot;
    record->rank = NO_TEAM;
    record->score = (s16)frags;
    memcpy(g_localPlayerProfiles[slot].name, name, strlen(name)); /* a name of eight letters has no terminator */
    return record;
}

/**
 * Seats a bot.
 * @param slot The settings slot.
 * @param name The name of the bot.
 * @param difficulty EASY, MEDIUM or HARD.
 * @param frags The frags.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *bot(int slot, const char *name, int difficulty, int frags) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    record->enabled = 1;
    record->locked = 1;
    record->character = (s8)slot;
    record->rank = BOT_TEAM;
    record->team = (u8)difficulty;
    record->score = (s16)frags;
    Com_Text((char *)record->name, sizeof record->name, "%s", name);
    return record;
}

/**
 * Requires the names of a table, best first.
 * @param view The snapshot.
 * @param names The names, ended by nullptr.
 */
static void order(const ResultsView *view, const char *const *names) {
    int count = 0;
    for (; names[count]; count++) {
        Test_Check(count < view->seats && strcmp(view->seat[count].name, names[count]) == 0, names[count]);
    }
    Test_Check(view->seats == count, "the table holds every player");
}

/** A Quickmatch of one human and three bots fills four rows from the records the cartridge page reads. */
static void quickmatch(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    Shared_PlayerSettingsRecord *me = human(0, "PLAYER 1", 7);
    me->unknown02 = 4; /* killed by others */
    me->total = 2;     /* killed by itself */
    me->killsNormal[5] = 90;
    me->deathsNormal[5] = 91;
    g_playerCountedShots[0] = 80;
    g_playerHitCounts[0] = 30;
    bot(7, "Mantid", HARD, 12)->unknown02 = 3;
    bot(6, "Raptor", EASY, 7);
    bot(5, "Bastille", MEDIUM, 9);
    G_ResultsSnapshot(&view);

    order(&view, (const char *const[]){"MANTID", "BASTILLE", "PLAYER 1", "RAPTOR", nullptr});
    Test_Check(strcmp(view.level, "Bomb Shelter") == 0 && view.goal == RESULTS_GOAL_DEATHMATCH, "the level and the goal");
    Test_Check(view.save[0] == '\0', "nobody came from a card and nothing was saved");
    Test_Check(strcmp(view.seat[0].title, "HARD") == 0 && strcmp(view.seat[1].title, "MEDIUM") == 0 &&
                   strcmp(view.seat[2].title, "NOVICE") == 0 && strcmp(view.seat[3].title, "EASY") == 0,
               "a bot shows its difficulty and a human its rank");
    const ResultsSeat *seat = &view.seat[2];
    Test_Check(seat->frags == 7 && seat->deaths == 6 && seat->hit_percent == 37, "frags, both kinds of death and the hit rate");
    Test_Check(seat->portrait == RESULTS_PORTRAIT_FIRST && seat->team == RESULTS_TEAM_NONE, "the portrait, and no team");
    Test_Check(view.seat[0].portrait == RESULTS_PORTRAIT_FIRST + 7 && view.seat[0].deaths == 3 && view.seat[0].hit_percent == 0,
               "a bot has a portrait, deaths and no hit rate without a shot");
}

/** Frag tag ranks by tags after the clock or the tag limit ends it, and by frags after the frag limit does. */
static void frag_tag(void) {
    ResultsView view;
    match(RESULTS_GOAL_FRAG_TAG);
    human(0, "ANA", 9)->resultScore = 1;
    bot(7, "Syra", EASY, 2)->resultScore = 5;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SYRA", "ANA", nullptr});
    Test_Check(view.seat[0].objective == 5 && view.seat[1].objective == 1, "the tags show");
    s_reason = MATCH_END_TAG_LIMIT;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SYRA", "ANA", nullptr});
    s_reason = MATCH_END_SCORE_LIMIT;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"ANA", "SYRA", nullptr});
}

/** A team game keeps teams together, the best team first. */
static void teams(void) {
    ResultsView view;
    match(RESULTS_GOAL_TEAM_FRAGS);
    human(0, "ANA", 20)->rank = 1;
    human(1, "BEN", 3)->rank = 0;
    bot(7, "Syra", EASY, 8)->rank = 0;
    bot(6, "Raptor", EASY, 1)->rank = 1;
    g_gameSettings.counters.scores[0] = 30;
    g_gameSettings.counters.scores[1] = 21;
    g_gameSettings.counters.counts[1] = 99;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SYRA", "BEN", "ANA", "RAPTOR", nullptr});
    Test_Check(view.seat[0].team == 0 && view.seat[2].team == 1, "the teams");
    g_gameSettings.counters.scores[1] = 30;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"ANA", "BEN", "RAPTOR", "SYRA", nullptr});

    match(RESULTS_GOAL_FLAGS);
    human(0, "ANA", 9)->rank = 0;
    bot(7, "Syra", EASY, 1)->rank = 1;
    g_gameSettings.playerSettings[7].resultAlternate = 2;
    g_gameSettings.counters.scores[0] = 50;
    g_gameSettings.counters.counts[1] = 2;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SYRA", "ANA", nullptr});
    Test_Check(view.seat[0].objective == 2, "the captured flags show");
}

/**
 * Teams of one total stand in slot order, not by team number. Only neighbours of one team change places by score, and a
 * player of no team keeps its slot order below every team.
 */
static void tied_teams(void) {
    static const ResultsGoal goals[] = {RESULTS_GOAL_TEAM_FRAGS, RESULTS_GOAL_FLAGS};
    ResultsView view;
    for (size_t g = 0; g < sizeof goals / sizeof goals[0]; g++) {
        match(goals[g]);
        human(0, "ANA", 3)->rank = 1;
        human(1, "BEN", 9)->rank = 1;
        bot(6, "Raptor", EASY, 5)->rank = 0;
        bot(7, "Syra", EASY, 20)->rank = 1;
        for (int team = 0; team < 2; team++) {
            g_gameSettings.counters.scores[team] = 32;
            g_gameSettings.counters.counts[team] = 2;
        }
        G_ResultsSnapshot(&view);
        order(&view, (const char *const[]){"BEN", "ANA", "RAPTOR", "SYRA", nullptr});
        Test_Check(view.seat[0].team == 1 && view.seat[2].team == 0, "the first row is of the later team");
    }
    match(RESULTS_GOAL_TEAM_FRAGS);
    human(0, "ANA", 1);
    human(1, "BEN", 9);
    bot(7, "Syra", EASY, 0)->rank = 3;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SYRA", "ANA", "BEN", nullptr});
}

/** A match of one player has one row, and players of one score keep their slots. */
static void shared_score(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    human(0, "ANA", 5);
    G_ResultsSnapshot(&view);
    Test_Check(view.seats == 1, "one player has one row");
    bot(7, "Syra", EASY, 5);
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"ANA", "SYRA", nullptr});
}

/** The page names a save. A bot of no known difficulty leaves no seat, and a slot past the profiles holds a bot. */
static void save_and_refusals(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    human(0, "ANA", 5);
    s_saved = "PLAYER SAVED";
    G_ResultsSnapshot(&view);
    Test_Check(strcmp(view.save, "PLAYER SAVED") == 0, "the page says how the save went");
    bot(7, "Syra", HARD + 1, 1);
    G_ResultsSnapshot(&view);
    Test_Check(view.seats == 0, "a difficulty past HARD is refused");
    match(RESULTS_GOAL_DEATHMATCH);
    g_gameSettings.playerSettings[IN_PLAYERS].enabled = 1;
    G_ResultsSnapshot(&view);
    Test_Check(view.seats == 1, "an unlocked seat past the profiles is a bot");
}

/** A pack character shows its title, cut to the room of the table, and its own picture. */
static void pack_bot(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    bot(7, "Scout Of", EASY, 3)->look = 1;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"SCOUT OF THE YARD", nullptr});
    Test_Check(view.seat[0].portrait == PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST, "the picture of the pack");
}

/** A champion stands in the table under the whole name of its character, and the same fighter as a bot under its costume's. */
static void champion(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    bot(6, "MAGGOT", HARD, 3)->controlMode = 2;
    bot(7, "MAGGOT", HARD, 2)->character = 6;
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"LORD OF THE DEAD", "MAGGOT", nullptr});
}

/** Eight seats with the lowest and highest frags, a perfect hit rate and a level name that fills its bytes. */
static void full_table(void) {
    static const char *const humans[] = {"ANA", "BEN", "CAL", "DEE"};
    static const char *const bots[] = {"Eel", "Fox", "Gnu", "Hog"};
    static const int human_frags[] = {INT16_MIN, 0, INT16_MAX, -1};
    static const int bot_frags[] = {1, INT16_MAX, INT16_MIN, 2};
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    for (int i = 0; i < 4; i++) {
        human(i, humans[i], human_frags[i]);
        bot(4 + i, bots[i], EASY, bot_frags[i]);
    }
    g_playerCountedShots[2] = 1000;
    g_playerHitCounts[2] = 1000;
    memset(g_world.resources.levelNameBuffer, 'A', sizeof g_world.resources.levelNameBuffer);
    G_ResultsSnapshot(&view);
    order(&view, (const char *const[]){"CAL", "FOX", "HOG", "EEL", "BEN", "DEE", "ANA", "GNU", nullptr});
    Test_Check(view.seats == 8 && view.seat[0].frags == INT16_MAX && view.seat[7].frags == INT16_MIN,
               "eight seats hold frags of the whole range");
    Test_Check(view.seat[0].hit_percent == 100, "every shot a hit is 100");
    Test_Check(strlen(view.level) == 63, "a level name of every byte still ends");
}

/** A match with every seat taken shows every fighter, the best first. */
static void every_seat(void) {
    ResultsView view;
    match(RESULTS_GOAL_DEATHMATCH);
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        bot(i, "Syra", EASY, i)->character = (s8)(i % 15); /* seats share the roster's first fifteen characters */
    }
    G_ResultsSnapshot(&view);
    Test_Check(view.seats == RESULTS_MAX_SEATS, "the table holds every seat of a match");
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        Test_Check(view.seat[i].frags == RESULTS_MAX_SEATS - 1 - i, "the most frags stand first");
    }
}

/** A mode past the cartridge kinds shows the goal its teams give, and ranks a team past the five totals by its players. */
static void new_modes(void) {
    ResultsView view;
    match(RESULTS_GOAL_COUNT);
    human(0, "ANA", 1);
    human(1, "BEN", 3);
    G_ResultsSnapshot(&view);
    Test_Check(view.goal == RESULTS_GOAL_DEATHMATCH, "a mode without teams shows single players");
    order(&view, (const char *const[]){"BEN", "ANA", nullptr});
    match(RESULTS_GOAL_COUNT);
    g_gameSettings.counters.teams = 1;
    human(0, "ANA", 1)->rank = 0;
    g_gameSettings.counters.scores[0] = 1;
    human(1, "BEN", 3)->rank = 6;
    human(2, "CAL", 2)->rank = 0xFF;
    G_ResultsSnapshot(&view);
    Test_Check(view.goal == RESULTS_GOAL_TEAM_FRAGS, "a mode with teams shows teams");
    order(&view, (const char *const[]){"BEN", "ANA", "CAL", nullptr});
}

/** Every mode has the buttons of its own places, and none of them saves. */
static void buttons(void) {
    enum { MATCH = 0, ONE = 1, TWO = 2, TIMED = 3, FEST = 4, RUN = 5 };
    static const struct {
        int mode, quick;
        bool rotates, leads;
        int rows, row[RESULTS_MAX_ROWS];
    } cases[] = {
        {MATCH, 0, false, false, 3, {RESULTS_ROW_REMATCH, RESULTS_ROW_ARENAS, RESULTS_ROW_QUIT}},
        {MATCH, 0, true, true, 3, {RESULTS_ROW_NEXT, RESULTS_ROW_ARENAS, RESULTS_ROW_QUIT}},
        {MATCH, 0, true, false, 2, {RESULTS_ROW_ARENAS, RESULTS_ROW_QUIT}},
        {MATCH, 1, false, false, 2, {RESULTS_ROW_NEXT, RESULTS_ROW_QUIT}},
        {ONE, 0, false, false, 2, {RESULTS_ROW_CONTINUE, RESULTS_ROW_QUIT}},
        {TWO, 0, false, false, 2, {RESULTS_ROW_CONTINUE, RESULTS_ROW_QUIT}},
        {TIMED, 0, false, false, 2, {RESULTS_ROW_CONTINUE, RESULTS_ROW_QUIT}},
        {FEST, 0, false, false, 2, {RESULTS_ROW_CONTINUE, RESULTS_ROW_QUIT}},
        {RUN, 0, false, false, 1, {RESULTS_ROW_CONTINUE}},
    };
    ResultsView view;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        match(RESULTS_GOAL_DEATHMATCH);
        human(0, "ANA", 5);
        g_gameSettings.controllerMode = (u8)cases[i].mode;
        s_quickmatch = cases[i].quick;
        s_rotates = cases[i].rotates;
        s_leads = cases[i].leads;
        s_outcome.failed = 1;
        G_ResultsSnapshot(&view);
        Test_Check(view.rows == cases[i].rows && memcmp(view.row, cases[i].row, (size_t)view.rows * sizeof view.row[0]) == 0,
                   "the buttons of the mode from left to right");
        Test_Check(view.notice == (cases[i].mode == TWO ? RESULTS_NOTICE_FAILED : RESULTS_NOTICE_NONE),
                   "a lost Trial of two players alone says so on this page");
        s_outcome.failed = 0;
        G_ResultsSnapshot(&view);
        Test_Check(view.notice == RESULTS_NOTICE_NONE, "a won one does not");
    }
    s_quickmatch = 0;
    s_rotates = s_leads = false;
}

int main(void) {
    new_modes();
    buttons();
    pack_bot();
    champion();
    full_table();
    every_seat();
    quickmatch();
    frag_tag();
    teams();
    tied_teams();
    shared_score();
    save_and_refusals();
    return 0;
}
