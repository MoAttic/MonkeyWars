/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the join requests: rows, tiers, ids and counts outside their ranges, full seat tables
 * and the model steps round the whole reward table. The real join units run over the real tables.
 */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FRONTEND/JOIN_GETJOINREQUESTRANK.H"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "PORT/QUICKMATCH.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <limits.h>
#include <string.h>

enum { TIERS = 3, TIER_ROWS = 17, ROWS = 3, SEATS = 8 };

extern void Join_ResetJoinRequestEntries(void);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);
extern s32 Join_RequestJoinOptionsExit(void);
extern s32 Join_RequestJoinOptionsExitAlternate(void);
extern s32 Join_CycleJoinRequestRank(s32, s32, u32, s32);
extern s32 Frontend_SelectPreviousJoinModel(void *, void *, void *, s32);
extern s32 Frontend_SelectNextJoinModel(void *, void *, void *, s32);
extern void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *player);
extern void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count);

Shared_Game g_gameSettings;

static UI_SelectState select_state;
static int cues;
static s32 menu_choice;

UI_SelectState *UI_SelectStateGet(void) {
    return &select_state;
}

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    (void)voice;
    ++cues;
    return MOTECH_OK;
}

void Random_SetMenuChoiceResult(s32 choice) {
    menu_choice = choice;
}

s32 Key_FindKeyIndex(s32 key) {
    return key >= 0 && key < TIER_ROWS ? key : 0;
}

s32 Graphu64_NextRandom(void) {
    static u32 state = 7;

    state = state * 1103515245u + 12345u;
    return (s32)(state / 65536u % 32768u);
}

static const RewardTierRow *reward(s32 tier, s32 model) {
    return &g_rewardItemTiers[tier * TIER_ROWS + model];
}

static void check_initial_and_reset(void) {
    Test_Check(Join_CountUsedSlots() == 0, "no request waits at boot");
    Test_Check(Join_ScoreJoinRequestEntries() == 0 && Join_GetJoinRequestRank() == 0,
               "an empty table scores nothing");
    for (s32 row = 0; row < ROWS; ++row) {
        g_joinRequestEntries[row] =
            (struct PlayerJoinRequestEntry){INT_MAX, INT_MIN, -1, INT_MAX, "x"};
    }
    Join_ResetJoinRequestEntries();
    for (s32 row = 0; row < ROWS; ++row) {
        const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[row];
        Test_Check(entry->id == -1 && entry->variant == 0 && entry->word8 == 0 &&
                       entry->variantC == 0,
                   "reset clears a request");
    }
}

static void check_outside_indices(void) {
    static const s32 outside[] = {INT_MIN, -1, 3, 100, INT_MAX};

    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        Test_Check(Join_FindJoinModelIndex(outside[i], 0) == 0,
                   "a tier outside the table finds model zero");
    }
    for (s32 tier = 0; tier < TIERS; ++tier) {
        Test_Check(Join_FindJoinModelIndex(tier, INT_MIN) == 0 &&
                       Join_FindJoinModelIndex(tier, INT_MAX) == 0,
                   "an unknown id finds model zero");
    }
    Test_Check(Join_GetJoinRankThreshold(INT_MIN, 0) == 0 && Join_GetJoinRankThreshold(0, 0) == 0 &&
                   Join_GetJoinRankThreshold(JOIN_REQUESTS + 1, 0) == 0 &&
                   Join_GetJoinRankThreshold(INT_MAX, 0) == 0,
               "a seat count outside the table has no threshold");
    Test_Check(Join_GetJoinRankThreshold(1, -1) == 0 && Join_GetJoinRankThreshold(1, 5) == 0 &&
                   Join_GetJoinRankThreshold(1, INT_MIN) == 0 &&
                   Join_GetJoinRankThreshold(1, INT_MAX) == 0,
               "a level outside the table has no threshold");
    Test_Check(Join_GetJoinRankThreshold(5, 4) == 100 && Join_GetJoinRankThreshold(6, 4) == 120 &&
                   Join_GetJoinRankThreshold(JOIN_REQUESTS, 4) == 320 && Join_GetJoinRankThreshold(6, 0) == 30,
               "more than five bots spend the last column again");
}

static void check_score_and_rank(void) {
    Join_ResetJoinRequestEntries();
    for (s32 row = 0; row < ROWS; ++row) {
        g_joinRequestEntries[row].id = row;
        g_joinRequestEntries[row].variant = INT_MAX;
    }
    Test_Check(Join_ScoreJoinRequestEntries() == 0,
               "a tier with no award and nothing before it scores nothing");
    g_joinRequestEntries[0].variant = 2;
    g_joinRequestEntries[1].variant = -1;
    g_joinRequestEntries[2].variant = 3;
    Test_Check(Join_ScoreJoinRequestEntries() == 60,
               "a tier outside the table repeats the previous award");
    Test_Check(Join_GetJoinRequestRank() == 4, "a score past every budget takes the last rank");
    g_joinRequestEntries[0].id = INT_MIN;
    g_joinRequestEntries[1].id = -1;
    g_joinRequestEntries[2].variant = 0;
    Test_Check(Join_CountUsedSlots() == 1 && Join_ScoreJoinRequestEntries() == 5,
               "a negative id is an empty request");
    Test_Check(Join_GetJoinRequestRank() == 0, "one easy seat takes the first rank");
}

static void check_random_refusals(void) {
    static const s32 counts[][2] = {{0, 0},  {-1, 0}, {JOIN_REQUESTS + 1, 0}, {INT_MIN, 0}, {INT_MAX, 0},
                                    {1, -1}, {1, 5},  {1, INT_MIN}, {1, INT_MAX}, {3, 1000}};

    Join_ResetJoinRequestEntries();
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        Join_RandomizeJoinRequestEntries(counts[i][0], counts[i][1]);
        Test_Check(Join_CountUsedSlots() == 0, "a count or level outside the range deals nothing");
    }
}

static void check_rank_cycle(void) {
    static const int outside[] = {INT_MIN, -1, JOIN_REQUESTS, INT_MAX};

    Join_ResetJoinRequestEntries();
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        select_state.bot = outside[i];
        Test_Check(Join_CycleJoinRequestRank(0, 0, 0, 0) == MOTECH_ERR_INVALID,
                   "no request, no rank step");
        Test_Check(Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0) ==
                           MOTECH_ERR_INVALID &&
                       Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, 0) ==
                           MOTECH_ERR_INVALID,
                   "no request, no model step");
    }
    for (s32 row = 0; row < ROWS; ++row) {
        select_state.bot = (int)row;
        g_joinRequestEntries[row].word8 = 0;
        for (s32 step = 1; step <= 11; ++step) {
            Test_Check(Join_CycleJoinRequestRank(INT_MIN, INT_MAX, UINT_MAX, -1) == 0,
                       "the rank steps");
            Test_Check(g_joinRequestEntries[row].word8 == step % 5, "and wraps after five");
        }
        g_joinRequestEntries[row].word8 = -1;
        (void)Join_CycleJoinRequestRank(0, 0, 0, 0);
        Test_Check(g_joinRequestEntries[row].word8 >= 0 && g_joinRequestEntries[row].word8 < 5,
                   "a hostile rank comes back into range");
    }
}

static void check_seated_model(s32 row) {
    const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[row];

    Test_Check(entry->variant >= 0 && entry->variant < TIERS && entry->variantC == entry->variant,
               "one tier");
    const s32 model = Join_FindJoinModelIndex(entry->variant, entry->id);
    Test_Check(entry->id != -1 && reward(entry->variant, model)->id == entry->id,
               "an existing model of the tier");
    Test_Check(strcmp(entry->name, reward(entry->variant, model)->text[0]) == 0,
               "the whole name fits");
}

/* Next visits every filled table entry once before it comes back, and Previous walks the same ring
 * backwards. */
static void check_model_ring(void) {
    int filled = 0;

    for (s32 tier = 0; tier < TIERS; ++tier) {
        for (s32 model = 0; model < TIER_ROWS; ++model) {
            filled += reward(tier, model)->id != -1;
        }
    }
    select_state.bot = 1;
    Join_ResetJoinRequestEntries();
    g_joinRequestEntries[1].id = reward(0, 0)->id;
    const s32 first = g_joinRequestEntries[1].id;
    s32 ids[TIERS * TIER_ROWS];
    s32 tiers[TIERS * TIER_ROWS];

    Test_Check(filled > 0 && filled <= TIERS * TIER_ROWS && first != -1, "the table has models");
    for (int step = 0; step < filled; ++step) {
        Test_Check(Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, INT_MIN) == 0,
                   "next steps");
        check_seated_model(1);
        ids[step] = g_joinRequestEntries[1].id;
        tiers[step] = g_joinRequestEntries[1].variant;
    }
    Test_Check(ids[filled - 1] == first && tiers[filled - 1] == 0, "next comes back to the start");
    for (int step = filled - 2; step >= 0; --step) {
        Test_Check(Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, INT_MAX) == 0,
                   "previous steps");
        Test_Check(g_joinRequestEntries[1].id == ids[step] &&
                       g_joinRequestEntries[1].variant == tiers[step],
                   "previous undoes next");
    }
    Test_Check(cues == 0, "a step starts no sound: the page has its own");

    static const s32 bad_tiers[] = {INT_MIN, -1, 3, INT_MAX};
    for (size_t i = 0; i < sizeof bad_tiers / sizeof bad_tiers[0]; ++i) {
        g_joinRequestEntries[1].variant = bad_tiers[i];
        Test_Check(Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0) ==
                           MOTECH_ERR_INVALID &&
                       Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, 0) ==
                           MOTECH_ERR_INVALID,
                   "a tier outside the table is refused");
        Test_Check(g_joinRequestEntries[1].variant == bad_tiers[i], "and left as it was");
    }
    g_joinRequestEntries[1].variant = 0;
    g_joinRequestEntries[1].id = INT_MAX;
    Test_Check(Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0) == 0,
               "an unknown id steps from model zero");
    check_seated_model(1);
}

static void enable_first(int humans) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int seat = 0; seat < humans; ++seat) {
        g_gameSettings.playerSettings[seat].enabled = 1;
    }
}

static void check_seats(void) {
    for (int humans = 0; humans <= 4; ++humans) {
        enable_first(humans);
        Test_Check(Join_CountOpenPlayerSlots() == JOIN_REQUESTS - humans &&
                       Join_LeastBots(Join_CountOpenPlayerSlots()) == (humans < 2 ? 2 - humans : 0),
                   "the open seats and the least bots follow the seated players");
    }
    enable_first(0);
    g_gameSettings.playerSettings[0].enabled = 255;
    g_gameSettings.playerSettings[5].enabled = 1;
    g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[1].locked = 1;
    Test_Check(Join_CountOpenPlayerSlots() == JOIN_REQUESTS,
               "only the four local seats, the exact flag and people count");

    Join_ResetJoinRequestEntries();
    for (s32 row = 0; row < ROWS; ++row) {
        g_joinRequestEntries[row] =
            (struct PlayerJoinRequestEntry){row, row, 4, row, "ELEVENCHARS"};
    }
    enable_first(COM_SEAT_MAX);
    Join_SeatJoinRequests();
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        Test_Check(g_gameSettings.playerSettings[seat].locked == 0, "a full table seats no bot");
    }
    enable_first(COM_SEAT_MAX);
    g_gameSettings.playerSettings[SEATS - 1].enabled = 0;
    Join_SeatJoinRequests();
    Test_Check(g_gameSettings.playerSettings[SEATS - 1].locked == 1, "one free seat takes one bot");
    Test_Check(g_gameSettings.playerSettings[0].locked == 0, "a person keeps the first seat");
    enable_first(1);
    Join_SeatJoinRequests();
    for (int row = 0; row < ROWS; ++row) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[SEATS - 1 - row];
        Test_Check(seat->enabled == 1 && seat->slot == SEATS - 1 - row && seat->character == row,
                   "bots seat downward");
        Test_Check(strcmp((const char *)seat->name, "ELEVENCHARS") == 0,
                   "with the longest name whole");
    }
    /* Bots alone fill every seat, the first one last of the cartridge's eight. */
    enable_first(0);
    for (s32 row = 0; row < JOIN_REQUESTS; ++row) {
        g_joinRequestEntries[row] = (struct PlayerJoinRequestEntry){row % TIER_ROWS, 0, 4, 0, "BOT"};
    }
    Join_SeatJoinRequests();
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        const Shared_PlayerSettingsRecord *bot = &g_gameSettings.playerSettings[seat];
        const int row = seat < SEATS ? SEATS - 1 - seat : seat;
        Test_Check(bot->enabled == 1 && bot->locked == 1 && bot->slot == seat && bot->character == row,
                   "sixteen bots take the sixteen seats in the join order");
    }
    enable_first(1);
    Join_ResetJoinRequestEntries();
    Join_SeatJoinRequests();
    Test_Check(g_gameSettings.playerSettings[SEATS - 1].enabled == 0,
               "an empty request takes no seat");
}

static void check_take_and_quickmatch(void) {
    Shared_PlayerSettingsRecord player = {0};

    Join_ResetJoinRequestEntries();
    player.character = 9;
    Join_TakeFirstJoinRequestModel(&player);
    Test_Check(player.character == 9, "an empty first request changes nothing");
    g_joinRequestEntries[0].id = 3;
    g_joinRequestEntries[0].variantC = 2;
    Join_TakeFirstJoinRequestModel(&player);
    Test_Check(player.character == 3 && player.variant == 2,
               "the first request gives model and costume");

    const int characters[ROWS] = {0, 1, 2};
    Join_ResetJoinRequestEntries();
    Join_ApplyQuickmatchBotCharacters(characters, 0);
    Test_Check(Join_CountUsedSlots() == 0, "no bot changes no request");
    Join_ApplyQuickmatchBotCharacters(characters, ROWS);
    for (s32 row = 0; row < ROWS; ++row) {
        Test_Check(g_joinRequestEntries[row].id == characters[row],
                   "every bot takes its character");
        Test_Check(strcmp(g_joinRequestEntries[row].name, reward(0, characters[row])->text[0]) == 0,
                   "and its name");
    }
}

static void check_exit(void) {
    menu_choice = 0;
    Test_Check(Join_RequestJoinOptionsExit() == 0 && menu_choice == 21,
               "the join screen leaves its choice");
    menu_choice = 0;
    Test_Check(Join_RequestJoinOptionsExitAlternate() == 0 && menu_choice == 21,
               "a back out leaves the same choice");
}

int main(void) {
    check_initial_and_reset();
    check_outside_indices();
    check_score_and_rank();
    check_random_refusals();
    check_rank_cycle();
    check_model_ring();
    check_seats();
    check_take_and_quickmatch();
    check_exit();
    return 0;
}
