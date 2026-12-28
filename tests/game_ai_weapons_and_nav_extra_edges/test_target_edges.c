/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Target priority of the computer player: who is dropped, who is preferred, which distance wins and
 * the range limit. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/RUNNER_MATCH.H"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { SLOTS = 10, PLAYERS = 12, ALIVE = 100, FLAGGED = 0x100000 };

struct Shared_Game g_gameSettings;

s32 Target_UpdateTargetSelection(void *controller);
s32 Target_IsPreferredTargetAccepted(AiController *controller);
s32 Target_CountAcceptedTargets(AiController *controller);
s32 Target_FindNearestFlaggedTarget(AiController *controller);

static CVector3 eye;
static s32 keepsTarget;

/** No scenario runs, so the bots drive no seat of a human. */
int Runner_BotPilot(void) {
    return 0;
}

CVector3 *Scaled_GetControllerPosition(AiController *controller) {
    (void)controller;
    return &eye;
}
s32 Scaled_MatchesBehaviorStateFilter(AiController *controller) {
    (void)controller;
    return keepsTarget;
}
f32 Graphu64_GetPointDistance(f32 *a, f32 *b) {
    const CVector3 *from = (const CVector3 *)a, *to = (const CVector3 *)b;
    const f32 x = from->x - to->x, y = from->y - to->y, z = from->z - to->z;
    return sqrtf(x * x + y * y + z * z);
}

/* Player 0 is the bot, the others stand along the x axis. */
static SharedPlayer players[PLAYERS];
static Shared_PlayerSettingsRecord records[PLAYERS];
static AiController bot;

static void reset(void) {
    memset(players, 0, sizeof players);
    memset(records, 0, sizeof records);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < PLAYERS; ++i) {
        players[i].actor.behavior.animation = &players[i];
        players[i].actor.flags = FLAGGED;
        players[i].record = &records[i];
        players[i].health = ALIVE;
    }
    bot = (AiController){.player = &players[0]};
    keepsTarget = 1;
}

static void place(int who, float x) {
    players[who].actor.position0 = (CVector3){x, (float)who, -(float)who};
}

static void candidate(int slot, int who, s32 distance, s32 accepted) {
    bot.candidates[slot] = &players[who].actor;
    bot.candidateDistances[slot] = distance;
    bot.candidateAccepted[slot] = accepted;
    if (slot >= bot.candidateCount)
        bot.candidateCount = slot + 1;
}

static bool aims_at(int who) {
    const CVector3 at = players[who].actor.position0;
    return bot.target == (void *)&players[who] && bot.targetPosition.x == at.x &&
           bot.targetPosition.y == at.y && bot.targetPosition.z == at.z;
}

static void test_counts_and_nearest(void) {
    const int counts[] = {0, 1, 4, SLOTS};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        reset();
        for (int i = 0; i < counts[c]; ++i)
            candidate(i, i + 1, 1000 - i, 1);
        Test_Check(Target_CountAcceptedTargets(&bot) == counts[c], "every accepted slot counts");
        Test_Check(Target_FindNearestFlaggedTarget(&bot) == counts[c] - 1,
                   "the nearest of the slots");
    }
    reset();
    candidate(0, 1, INT32_MAX, 1);
    candidate(1, 2, 0, 0);
    candidate(2, 3, 0, 1);
    players[3].actor.flags = 0;
    candidate(3, 4, INT32_MAX, 1);
    Test_Check(Target_CountAcceptedTargets(&bot) == 3, "a refused slot does not count");
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == 0,
               "refused and unflagged are passed, a tie keeps the first");
    players[1].actor.flags = 0x200000;
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == 0, "either flag allows targeting");
    candidate(3, 4, 0, 1);
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == 3, "distance zero wins");
}

static void test_preferred(void) {
    reset();
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 0, "no preferred target");
    bot.preferred = &players[SLOTS].actor;
    /* The game fills the slots from the first one up. */
    for (int i = 0; i < SLOTS - 1; ++i)
        candidate(i, i + 1, i + 1, 1);
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 0, "preferred but not a candidate");
    candidate(SLOTS - 1, SLOTS, 500, 0);
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 0, "preferred but refused");
    candidate(SLOTS - 1, SLOTS, 500, 1);
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 1, "preferred in the last slot");
    place(SLOTS, 500.0f);
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && aims_at(SLOTS),
               "the preferred one beats a nearer one");
    bot.target = nullptr;
    players[SLOTS].actor.flags = 0;
    Target_UpdateTargetSelection(&bot);
    Test_Check(aims_at(1), "a preferred one without the flags is not preferred");
}

static void test_dropped_targets(void) {
    for (int reason = 0; reason < 3; ++reason) {
        reset();
        place(1, 10.0f);
        bot.target = &players[1].actor;
        if (reason == 0)
            players[1].health = 0;
        if (reason == 1)
            players[1].fxFlags = 0x20;
        if (reason == 2)
            g_gameSettings.counters.teams = 1;
        Test_Check(Target_UpdateTargetSelection(&bot) == 1 && bot.target == nullptr,
                   "dead, stunned or a team mate");
    }
    reset();
    place(1, 10.0f);
    g_gameSettings.counters.teams = 1;
    records[1].rank = 1;
    bot.target = &players[1].actor;
    Target_UpdateTargetSelection(&bot);
    Test_Check(aims_at(1), "the other team stays a target");

    reset();
    candidate(0, 1, 10, 1);
    players[1].actor.flags = 0;
    keepsTarget = 0;
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && bot.target == nullptr,
               "only unflagged candidates");
}

static void test_distance_and_range(void) {
    reset();
    place(1, 100.0f);
    place(2, 50.0f);
    bot.target = &players[1].actor;
    const f32 current = Graphu64_GetPointDistance(&eye.x, &players[1].actor.position0.x);
    candidate(0, 2, (s32)ceilf(current), 1);
    Target_UpdateTargetSelection(&bot);
    Test_Check(aims_at(1), "a candidate that is not closer does not take over");
    candidate(0, 2, (s32)ceilf(current) - 1, 1);
    Target_UpdateTargetSelection(&bot);
    Test_Check(aims_at(2), "a closer candidate takes over");

    const float range[] = {3072.0f, nextafterf(3072.0f, FLT_MAX), 1.0e18f};
    for (size_t i = 0; i < sizeof range / sizeof range[0]; ++i) {
        reset();
        players[1].actor.position0 = (CVector3){range[i], 0.0f, 0.0f};
        bot.target = &players[1].actor;
        bot.state = 1;
        Target_UpdateTargetSelection(&bot);
        Test_Check(range[i] > 3072.0f ? bot.target == nullptr : aims_at(1),
                   "state 1 gives up past 3072");
        bot.target = &players[1].actor;
        bot.state = 0;
        Target_UpdateTargetSelection(&bot);
        Test_Check(aims_at(1), "another state holds on at any distance");
    }
}

int main(void) {
    test_counts_and_nearest();
    test_preferred();
    test_dropped_targets();
    test_distance_and_range();
    return 0;
}
