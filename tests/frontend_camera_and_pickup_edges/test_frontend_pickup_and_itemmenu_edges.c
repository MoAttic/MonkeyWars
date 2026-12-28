/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickup lookup, collection and respawn, a full item menu with a hostile cursor, the join rank step
 * and the match start timers. The real units run. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "ITEMMENU/ITEMMENU.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern void Pickup_TryCollectActor(void *actor, void *pickup);
extern void ItemMenu_UpdateToggleMenu(ToggleMenu *menu, SharedPlayer *input);
extern s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue);
extern void Random_StartFragTagMatch(void);
extern void Random_StartCaptureTheFlagMatch(void);
extern void Random_StartTeamMatch(void);
extern void Random_StartIndividualMatch(void);

static int s_taken, s_dispatches, s_recycled, s_marked, s_links, s_started;
static UI_SelectState s_select;

/** Stands in for the pickup's item id. */
s32 InstHdr_GetActorType(void *prop) {
    (void)prop;
    return 1701;
}

/** Stands in for the handlers: s_taken says whether the player has room. */
s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id) {
    (void)actor;
    (void)target;
    (void)id;
    s_dispatches++;
    return s_taken;
}

void RecycleGlobalEffectNode(void *node) {
    (void)node;
    s_recycled++;
}

void Scene_SetLevelRecordStateBit(void *world, void *record, s32 index) {
    (void)world;
    (void)record;
    (void)index;
    s_marked++;
}

void Link_DispatchObjectLinks(void *key, s32 flags, void *actor) {
    (void)key;
    (void)flags;
    (void)actor;
    s_links++;
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_select;
}

s32 Random_GetStageTransitionResource(void) {
    return 0;
}

void Match_StartMatchTransition(GameSession *session, s32 resource) {
    (void)session;
    (void)resource;
    s_started++;
}

static int matches(s32 id) {
    return (Pickup_FindPowerup(id) != nullptr) + (Pickup_FindWeapon(id) != nullptr) +
           (Pickup_FindHealth(id) != nullptr) + (Pickup_FindLife(id) != nullptr) +
           (Pickup_FindBundle(id) != nullptr) + (Pickup_FindTimed(id) != nullptr) +
           (Pickup_FindSpecial(id) != nullptr);
}

static void check_item_ids(void) {
    int found = 0;
    for (s32 id = -1; id <= 6000; id++) {
        const int hits = matches(id);
        Test_Check(hits <= 1, "no item id names two kinds of pickup");
        found += hits;
    }
    Test_Check(found == PICKUP_POWERUP_COUNT + PICKUP_WEAPON_COUNT + PICKUP_HEALTH_COUNT +
                            PICKUP_LIFE_COUNT + PICKUP_BUNDLE_COUNT + PICKUP_TIMED_COUNT +
                            PICKUP_SPECIAL_COUNT,
               "every row is found by its id and no other id finds one");
    const s32 hostile[] = {INT_MIN, INT_MIN + 1701, INT_MAX, 0, 65536 + 1701, 2126, 3018};
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; i++)
        Test_Check(matches(hostile[i]) == 0, "an id outside the tables finds nothing");
}

static void check_collect_and_respawn(void) {
    static SharedPlayer player;
    struct EffectSlot pickup;
    memset(&pickup, 0, sizeof pickup);
    Pickup_TryCollectActor(nullptr, &pickup);
    Pickup_TryCollectActor(&player, nullptr);
    Test_Check(s_dispatches == 0, "a missing side collects nothing");

    s_taken = 0;
    Pickup_TryCollectActor(&player, &pickup);
    Test_Check(s_dispatches == 1 && pickup.flags == 0 && s_marked == 0,
               "a player with no room leaves the pickup");
    s_taken = 1;
    Pickup_TryCollectActor(&player, &pickup);
    Pickup_TryCollectActor(&player, &pickup);
    Test_Check(pickup.flags == 1 && s_dispatches == 2 && s_marked == 1 && s_links == 1 &&
                   s_recycled == 0,
               "a level pickup is collected once");
    pickup.flags = 0;
    Pickup_TryCollectActor(&player, &pickup);
    Test_Check(s_marked == 2, "a respawned level pickup is collected again");

    pickup.flags = 8;
    pickup.state = 2;
    Pickup_TryCollectActor(&player, &pickup);
    Test_Check(s_recycled == 0 && pickup.flags == 8, "a spawned pickup waits for its state");
    pickup.state = 1;
    Pickup_TryCollectActor(&player, &pickup);
    Test_Check(s_recycled == 1 && s_marked == 2 && s_links == 2 && pickup.flags == 9,
               "a spawned pickup is recycled and marks no level record");
}

static SharedPlayer s_player;

static ToggleMenu *menu(void) {
    return (ToggleMenu *)&s_player.toggleMenu;
}

static s32 add(s32 key) {
    return ItemMenu_SetEntry((char *)&s_player.toggleMenu, key, key, 2045, 0, 0.0f, 0, nullptr,
                             nullptr);
}

static void frame(int held) {
    s_player.inputFlags = held;
    s_player.actionFlags = 0;
    ItemMenu_UpdateToggleMenu(menu(), &s_player);
    Test_Check(s_player.toggleMenu.m_ItemAlphaFade >= -5 && s_player.toggleMenu.m_ItemAlphaFade < 5,
               "the blink stays in its range");
}

static void check_full_menu(void) {
    CItemMenu *items = &s_player.toggleMenu;
    ItemMenu_ResetEntries(items);
    Test_Check(!ItemMenu_IsSelectedEntryActive(menu()), "an empty menu selects nothing");
    frame(0x20);
    Test_Check(items->active == 0 && items->m_FrameCount == 1, "an empty menu does not open");
    for (s32 key = 10; key < 14; key++)
        Test_Check(add(key) == 1, "four entries fit");
    Test_Check(add(14) == 0 && items->m_LastItemPos == 3 && items->entries[3].key == 13,
               "a fifth entry is refused and changes nothing");
    items->entries[0].generation = 255;
    Test_Check(add(10) == 1 && items->m_LastItemPos == 0 && items->entries[0].generation == 0,
               "a full menu still updates its own entry, and the generation wraps");

    const short cursors[] = {SHRT_MIN, -1, 4, SHRT_MAX};
    for (size_t i = 0; i < sizeof cursors / sizeof cursors[0]; i++) {
        for (s32 backward = 0; backward < 2; backward++) {
            items->m_LastItemPos = cursors[i];
            Test_Check(ItemMenu_IsSelectedEntryActive(menu()),
                       "a hostile cursor reads an entry of the menu");
            const s32 next = ItemMenu_AdvanceSelection(menu(), backward);
            Test_Check(next >= 0 && next < 4 && items->m_LastItemPos == next,
                       "and steps back into the menu");
        }
    }
}

static void check_menu_timers(void) {
    CItemMenu *items = &s_player.toggleMenu;
    ItemMenu_ResetEntries(items);
    add(1);
    for (int i = 0; i < 1000; i++)
        frame(0x20);
    Test_Check(items->active == 2 && items->m_ModePos == 5,
               "a held button opens the menu and no further");
    frame(0);
    Test_Check(items->active == 3 && items->entries[0].state == 1 &&
                   items->entries[0].transitionStep == 4,
               "release turns the entry on and starts closing");
    for (int i = 0; i < 4; i++)
        frame(0);
    Test_Check(items->active == 0 && items->m_ModePos == 0 && items->entries[0].transitionStep == 0,
               "the menu closes in five frames");
    ItemMenu_ToggleEntry(&items->entries[0], items);
    for (int i = 0; i < 8; i++)
        frame(0);
    Test_Check(items->entries[0].state == 0 && items->entries[0].transitionStep == 0,
               "the bounce settles on zero");
}

static void check_join_rank(void) {
    memset(g_joinRequestEntries, 0, 3 * sizeof g_joinRequestEntries[0]);
    const int rows[] = {INT_MIN, -1, JOIN_REQUESTS, INT_MAX};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        s_select.bot = rows[i];
        Test_Check(Join_CycleJoinRequestRank(0, 0, 0, 0) == MOTECH_ERR_INVALID,
                   "a row past the requests is refused");
    }
    for (int row = 0; row < 3; row++)
        Test_Check(g_joinRequestEntries[row].word8 == 0, "a refused row writes nothing");
    s_select.bot = 2;
    for (int i = 1; i <= 11; i++)
        Test_Check(Join_CycleJoinRequestRank(0, 0, 0, 0) == 0 &&
                       g_joinRequestEntries[2].word8 == i % 5,
                   "the rank wraps after the fifth");
    const s32 hostile[] = {INT_MIN, -1, INT_MAX};
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; i++) {
        g_joinRequestEntries[2].word8 = hostile[i];
        Join_CycleJoinRequestRank(0, 0, 0, 0);
        Test_Check(g_joinRequestEntries[2].word8 >= 0 && g_joinRequestEntries[2].word8 < 5,
                   "a damaged rank returns to the five");
    }
}

static void check_match_timers(void) {
    static void (*const starts[])(void) = {Random_StartFragTagMatch,
                                           Random_StartCaptureTheFlagMatch, Random_StartTeamMatch,
                                           Random_StartIndividualMatch};
    static const struct {
        s8 controllerMode, laps;
        int time;
        float limit;
    } cases[] = {
        {0, 0, 9, -1.0f},   {0, 1, 9, 900.0f}, {0, -1, 9, -900.0f}, {1, 7, 0, -1.0f},
        {1, 7, 2, 1800.0f}, {2, 7, 2, 30.0f},  {3, 7, 0, -1.0f},    {4, 7, 2, 1800.0f},
    };
    static __typeof__(*g_currentStagePreset) preset;
    g_currentStagePreset = &preset;
    for (size_t s = 0; s < sizeof starts / sizeof starts[0]; s++) {
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            memset(&g_gameSettings, 0, sizeof g_gameSettings);
            g_gameSettings.controllerMode = cases[i].controllerMode;
            g_gameSettings.laps = cases[i].laps;
            preset.time = cases[i].time;
            g_gameSettings.counters.elapsed = 123;
            g_gameSettings.counters.scores[4] = 9;
            const int before = s_started;
            starts[s]();
            Test_Check(g_gameSettings.counters.timeLimit == cases[i].limit,
                       "the time limit has its unit and none is -1");
            Test_Check(g_gameSettings.counters.elapsed == 0 &&
                           g_gameSettings.counters.scores[4] == 0 && s_started == before + 1,
                       "a new match starts from nothing");
        }
    }
}

int main(void) {
    check_item_ids();
    check_collect_and_respawn();
    check_full_menu();
    check_menu_timers();
    check_join_rank();
    check_match_timers();
    puts("frontend_pickup_and_itemmenu_edges: ok");
    return 0;
}
