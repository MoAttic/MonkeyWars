/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the game library's level triggers, match clock, time and score limits, clock
 * placement and pickup refusals: empty and oversized counts, pointers outside their arrays, odd
 * tick rates and values that are not finite. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "PORT/HUD_COUNTER.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern void Random_StartFragTagMatch(void);
extern struct Preset *g_currentStagePreset;
extern float g_frameElapsedTime;
extern s32 Defs_FindSortedGroupRange(u32 *keys, s32 entryCount, u32 group, s32 *firstOut,
                                     s32 *last);
extern void Scene_FindActorTriggerRange(char *world, void *levelActor, uintptr_t *firstIndex,
                                        s32 *lastIndex);
extern s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, uintptr_t *firstIndex,
                                           s32 *lastIndex);
extern void Scene_ActivateTriggersOfKind(Shared_World *world, s32 triggerKind);
extern s32 Scene_TestTriggerKindFlags(char *object, s32 type);
extern void Playerai_UpdateRoundLimits(CPlayerPool *world);
extern s32 Player_CheckTeamPointWin(CPlayerPool *world);
extern s32 Player_CheckTotalScoreWin(CPlayerPool *root);
extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern s32 Pickup_ToggleEffectAndFlash(SharedPlayer *actor);

static int s_activations;
static const void *s_activated;
static int s_roundEnds;

/** Counts an activation in place of the game's. */
void Link_ActivateTrigger(void *trigger) {
    s_activated = trigger;
    s_activations++;
}

/** Counts the end of a round in place of the game's. */
void Playerai_EndRound(void *roundContext) {
    (void)roundContext;
    s_roundEnds++;
}

/** Gives no transition in place of the game's. */
s32 Random_GetStageTransitionResource(void) {
    return 0;
}

/** Starts no transition. */
void Match_StartMatchTransition(GameSession *session, s32 resource) {
    (void)session;
    (void)resource;
}

/** No cinema plays. */
int Cinema_IsSequenceActive(void) {
    return 0;
}

/** No cinema window is open. */
int Cinema_IsSequenceInWindow(void) {
    return 0;
}

/** A heap copy of exactly the given size, so a read past it is caught by the address sanitizer. */
static void *exact_copy(const void *source, size_t size) {
    void *copy = malloc(size);
    Test_Check(copy != nullptr, "allocation");
    memcpy(copy, source, size);
    return copy;
}

static void check_group_ranges(void) {
    static const u32 table[] = {0, 0, 3, 7, 7, 7, UINT32_MAX};
    static const struct {
        u32 group;
        s32 found, first, last;
    } cases[] = {
        {0, 1, 0, 1},          {3, 1, 2, 2},   {7, 1, 3, 5},
        {UINT32_MAX, 1, 6, 6}, {1, 0, -9, -9}, {8, 0, -9, -9},
    };
    u32 *keys = exact_copy(table, sizeof table);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        s32 first = -9;
        s32 last = -9;
        s32 found = Defs_FindSortedGroupRange(keys, 7, cases[i].group, &first, &last);
        Test_Check((found != 0) == (cases[i].found != 0),
                   "a group is found only when it is in the table");
        Test_Check(first == cases[i].first && last == cases[i].last,
                   "a group range has its first and last entry");
    }
    s32 first = -9;
    s32 last = -9;
    Test_Check(Defs_FindSortedGroupRange(nullptr, 0, 0, &first, &last) == 0 && first == -9 &&
                   last == -9,
               "an empty table is not read");
    Test_Check(Defs_FindSortedGroupRange(keys, 1, 0, &first, &last) != 0 && first == 0 && last == 0,
               "a table of one entry");
    free(keys);
}

static Shared_World world;

static void check_trigger_ranges(void) {
    static LevelActor actors[4];
    static const u32 keys[] = {0, 3, 3};
    static Record14 records[3];
    memset(&world, 0, sizeof world);
    memset(actors, 0, sizeof actors);
    world.actors = &actors[1];
    world.actorCount = 2;
    world.recordIndex = (void *)keys;
    world.recordArray = records;
    world.recordCount = 3;

    uintptr_t first = 123;
    s32 count = 99;
    Scene_FindActorTriggerRange((char *)&world, &actors[1], &first, &count);
    Test_Check(count == 1 && first == (uintptr_t)&records[0], "the first actor has its trigger");
    Scene_FindActorTriggerRange((char *)&world, &actors[2], &first, &count);
    Test_Check(count == 0 && first == 0, "an actor without triggers has an empty range");

    LevelActor *const outside[] = {&actors[0], &actors[3]};
    for (int i = 0; i < 2; i++) {
        count = 99;
        Scene_FindActorTriggerRange((char *)&world, outside[i], &first, &count);
        Test_Check(count == 0, "an actor beside the array has no trigger");
    }
    world.actorCount = 0;
    count = 99;
    Scene_FindActorTriggerRange((char *)&world, &actors[1], &first, &count);
    Test_Check(count == 0, "a level with no actors has no trigger");
    world.actorCount = 2;
    actors[1].flags = 0x80000;
    count = 99;
    Scene_FindActorTriggerRange((char *)&world, &actors[1], &first, &count);
    Test_Check(count == 0, "a spawned effect actor has no level trigger");

    u16 id = UINT16_MAX;
    count = 99;
    Test_Check(Scene_FindAlternateTriggerRange((char *)&world, &id, &first, &count) == 0 &&
                   first == 0 && count == 0,
               "an empty object table gives an empty range");
}

static void check_trigger_kinds(void) {
    static Record14 table[2];
    memset(&world, 0, sizeof world);
    memset(table, 0, sizeof table);
    s_activations = 0;
    Scene_ActivateTriggersOfKind(&world, 0);
    Test_Check(s_activations == 0, "a level with no triggers activates none");
    Test_Check(Scene_TestTriggerKindFlags((char *)&world, 0) == 1,
               "a kind with no trigger is complete");

    Record14 *records = exact_copy(table, sizeof table);
    records[1].kind = 255;
    world.recordArray = records;
    world.recordCount = 2;
    Scene_ActivateTriggersOfKind(&world, 255);
    Test_Check(s_activations == 1 && s_activated == &records[1],
               "only the triggers of the kind activate");
    Scene_ActivateTriggersOfKind(&world, 256);
    Scene_ActivateTriggersOfKind(&world, -1);
    Test_Check(s_activations == 1, "a kind no byte holds activates none");
    Test_Check(Scene_TestTriggerKindFlags((char *)&world, 255) == 0,
               "a trigger not yet entered holds its kind");
    records[1].flags = 0x40;
    Test_Check(Scene_TestTriggerKindFlags((char *)&world, 255) == 1,
               "an entered trigger completes its kind");
    free(records);
}

static SharedPlayer players[2];
static Shared_PlayerSettingsRecord settings[2];
static CPlayerPool pool;

static void reset_match(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(players, 0, sizeof players);
    memset(settings, 0, sizeof settings);
    memset(&pool, 0, sizeof pool);
    players[0].controlKind = 1;
    players[0].record = &settings[0];
    players[1].record = &settings[1];
    pool.m_Players = players;
    pool.count = 2;
    pool.m_ActiveList.head = (void *)&players[0];
    g_gameSettings.local = 1;
    g_gameSettings.counters.teams = 1;
    s_roundEnds = 0;
}

/** Runs the clock of a timed match until the round ends and returns the frames it took. */
static int frames_to_end(float units, float hz, int limit) {
    reset_match();
    g_gameSettings.counters.timeLimit = units;
    g_frameElapsedTime = 15.0f / hz;
    int frames = 0;
    while (s_roundEnds == 0 && frames < limit) {
        Playerai_UpdateRoundLimits(&pool);
        frames++;
    }
    for (int i = 0; i < 3; i++)
        Playerai_UpdateRoundLimits(&pool);
    return frames;
}

static void check_match_clock(void) {
    static const struct {
        float hz;
        int slack;
    } rates[] = {{1, 0}, {37, 1}, {984, 48}}; /* the clock is a float, so small steps round */
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const int expected = (int)rates[i].hz * 60;
        const int frames = frames_to_end(900.0f, rates[i].hz, expected * 2);
        Test_Check(abs(frames - expected) <= rates[i].slack,
                   "a minute ends after a minute of frames");
        Test_Check(s_roundEnds == 1, "a round ends once");
        Test_Check(g_gameSettings.counters.timeLimit == 0.0f, "an expired clock stands at zero");
    }
    Test_Check(frames_to_end(FLT_MIN, 37, 5) == 1 && s_roundEnds == 1,
               "the smallest time left ends at once");

    static const float idle[] = {0.0f, -0.0f, -1.0f, -FLT_MAX, NAN, -INFINITY};
    for (size_t i = 0; i < sizeof idle / sizeof idle[0]; i++) {
        frames_to_end(idle[i], 37, 5);
        Test_Check(s_roundEnds == 0, "a match with no time left to count never times out");
    }
    frames_to_end(INFINITY, 1, 5);
    Test_Check(s_roundEnds == 0 && isinf(g_gameSettings.counters.timeLimit),
               "an endless clock stays endless");

    reset_match();
    g_gameSettings.counters.timeLimit = 15.0f;
    g_frameElapsedTime = 100.0f;
    g_gameSession.clockPaused = 1;
    Playerai_UpdateRoundLimits(&pool);
    g_gameSession.clockPaused = 0;
    players[0].controlKind = 0;
    Playerai_UpdateRoundLimits(&pool);
    pool.m_ActiveList.head = nullptr;
    Playerai_UpdateRoundLimits(&pool);
    Test_Check(s_roundEnds == 0 && g_gameSettings.counters.timeLimit == 15.0f,
               "a paused or empty match keeps its time");
    g_frameElapsedTime = 1.0f;
}

static void check_time_limit_setup(void) {
    static const struct {
        u8 mode;
        s8 laps;
        float units;
    } custom[] = {
        {0, 0, -1.0f},
        {0, 1, 900.0f},
        {0, INT8_MAX, 114300.0f},
        {0, INT8_MIN, -115200.0f},
    };
    for (size_t i = 0; i < sizeof custom / sizeof custom[0]; i++) {
        reset_match();
        g_gameSettings.controllerMode = custom[i].mode;
        g_gameSettings.laps = custom[i].laps;
        memset(g_gameSettings.counters.scores, 0xFF, sizeof g_gameSettings.counters.scores);
        Random_StartFragTagMatch();
        Test_Check(g_gameSettings.counters.timeLimit == custom[i].units,
                   "a match takes its time limit, and none as -1");
        Test_Check(g_gameSettings.counters.scores[0] == 0 && g_gameSettings.counters.scores[4] == 0,
                   "the scores restart at zero");
    }

    static struct Preset preset;
    static const u8 short_modes[] = {2, 3};
    for (size_t i = 0; i < sizeof short_modes; i++) {
        reset_match();
        memset(&preset, 0, sizeof preset);
        g_currentStagePreset = &preset;
        g_gameSettings.controllerMode = short_modes[i];
        g_gameSettings.laps = 9;
        Random_StartFragTagMatch();
        Test_Check(g_gameSettings.counters.timeLimit == -1.0f,
                   "a stage with no time has no limit whatever the custom setting holds");
        preset.time = 1;
        Random_StartFragTagMatch();
        Test_Check(g_gameSettings.counters.timeLimit == 15.0f, "a stage time counts in seconds");
    }
}

static void check_score_limits(void) {
    reset_match();
    g_gameSettings.counters.scores[4] = INT32_MAX;
    Test_Check(Player_CheckTeamPointWin(&pool) == 0, "a point target of zero is no target");
    g_gameSettings.counters.otherLimit = INT32_MAX;
    Test_Check(Player_CheckTeamPointWin(&pool) == 1, "the largest score meets the largest target");
    g_gameSettings.counters.scores[4] = INT32_MAX - 1;
    Test_Check(Player_CheckTeamPointWin(&pool) == 0, "one point short is no win");
    g_gameSettings.counters.scores[4] = INT32_MIN;
    g_gameSettings.counters.otherLimit = 1;
    Test_Check(Player_CheckTeamPointWin(&pool) == 0, "the lowest score wins nothing");

    reset_match();
    settings[0].deathsSpecial[0] = 100;
    settings[0].deathsSpecial[7] = 2;
    Test_Check(Player_CheckTotalScoreWin(&pool) == 0, "a tag limit of zero is no limit");
    g_gameSettings.counters.m_FragTagLimit = 3;
    Test_Check(Player_CheckTotalScoreWin(&pool) == 0, "a player's own column does not count");
    g_gameSettings.counters.m_FragTagLimit = 2;
    Test_Check(Player_CheckTotalScoreWin(&pool) == 1, "the last column counts");
    pool.m_ActiveList.head = nullptr;
    Test_Check(Player_CheckTotalScoreWin(&pool) == 0, "an empty match has no winner");
}

static void check_clock_placement(void) {
    static const struct {
        float width, height;
    } screens[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < sizeof screens / sizeof screens[0]; i++) {
        const float square = (4.0f / 3.0f) / (screens[i].width / screens[i].height);
        for (int views = 1; views <= 4; views++) {
            const float share = views == 1 ? 1.0f : 0.5f;
            const HudCounterView view = {0, 0, 320 * share, 240 * share, 320, 240, square};
            const HudScorePlace clock = Hud_ClockPlace(&view, views);
            const float row = views == 1 ? HUD_CLOCK_ROW : HUD_CLOCK_SPLIT_ROW;
            Test_Check(clock.x == 160.0f && fabsf(clock.y - row * 240.0f / 360.0f) < 0.001f,
                       "the clock is centred on every screen");
            Test_Check(fabsf(clock.scale - share * 240.0f / 360.0f) < 0.001f &&
                           isfinite(clock.across) && clock.across > 0.0f,
                       "the clock takes the scale of one view");
        }
    }
    const HudCounterView empty = {0, 0, 0, 0, 320, 240, 1};
    const HudScorePlace clock = Hud_ClockPlace(&empty, 0);
    Test_Check(clock.scale == 0.0f && clock.across == 0.0f && isfinite(clock.y),
               "an empty view draws nothing");
}

static void check_pickup_refusals(void) {
    static SharedPlayer player;
    memset(&player, 0, sizeof player);
    Test_Check(Pickup_CanCollect(nullptr, nullptr) == 0 && Pickup_CanCollect(nullptr, &player) == 0,
               "a missing item is not collected");
    Test_Check(Pickup_DispatchHandler(nullptr, nullptr, 0) == 0, "no player takes nothing");
    Test_Check(Pickup_DispatchHandler(&player, nullptr, 5057) == 0 && player.health == 0,
               "a dead player takes nothing");

    reset_match();
    players[0].health = 1;
    static const s32 unknown[] = {INT32_MIN, -1, 0, INT32_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++)
        Test_Check(Pickup_DispatchHandler(&players[0], nullptr, unknown[i]) == 0 &&
                       players[0].health == 1,
                   "an unknown item is not handled");

    Test_Check(Pickup_ToggleEffectAndFlash(nullptr) == 0, "no player has no effect to toggle");
    player.score = INT32_MIN;
    Test_Check(Pickup_ToggleEffectAndFlash(&player) == 1 && player.score == 0,
               "a set effect is cleared");
    Test_Check(Pickup_ToggleEffectAndFlash(&player) == 1 && player.score == 1,
               "a clear effect is set");
}

/**
 * Runs the level, trigger, objective and score edge checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    check_group_ranges();
    check_trigger_ranges();
    check_trigger_kinds();
    check_match_clock();
    check_time_limit_setup();
    check_score_limits();
    check_clock_placement();
    check_pickup_refusals();
    puts("game level edges: ok");
    return 0;
}
