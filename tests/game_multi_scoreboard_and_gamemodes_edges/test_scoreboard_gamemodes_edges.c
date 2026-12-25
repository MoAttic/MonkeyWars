/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match medals and counters, the rank and result texts, the scoreboard number fields, the
 * screen after the results, the card save, the game over delay, the name spinners and the
 * letterbox, with empty and full seats, tied and extreme scores, odd tick rates, odd screen sizes
 * and indexes past their records. */
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/pak_pages.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern char *Match_UpdateRankText(s32 index);
extern s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerResultHalfword(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerRewardScore(LayeredText *field, MenuBuildState *holder);
extern void Achieve_SelectPostResultScreen(void);
extern s32 Setup_AppendNameCharacter(MenuBuildEntry *textEntry, MenuRules *menuRules);
extern s32 Setup_UpdateNameCursor(void *unused, MenuBuildState *menu);
extern void Track_DrawLetterboxBorder(s32 inset);
extern void Track_DrawLetterboxBands(void);

enum {
    SEATS = 8,
    PROFILES = 4,
    PLAY_MEDALS = 36,
    MEDALS = 45,
    SPINNERS = 4,
    COUNTED = 76,
    HIGHLIGHT = 0x1800000
};
enum { LABEL_ROOM = 64 };
enum {
    SCREEN_RESULTS = 18,
    SCREEN_MAIN = 3,
    SCREEN_CHARACTER = 7,
    SCREEN_CATALOG = 10,
    LADDER_END = 35
};

static const s32 k_outside[] = {INT_MIN, -1, PROFILES, SEATS, INT_MAX};
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

/** Whether two records hold the same bytes, padding included: a refused call must write none of
 * them. */
static bool same_bytes(const void *first, const void *second, size_t size) {
    return memcmp(first, second, size) == 0;
}

/* Stand-ins for the screens, the card, the fill and the label length. */

static int s_opened, s_closed, s_resets, s_saves, s_line_chars = 4;
static int s_save_status[PROFILES];

int UI_ScreenTop(int layer) {
    (void)layer;
    return SCREEN_RESULTS;
}
int UI_ScreenClose(int screen) {
    s_closed = screen;
    return MOTECH_OK;
}
int UI_ScreenOpen(int screen) {
    s_opened = screen;
    return MOTECH_OK;
}
int G_MenuOpenCharacterSelect(void) {
    s_opened = SCREEN_CHARACTER;
    return MOTECH_OK;
}
void Match_ResetMatchControllerState(void *session) {
    (void)session;
    s_resets++;
}
int Menu_CountLineChars(MenuBuildEntry *item) {
    (void)item;
    return s_line_chars;
}
int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)profile;
    (void)record;
    s_saves++;
    return s_save_status[slot];
}

typedef struct Fill {
    float x0, y0, x1, y1;
} Fill;
static Fill s_fills[16];
static int s_fill_count;

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Test_Check(r == 0 && g == 0 && b == 0 && a == 255, "the letterbox is opaque black");
    Test_Check(s_fill_count < (int)COUNT_OF(s_fills), "the letterbox draws a few rectangles");
    s_fills[s_fill_count++] = (Fill){x0, y0, x1, y1};
}

/* Match state. */

/** A long match of some humans, all with one point, nobody near any medal. */
static void match_of(int humans) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(g_playerCountedShots, 0, SEATS * sizeof g_playerCountedShots[0]);
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    for (int seat = 0; seat < humans; seat++) {
        g_gameSettings.playerSettings[seat].enabled = 1;
        g_gameSettings.playerSettings[seat].score = 1;
        g_gameSettings.playerSettings[seat].unknown02 = 1;
        g_playerCountedShots[seat] = COUNTED;
    }
}

static bool has_medal(int player, int medal) {
    return Defs_TestBit(g_localPlayerProfiles[player].achievementFlags, medal) != 0;
}

/** Awards one seat and tells how many medals its profile then holds. */
static int award(int player, s32 listed[2]) {
    Frontend_AwardMatchAchievements(player, listed);
    int held = 0;
    for (int medal = 0; player >= 0 && player < PROFILES && medal < MEDALS; medal++) {
        held += has_medal(player, medal);
    }
    return held;
}

static void qualifies(void) {
    static const int seats[] = {0, 1, 2, 4, SEATS};
    for (size_t i = 0; i < COUNT_OF(seats); i++) {
        match_of(seats[i]);
        Test_Check(Achieve_MatchQualifies() == (seats[i] >= 2), "a match needs two counted humans");
    }
    static const struct {
        s8 laps, players;
        int want;
    } limits[] = {{0, 0, 0},         {-1, -1, 0},       {SCHAR_MIN, SCHAR_MIN, 0},
                  {SCHAR_MIN, 1, 1}, {1, SCHAR_MIN, 1}, {SCHAR_MAX, SCHAR_MAX, 1}};
    for (size_t i = 0; i < COUNT_OF(limits); i++) {
        match_of(SEATS);
        g_gameSettings.laps = limits[i].laps;
        g_gameSettings.players = limits[i].players;
        Test_Check(Achieve_MatchQualifies() == limits[i].want, "a match needs a positive limit");
    }
    static const struct {
        int shots, want;
    } shots[] = {{INT_MIN, 0}, {0, 0}, {COUNTED - 1, 0}, {COUNTED, 1}, {INT_MAX, 1}};
    for (size_t i = 0; i < COUNT_OF(shots); i++) {
        match_of(2);
        g_playerCountedShots[1] = shots[i].shots;
        Test_Check(Achieve_MatchQualifies() == shots[i].want,
                   "a human counts from the shot threshold");
    }
    match_of(2);
    g_gameSettings.playerSettings[1].locked = 1;
    Test_Check(Achieve_MatchQualifies() == 0, "a bot does not count");
    match_of(2);
    g_gameSettings.playerSettings[1].enabled = 2;
    Test_Check(Achieve_MatchQualifies() == 0, "a seat that is not exactly enabled does not count");
}

static void medal_seats(void) {
    s32 listed[2] = {7, 7};
    match_of(4);
    Frontend_AwardMatchAchievements(0, nullptr);
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        listed[0] = listed[1] = 7;
        Profile before[PROFILES];
        memcpy(before, g_localPlayerProfiles, sizeof before);
        Frontend_AwardMatchAchievements(k_outside[i], listed);
        Test_Check(listed[0] == -1 && listed[1] == -1, "a seat without a profile lists nothing");
        Test_Check(same_bytes(before, g_localPlayerProfiles, sizeof before),
                   "a seat without a profile changes none");
    }
    for (int bot = 0; bot < 2; bot++) {
        match_of(4);
        g_localPlayerProfiles[3].wins = INT_MAX;
        if (bot) {
            g_gameSettings.playerSettings[3].locked = 1;
        } else {
            g_gameSettings.playerSettings[3].enabled = 0;
        }
        Test_Check(award(3, listed) == 0 && listed[0] == -1,
                   "a bot or an empty seat earns nothing");
    }
    match_of(1);
    g_localPlayerProfiles[0].wins = INT_MAX;
    Test_Check(award(0, listed) == 0 && listed[0] == -1, "a match of one human earns nothing");

    match_of(4);
    for (int i = 0; i < PLAY_MEDALS; i++) {
        g_localPlayerProfiles[2].plays[i] = UCHAR_MAX;
    }
    Test_Check(award(2, listed) == PLAY_MEDALS, "every play medal is given at once");
    Test_Check(listed[0] == 0 && listed[1] == 1, "only the first two new medals are listed");
    Test_Check(award(2, listed) == PLAY_MEDALS && listed[0] == -1 && listed[1] == -1,
               "a medal is new only once");
    Test_Check(!has_medal(1, 0) && !has_medal(3, 0), "the neighbours keep their medals");
}

static void medal_ties(void) {
    static const s16 ties[] = {SHRT_MIN, -1, 0, 1, SHRT_MAX};
    for (size_t t = 0; t < COUNT_OF(ties); t++) {
        for (int player = 0; player < PROFILES; player++) {
            match_of(PROFILES);
            for (int seat = 0; seat < PROFILES; seat++) {
                g_gameSettings.playerSettings[seat].score = ties[t];
            }
            s32 listed[2];
            (void)award(player, listed);
            Test_Check(!has_medal(player, 40), "nobody is ten behind in a tie");
            Test_Check(has_medal(player, 38) == (ties[t] == 0),
                       "only a tie at zero is a scoreless match");
        }
    }
    static const struct {
        s16 own, other;
        bool behind;
    } gaps[] = {{0, 9, false},
                {0, 10, true},
                {-10, 0, true},
                {SHRT_MIN, SHRT_MAX, true},
                {SHRT_MAX, SHRT_MIN, false},
                {SHRT_MAX - 10, SHRT_MAX, true}};
    for (size_t i = 0; i < COUNT_OF(gaps); i++) {
        match_of(PROFILES);
        for (int seat = 0; seat < PROFILES; seat++) {
            g_gameSettings.playerSettings[seat].score = seat == 1 ? gaps[i].own : gaps[i].other;
        }
        s32 listed[2];
        (void)award(1, listed);
        Test_Check(has_medal(1, 40) == gaps[i].behind,
                   "the last place medal needs every other ten ahead");
    }
    for (int humans = 2; humans < PROFILES; humans++) {
        match_of(humans);
        for (int seat = 0; seat < humans; seat++) {
            g_gameSettings.playerSettings[seat].score = seat == 0 ? 0 : 100;
        }
        s32 listed[2];
        (void)award(0, listed);
        Test_Check(!has_medal(0, 40), "the last place medal needs all four seats");
    }
}

static void medal_thresholds(void) {
    static const s32 careers[] = {INT_MIN, -1, 0, 1000, 1001, INT_MAX};
    s32 listed[2];
    for (size_t i = 0; i < COUNT_OF(careers); i++) {
        match_of(2);
        g_localPlayerProfiles[0].wins = careers[i];
        g_localPlayerProfiles[0].deaths = careers[i];
        (void)award(0, listed);
        Test_Check(has_medal(0, 41) == (careers[i] > 1000),
                   "the wins medal needs more than a thousand");
        Test_Check(has_medal(0, 42) == (careers[i] > 1000),
                   "the deaths medal needs more than a thousand");
    }
    static const s16 stats[] = {SHRT_MIN, -1, 0, 4, 5, 9, 10, SHRT_MAX};
    for (size_t i = 0; i < COUNT_OF(stats); i++) {
        match_of(2);
        g_gameSettings.playerSettings[0].total = stats[i];
        g_gameSettings.playerSettings[0].rewardStatistic = stats[i];
        g_gameSettings.playerSettings[0].unknown02 = stats[i];
        (void)award(0, listed);
        Test_Check(has_medal(0, 39) == (stats[i] >= 5), "the total medal starts at five");
        Test_Check(has_medal(0, 43) == (stats[i] >= 10), "the statistic medal starts at ten");
        Test_Check(has_medal(0, 44) == (stats[i] == 0), "the clean medal needs none");
    }
    static const struct {
        s8 laps, players;
        bool full;
    } lengths[] = {{9, 20, false},
                   {10, 19, false},
                   {10, 20, true},
                   {SCHAR_MAX, SCHAR_MAX, true},
                   {-1, 20, false}};
    for (size_t i = 0; i < COUNT_OF(lengths); i++) {
        match_of(2);
        g_gameSettings.laps = lengths[i].laps;
        g_gameSettings.players = lengths[i].players;
        g_gameSettings.playerSettings[0].score = 0;
        g_gameSettings.playerSettings[0].unknown02 = 0;
        (void)award(0, listed);
        Test_Check(has_medal(0, 38) == lengths[i].full && has_medal(0, 44) == lengths[i].full,
                   "whole match medals need a long match");
    }
}

/** The two quick score medals of one match. */
static void quick(s8 laps, f32 time_limit, s16 score, bool first, bool second, const char *what) {
    s32 listed[2];
    match_of(2);
    g_gameSettings.laps = laps;
    g_gameSettings.counters.timeLimit = time_limit;
    g_gameSettings.playerSettings[0].score = score;
    (void)award(0, listed);
    Test_Check(has_medal(0, 36) == first && has_medal(0, 37) == second, what);
}

static void medal_clock(void) {
    const f32 minute = 15.0f * 60.0f;
    quick(1, NAN, 14, false, false, "fourteen points are no quick medal");
    quick(1, NAN, 15, true, false, "a short match type needs no clock");
    quick(5, -INFINITY, 25, true, true, "five is still a short match type");
    quick(6, 0.0f, 25, false, true, "six is short for the second medal only");
    quick(10, 0.0f, SHRT_MAX, false, true, "ten is short for the second medal only");
    quick(20, 0.0f, SHRT_MAX, false, false, "twenty minutes played are not quick");
    quick(20, 15.0f * minute, 25, true, true, "five minutes played are quick");
    quick(20, 14.0f * minute, 25, false, true, "six minutes played are quick for the second medal");
    quick(20, 15.0f * minute, SHRT_MIN, false, false, "a negative score earns nothing");
    static const f32 broken[] = {NAN, INFINITY, -INFINITY, -1.0f, 1.0e9f, FLT_MAX};
    for (size_t i = 0; i < COUNT_OF(broken); i++) {
        quick(20, broken[i], SHRT_MAX, false, false, "a broken clock earns nothing");
    }
}

static void counters(void) {
    static const struct {
        s32 before, after;
    } kills[] = {{INT_MIN, INT_MIN + 1}, {-1, 0},        {0, 1},
                 {99998, 99999},         {99999, 99999}, {INT_MAX - 1, 99999}};
    for (size_t i = 0; i < COUNT_OF(kills); i++) {
        match_of(4);
        g_localPlayerProfiles[3].kills = kills[i].before;
        Match_UpdateMatchCounters(3, 0);
        Test_Check(g_localPlayerProfiles[3].kills == kills[i].after,
                   "the match count steps and stops at its cap");
        Test_Check(g_localPlayerProfiles[2].kills == 0 && g_localPlayerProfiles[2].plays[0] == 0,
                   "the neighbour keeps its counts");
    }
    static const struct {
        u8 before, after;
    } plays[] = {{0, 1}, {4, 5}, {5, 5}, {UCHAR_MAX, 5}};
    for (size_t i = 0; i < COUNT_OF(plays); i++) {
        match_of(2);
        g_localPlayerProfiles[0].plays[PLAY_MEDALS - 1] = plays[i].before;
        Match_UpdateMatchCounters(0, PLAY_MEDALS - 1);
        Test_Check(g_localPlayerProfiles[0].plays[PLAY_MEDALS - 1] == plays[i].after,
                   "the play count stops at five");
    }
    static const s32 columns[] = {INT_MIN, -1, PLAY_MEDALS, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(columns); i++) {
        match_of(2);
        Match_UpdateMatchCounters(0, columns[i]);
        Profile want;
        memset(&want, 0, sizeof want);
        want.kills = columns[i] < PLAY_MEDALS ? 1 : 0; /* a pack arena writes nothing */
        Test_Check(same_bytes(&want, &g_localPlayerProfiles[0], sizeof want),
                   "no play count past the last one");
    }
    match_of(2);
    g_gameSettings.playerSettings[0].locked = 1;
    Match_UpdateMatchCounters(0, 0);
    Test_Check(g_localPlayerProfiles[0].kills == 0 && g_localPlayerProfiles[0].plays[0] == 0,
               "a bot counts nothing");
    match_of(1);
    Match_UpdateMatchCounters(0, 0);
    Test_Check(g_localPlayerProfiles[0].kills == 1 && g_localPlayerProfiles[0].plays[0] == 0,
               "a lone human counts the match but no play");
}

static void rank_titles(void) {
    static const u8 first_count[] = {0,  2,  4,  6,  8,  10, 12, 14, 16, 18,
                                     20, 22, 25, 28, 31, 34, 37, 40, 45, 50};
    for (int earned = 0; earned <= 50; earned++) {
        for (int player = 0; player < PROFILES; player++) {
            memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
            for (int bit = 0; bit < earned; bit++) {
                Defs_SetBitValue(g_localPlayerProfiles[player].achievementFlags, bit, 1);
            }
            int rank = 0;
            while (rank + 1 < (int)COUNT_OF(first_count) && earned >= first_count[rank + 1]) {
                rank++;
            }
            Test_Check(Match_UpdateRankText(player) == g_profileRankTitles[rank],
                       "the title follows the medal count");
            Test_Check(g_localPlayerProfiles[player].rank == rank,
                       "the rank is kept in the profile");
        }
    }
    memset(g_localPlayerProfiles, 0xFF, sizeof g_localPlayerProfiles);
    Test_Check(Match_UpdateRankText(0) == g_profileRankTitles[19],
               "bits past the fiftieth do not count");
    for (size_t i = 0; i < COUNT_OF(k_outside); i++) {
        Test_Check(Match_UpdateRankText(k_outside[i]) == g_profileRankTitles[0],
                   "a seat without a profile is a novice");
    }
}

static void result_text(void) {
    static const s32 none[] = {INT_MIN, -5001, -1,   0,    1,    4999, 5000, 5003,
                               5032,    5035,  5036, 5038, 5051, 5054, 5058, INT_MAX};
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (size_t i = 0; i < COUNT_OF(none); i++) {
        Test_Check(Match_GetResultText(none[i]) == nullptr,
                   "a result without a reward has no text");
    }
    for (s32 result = 5004; result <= 5031; result++) {
        const char *text = Match_GetResultText(result);
        Test_Check(text != nullptr && text[0] != '\0', "a reward has a text");
    }
    static const u8 slots[] = {0, 10, 17, 18, 19, UCHAR_MAX};
    for (size_t i = 0; i < COUNT_OF(slots); i++) {
        g_localPlayerProfiles[0].slot = slots[i];
        Test_Check(Match_GetResultText(5002) != nullptr,
                   "the progress text exists for any save slot");
    }
}

/** Formats one scoreboard field and checks the digits that replace its four character placeholder.
 */
static void field_shows(int which, int player, s16 value, const char *want) {
    static SharedPlayer players[SEATS];
    char label[LABEL_ROOM];
    char *lines[1] = {label};
    LayeredText field = {0};
    MenuRules rules = {0};
    MenuBuildState menu = {0};

    memset(label, '#', sizeof label);
    field.text = (void *)lines;
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = SEATS;
    rules.player = &players[player];
    menu.selectionPlayer = &players[player];
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    s32 got;
    if (which == 0) {
        g_gameSettings.playerSettings[player].resultScore = value;
        got = Player_FormatPlayerResultScore(&field, &rules);
    } else if (which == 1) {
        g_gameSettings.playerSettings[player].unknown02 = value;
        got = Player_FormatPlayerResultHalfword(&field, &rules);
    } else {
        g_gameSettings.playerSettings[player].score = value;
        got = Player_FormatPlayerRewardScore(&field, &menu);
    }
    Test_Check(got == 0, "a formatter reports success");
    Test_Check(strcmp(label, want) == 0, "the field shows the number of its seat within its four places");
}

static void score_fields(void) {
    static const struct {
        s16 value;
        const char *text;
    } values[] = {{0, "0000"},    {7, "0007"},         {-1, "-001"},
                  {9999, "9999"}, {SHRT_MAX, "9999"}, {SHRT_MIN, "-999"}};
    for (int which = 0; which < 3; which++) {
        for (int player = 0; player < SEATS; player++) {
            for (size_t i = 0; i < COUNT_OF(values); i++) {
                field_shows(which, player, values[i].value, values[i].text);
            }
        }
    }
}

static void post_results(void) {
    static const s32 levels[] = {INT_MIN, -1, 0, LADDER_END - 1, LADDER_END, INT_MAX};
    static const s32 won[] = {INT_MIN, -1, 0, 1, 2, INT_MAX};
    static const u8 modes[] = {0, 1, 2, 4, UCHAR_MAX};
    for (size_t l = 0; l < COUNT_OF(levels); l++) {
        for (size_t w = 0; w < COUNT_OF(won); w++) {
            for (size_t m = 0; m < COUNT_OF(modes); m++) {
                memset(&g_gameSettings, 0, sizeof g_gameSettings);
                g_selectedLevelId = levels[l];
                g_gameSettings.controllerMode = modes[m];
                g_gameSettings.counters.humanWon = won[w];
                g_gameSettings.counters.m_bCTFOn = INT_MAX;
                g_gameSettings.counters.m_bFragTagOn = INT_MIN;
                s_opened = s_closed = 0;
                Achieve_SelectPostResultScreen();
                const bool finished = won[w] == 1 && levels[l] >= LADDER_END;
                const int want = !finished       ? SCREEN_CATALOG
                                 : modes[m] == 1 ? SCREEN_CHARACTER
                                                 : SCREEN_MAIN;
                Test_Check(s_closed == SCREEN_RESULTS && s_opened == want,
                           "the screen after the results");
                Test_Check(g_gameSettings.counters.m_bCTFOn == 0 &&
                               g_gameSettings.counters.m_bFragTagOn == 0,
                           "the match mode flags are cleared");
            }
        }
    }
}

static void card_players(int humans) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(s_save_status, 0, sizeof s_save_status);
    s_saves = 0;
    for (int seat = 0; seat < humans; seat++) {
        g_gameSettings.playerSettings[seat].enabled = 1;
        g_localPlayerProfiles[seat].player = (s8)seat;
    }
}

static void save_refusals(void) {
    static const int humans[] = {0, 1, 2, PROFILES};
    for (size_t i = 0; i < COUNT_OF(humans); i++) {
        card_players(humans[i]);
        Test_Check(Achieve_CanSavePlayers() == (humans[i] > 0), "a card player can be saved");
        Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_saves == humans[i],
                   "every card player is saved once");
    }
    for (int bad = 0; bad < PROFILES; bad++) {
        card_players(PROFILES);
        s_save_status[bad] = MOTECH_ERR_CONTRACT;
        Test_Check(Achieve_SavePlayers() == MOTECH_ERR_CONTRACT && s_saves == PROFILES,
                   "a refused card does not stop the others");
        Test_Check(strcmp(Achieve_SaveText(), "THE PLAYER COULD NOT BE SAVED") == 0,
                   "a later save hides no refusal");
    }
    card_players(PROFILES);
    s_save_status[1] = MOTECH_ERR_NOT_FOUND;
    s_save_status[3] = MOTECH_ERR_CONTRACT;
    Test_Check(Achieve_SavePlayers() == MOTECH_ERR_NOT_FOUND, "the first refusal is returned");
    card_players(PROFILES);
    g_localPlayerProfiles[0].player = SCHAR_MIN;
    g_localPlayerProfiles[1].player = -1;
    g_localPlayerProfiles[2].fresh = 1;
    g_gameSettings.playerSettings[3].locked = 1;
    Test_Check(!Achieve_CanSavePlayers() && Achieve_SavePlayers() == MOTECH_OK && s_saves == 0,
               "no card, a fresh profile or a bot saves nothing");
}

static void game_over(void) {
    static const int rates[] = {1, 37, 60, 984};
    static const f32 delays[] = {0.5f, 1.0f, 3.0f, 7.5f};
    for (size_t r = 0; r < COUNT_OF(rates); r++) {
        for (size_t d = 0; d < COUNT_OF(delays); d++) {
            g_frameElapsedTime = 1.0f / (f32)rates[r];
            g_gameSettings.counters.m_GameOverTimer = delays[d];
            s_resets = 0;
            int frames = 0;
            while (!Multi_CompleteGameOverDelay(nullptr, nullptr)) {
                const f32 before = g_gameSettings.counters.m_GameOverTimer;
                Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
                Test_Check(g_gameSettings.counters.m_GameOverTimer < before, "the delay runs down");
                Test_Check(++frames < 10000, "the delay ends");
            }
            const f32 want = ceilf(delays[d] * (f32)rates[r]);
            Test_Check(fabsf((f32)frames - want) <= 1.0f,
                       "the delay lasts the same time at every rate");
            Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f && s_resets == 1,
                       "the match resets once");
        }
    }
    static const struct {
        f32 timer, step;
    } jumps[] = {
        {3.0f, INFINITY}, {3.0f, FLT_MAX}, {-1.0f, 0.0f}, {-FLT_MAX, FLT_MAX}, {0.0f, 1.0f}};
    for (size_t i = 0; i < COUNT_OF(jumps); i++) {
        g_gameSettings.counters.m_GameOverTimer = jumps[i].timer;
        g_frameElapsedTime = jumps[i].step;
        Multi_DecreaseGameOverTimer(nullptr, nullptr, nullptr);
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f, "an overshoot stops at zero");
        Test_Check(Multi_CompleteGameOverDelay(nullptr, nullptr) == 1,
                   "an overshoot ends the delay");
    }
}

static void name_spinner(void) {
    static SharedPlayer players[SEATS];
    static NameSlotModel model;
    static const s32 broken[] = {INT_MIN, -1, 8, INT_MAX};
    u8 letter = 'Z';
    void *resource = &letter;
    MenuBuildEntry entry = {0};
    MenuRules rules = {0};
    MenuBuildState menu = {0};

    entry.resource = (intptr_t)&resource;
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = SEATS;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int player = 0; player < SEATS; player++) {
        rules.player = &players[player];
        menu.selectionPlayer = &players[player];
        menu.entries = (MenuBuildEntry *)&model;
        memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
        for (int i = 0; i < 20; i++) {
            (void)Setup_AppendNameCharacter(&entry, &rules);
        }
        for (int i = 0; i < SPINNERS; i++) {
            const struct NameSpinnerEntry *spinner = &g_multiplayerNameEntryStates[i];
            const bool own = i == player;
            Test_Check(spinner->count == (own ? 8 : 0) && spinner->value == (own ? 8 : 0),
                       "only the own spinner fills");
            Test_Check(strcmp((const char *)spinner->text, own ? "ZZZZZZZZ" : "") == 0,
                       "a name holds eight letters");
        }
        Setup_SetupNameSpinner(&menu);
        for (int part = 0; part < SPINNERS; part++) {
            const bool lit = part == (player < SPINNERS ? player : 0);
            Test_Check(((model.part[part].flags & (u32)HIGHLIGHT) != 0) == lit,
                       "one name slot is lit");
        }
    }
    rules.player = &players[2];
    for (size_t i = 0; i < COUNT_OF(broken); i++) {
        for (int field = 0; field < 2; field++) {
            memset(g_multiplayerNameEntryStates, 0, sizeof g_multiplayerNameEntryStates);
            struct NameSpinnerEntry *spinner = &g_multiplayerNameEntryStates[2];
            *(field == 0 ? &spinner->count : &spinner->value) = broken[i];
            (void)Setup_AppendNameCharacter(&entry, &rules);
            Test_Check(spinner->text[0] == 0, "a broken cursor or length takes no letter");
        }
    }
    /* A card name of thirteen letters with no terminator: the spinner takes eight. */
    memset(g_gameSettings.playerSettings[1].name, 'Q',
           sizeof g_gameSettings.playerSettings[1].name);
    menu.selectionPlayer = &players[1];
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 8 &&
                   g_multiplayerNameEntryStates[1].text[8] == 0,
               "a long name is cut to eight letters");
    memset(g_gameSettings.playerSettings[1].name, ' ',
           sizeof g_gameSettings.playerSettings[1].name);
    Setup_SetupNameSpinner(&menu);
    Test_Check(g_multiplayerNameEntryStates[1].count == 0 &&
                   g_multiplayerNameEntryStates[1].text[0] == 0,
               "a blank name is empty");
}

/** Draws the letterbox of a screen and checks that the bands and the outline stay on it. */
static void letterbox_of(s32 width, s32 height, f32 aspect, f32 time, s32 want_inset) {
    static Shared_MenuContext cinema;
    cinema.spec.aspectRatio = aspect;
    cinema.start = 1.0f;
    cinema.end = 2.0f;
    cinema.time = time;
    g_cinemaSequenceState = &cinema;
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    s_fill_count = 0;
    Track_DrawLetterboxBands();

    const bool outline = width > 0 && height - want_inset > want_inset;
    const int bands = want_inset > 0 ? 2 : 0;
    Test_Check(s_fill_count == bands + (outline ? 4 : 0), "the bands and the four outline edges");
    for (int i = 0; i < s_fill_count; i++) {
        const Fill *fill = &s_fills[i];
        Test_Check(fill->x0 >= 0.0f && fill->x1 <= (float)width && fill->y0 >= 0.0f &&
                       fill->y1 <= (float)height,
                   "a rectangle stays on the screen");
    }
    if (bands) {
        Test_Check(s_fills[0].y1 == (float)want_inset &&
                       s_fills[1].y0 == (float)(height - want_inset),
                   "the bands have the height of the inset");
    }
}

static void letterbox(void) {
    /* 2:1 pictures, so every inset is exact. */
    letterbox_of(1, 1, 2.0f, 1.5f, 0);
    letterbox_of(1337, 777, 2.0f, 1.5f, 54);
    letterbox_of(419, 1999, 2.0f, 1.5f, 894);
    letterbox_of(20000, 10984, 2.0f, 1.5f, 492);
    letterbox_of(320, 240, 2.0f, 1.5f, 40);
    letterbox_of(1337, 777, 2.0f, 0.0f, 0);
    letterbox_of(1337, 777, 2.0f, 9.0f, 0);
    letterbox_of(1337, 777, 2.0f, NAN, 54);
    static const s32 sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < COUNT_OF(sizes); i++) {
        const s32 width = sizes[i][0], height = sizes[i][1];
        letterbox_of(width, height, 0.0f, 1.5f, 0);
        letterbox_of(width, height, NAN, 1.5f, 0);
        letterbox_of(width, height, FLT_MIN, 1.5f, 0);
        letterbox_of(width, height, -FLT_MIN, 1.5f, height / 2);
        letterbox_of(width, height, FLT_MAX, 1.5f, height / 2);
    }
    letterbox_of(0, 0, 2.0f, 1.5f, 0);
    static const s32 outside[] = {-1, 120, INT_MAX};
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    for (size_t i = 0; i < COUNT_OF(outside); i++) {
        s_fill_count = 0;
        Track_DrawLetterboxBorder(outside[i]);
        Test_Check(s_fill_count == 0, "an inset with no picture left draws no outline");
    }
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"qualifies", qualifies},         {"medal_seats", medal_seats},
        {"medal_ties", medal_ties},       {"medal_thresholds", medal_thresholds},
        {"medal_clock", medal_clock},     {"counters", counters},
        {"rank_titles", rank_titles},     {"result_text", result_text},
        {"score_fields", score_fields},   {"post_results", post_results},
        {"save_refusals", save_refusals}, {"game_over", game_over},
        {"name_spinner", name_spinner},   {"letterbox", letterbox},
    };
    for (size_t i = 0; argc == 2 && i < COUNT_OF(cases); i++) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return 0;
        }
    }
    (void)fprintf(stderr, "usage: %s <case>\n", argv[0]);
    return 2;
}
