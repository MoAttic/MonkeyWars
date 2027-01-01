/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bot target collection, scoring and selection, and the flag marker decision, at the edges: no
 * candidates, one, a full match, ties, teams, dead players, hostile coordinates. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TYPES.H"
#include "test_check.h"
#include "match_roles.h"

extern s32 Target_UpdateTargetSelection(void *object);
extern s32 Target_IsPreferredTargetAccepted(AiController *controller);
extern s32 Target_CountAcceptedTargets(AiController *controller);
extern s32 Target_FindNearestFlaggedTarget(AiController *controller);
extern s32 Nav_CollectEnemyTargets(AiController *self);
extern s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index);
extern s32 Nav_ShouldSeekUnclaimedTeamMarker(void **controller);

enum { SEATS = COM_SEAT_MAX, SLOTS = AI_CANDIDATE_SLOTS, PLAYER_ACTOR = 0x300000 };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct CNavData_t g_navigationGraph;
float g_teamMarkerSeekRandomRange = 1.0f;
float g_teamMarkerAggressionScale = 0.2f;
float g_teamMarkerSeekBaseThreshold = 0.6f;

static SharedPlayer s_players[SEATS];
static AiController s_brains[SEATS];
static int s_seated;
static f32 s_angle;
static f32 s_aggression;
static f32 s_roll;
static int s_routed;
static int s_filtered;
static int s_within_sight;
static void *s_marker_holder;
static CVector3 s_here;

SharedPlayer *Playerai_GetPlayerByIndex(void *pool, u32 index) {
    (void)pool;
    return index < (u32)s_seated ? &s_players[index] : NULL;
}
f32 Graphu64_GetPointDistance(void *first, void *second) {
    const f32 *a = first, *b = second;
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) +
                 (a[2] - b[2]) * (a[2] - b[2]));
}
f32 Scaled_GetScaledAttackRange(AiController *brain) {
    (void)brain;
    return 1.0f;
}
f32 Scaled_GetScaledAggression(AiController *brain) {
    (void)brain;
    return s_aggression;
}
f32 Barrel_GetSignedAngleToPoint(SharedPlayer *actor, CVector3 point) {
    (void)actor;
    (void)point;
    return s_angle;
}
s32 Route_GetRouteRelation(void *table, s32 from, s32 to) {
    (void)table;
    (void)from;
    (void)to;
    return s_routed;
}
s32 Nav_WithinSight(const SharedPlayer *bot, const SharedPlayer *target) {
    (void)bot;
    (void)target;
    return s_within_sight;
}
CVector3 *Scaled_GetControllerPosition(AiController *brain) {
    (void)brain;
    return &s_here;
}
s32 Scaled_MatchesBehaviorStateFilter(AiController *brain) {
    (void)brain;
    return s_filtered;
}
void *Playerai_FindPlayerWithMarker(char *pool) {
    (void)pool;
    return s_marker_holder;
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    return low + (high - low) * s_roll;
}

/** Seats a number of living players in a row along x, a hundred units apart, each its own team. */
static void seat(int players) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(s_brains, 0, sizeof s_brains);
    G_RolesEnd();
    s_seated = players;
    s_angle = 0.0f;
    s_aggression = 0.0f;
    s_roll = 0.0f;
    s_routed = 1;
    s_filtered = 1;
    s_within_sight = 1;
    s_marker_holder = NULL;
    s_here = (CVector3){0.0f, 0.0f, 0.0f};
    for (int i = 0; i < SEATS; ++i) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].record->rank = (u8)i;
        s_players[i].aiController = &s_brains[i];
        s_players[i].health = 100 * 256; /* 8.8 fixed point */
        s_players[i].computerControlled = 1;
        s_players[i].actor.behavior.animation = &s_players[i];
        s_players[i].actor.flags = PLAYER_ACTOR;
        s_players[i].actor.position0.x = 100.0f * (f32)i;
        s_brains[i].player = &s_players[i];
    }
}

static void collection_counts(void) {
    const struct {
        int players, enemies;
    } sizes[] = {{0, 0}, {1, 0}, {2, 1}, {4, 3}, {SEATS, SEATS - 1}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        seat(sizes[i].players);
        for (int slot = 0; slot < SLOTS; ++slot) {
            s_brains[0].candidates[slot] = &s_players[0];
        }
        Test_Check(Nav_CollectEnemyTargets(&s_brains[0]) == 1, "collection always reports done");
        Test_Check(s_brains[0].candidateCount == sizes[i].enemies,
                   "every other player is a candidate");
        for (int slot = sizes[i].enemies; slot < SLOTS; ++slot) {
            Test_Check(s_brains[0].candidates[slot] == NULL &&
                           s_brains[0].candidateDistances[slot] == -1,
                       "a stale candidate slot is cleared");
        }
    }
    seat(SEATS);
    g_gameSettings.counters.teams = 1;
    for (int i = 0; i < SEATS; ++i) {
        s_players[i].record->rank = (u8)(i % 2);
    }
    (void)Nav_CollectEnemyTargets(&s_brains[0]);
    Test_Check(s_brains[0].candidateCount == SEATS / 2, "in a full team match the other half are enemies");
    for (int i = 0; i < SEATS; ++i) {
        s_players[i].record->rank = 0;
    }
    (void)Nav_CollectEnemyTargets(&s_brains[0]);
    Test_Check(s_brains[0].candidateCount == 0, "one team alone has no enemy");

    seat(4);
    s_players[1].health = 255; /* below one whole point of 8.8 health */
    s_players[2].health = -256;
    s_players[3].health = 256;
    (void)Nav_CollectEnemyTargets(&s_brains[0]);
    Test_Check(s_brains[0].candidateCount == 1 && s_brains[0].candidates[0] == &s_players[3],
               "dead players are skipped and the list has no hole");
}

static void scoring_bands(void) {
    const struct {
        f32 angle;
        s32 distance, accepted, weighted;
    } cases[] = {
        {0.0f, 1535, 1, 1535}, {0.0f, 1536, 0, 1536}, {-0.7f, 1000, 1, 1000},
        {1.5f, 920, 1, 1012},  {-1.5f, 921, 0, 921},  {3.14f, 500, 1, 600},
        {-3.14f, 512, 0, 512}, {100.0f, 500, 1, 600}, {INFINITY, 512, 0, 512},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        seat(2);
        s_angle = cases[i].angle;
        s_brains[0].candidates[0] = &s_players[1];
        s_brains[0].candidateDistances[0] = cases[i].distance;
        Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == cases[i].accepted,
                   "the angle picks the cutoff");
        Test_Check(abs(s_brains[0].candidateDistances[0] - cases[i].weighted) <= 1,
                   "the angle weighs the distance");
    }
    seat(2);
    s_brains[0].candidates[0] = &s_players[1];
    s_players[1].fxFlags = 0x20;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 0, "a hidden target is never accepted");

    seat(2);
    s_brains[0].candidates[0] = &s_players[1];
    s_brains[0].candidateDistances[0] = 1000;
    s_players[1].computerControlled = 0;
    (void)Nav_EvaluateAttackTarget(&s_brains[0], 0);
    Test_Check(abs(s_brains[0].candidateDistances[0] - 800) <= 1,
               "a human target counts as nearer");

    seat(2);
    s_routed = 0;
    s_brains[0].candidates[0] = &s_players[1];
    s_brains[0].candidateDistances[0] = 3000;
    s_brains[0].lastAttacker = &s_players[1];
    s_brains[0].attackedSeconds = 1.0f / 30.0f;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 1,
               "a recent attacker is accepted without a route");
    s_brains[0].candidateDistances[0] = 3072;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 0,
               "an attacker past twice the near cutoff is not");
    s_brains[0].candidateDistances[0] = 100;
    s_brains[0].attackedSeconds = 0.0f;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 0, "an old attack no longer counts");
}

/** A target beyond what it can see itself is not noticed, not even by whom it hit. Only a trial hunter goes for it. */
static void sight_limit(void) {
    seat(2);
    s_within_sight = 0;
    s_brains[0].candidates[0] = &s_players[1];
    s_brains[0].candidateDistances[0] = 100;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 0, "a target out of sight is not noticed");
    s_brains[0].lastAttacker = &s_players[1];
    s_brains[0].attackedSeconds = 5.0f / 3.0f;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 0, "nor when it hit the bot");
    g_gameSettings.counters.enabled = 1;
    s_players[0].record->controlMode = 1;
    s_players[0].record->character = 12;
    s_brains[0].candidateDistances[0] = 9000;
    Test_Check(Nav_EvaluateAttackTarget(&s_brains[0], 0) == 1, "a trial hunter goes for it");
}

/** Fills one candidate slot of the first brain with a seated player. */
static void offer(int slot, int player, s32 distance, int accepted) {
    s_brains[0].candidates[slot] = &s_players[player];
    s_brains[0].candidateDistances[slot] = distance;
    s_brains[0].candidateAccepted[slot] = accepted;
    s_brains[0].candidateCount = slot + 1;
}

/** In Frag Tag of a run of two players the bot partner guards Player 1 as the monkey. Player 1 stands at x = 0, the partner at
 * 3000, an opponent beside the partner at 3100 and another at 2000. The partner goes for the one that hunts Player 1 or stands
 * near Player 1, past one that is nearer to itself, and else for nobody but one that hit it. */
static void partner_guards_monkey(void) {
    seat(4);
    Test_Roles(ROLES_FRAG_TAG);
    g_gameSettings.controllerMode = PARTNER_MODE_RUN;
    for (int i = 0; i < 4; ++i) {
        s_players[i].record->enabled = 1;
        s_players[i].record->locked = 1;
    }
    s_players[0].computerControlled = 0;
    s_players[0].record->locked = 0;
    s_players[1].record->partner = PARTNER_CHOSEN;
    s_players[1].actor.position0.x = 3000.0f;
    s_players[2].actor.position0.x = 3100.0f;
    s_players[3].actor.position0.x = 2000.0f;
    G_MonkeyMark(s_players[0].record);
    AiController *partner = &s_brains[1];

    s_brains[3].target = &s_players[0];
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(partner->candidateCount == 2 && partner->candidates[0] == &s_players[2] &&
                   partner->candidates[1] == &s_players[3],
               "the partner never takes Player 1 as a candidate");
    Test_Check(partner->candidateAccepted[0] == 0, "an opponent that leaves the monkey alone is not noticed");
    Test_Check(partner->candidateAccepted[1] == 1 && partner->candidateDistances[1] == 500,
               "the hunter of the monkey is noticed past the reach and counts as half as far");
    (void)Target_UpdateTargetSelection(partner);
    Test_Check(partner->target == &s_players[3], "the partner goes for the hunter of the monkey");

    s_brains[3].target = NULL;
    s_players[3].actor.position0.x = 500.0f;
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(partner->candidateAccepted[0] == 0 && partner->candidateAccepted[1] == 1 &&
                   partner->candidateDistances[1] == 1250,
               "an opponent near the monkey is a threat too");

    s_players[3].actor.position0.x = 2000.0f;
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(Target_CountAcceptedTargets(partner) == 0, "with no threat to the monkey the partner hunts nobody");
    partner->lastAttacker = &s_players[2];
    partner->attackedSeconds = 5.0f / 3.0f;
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(partner->candidateAccepted[0] == 1, "one that hits the partner is noticed");
    partner->lastAttacker = NULL;

    G_MonkeyFree(s_players[0].record);
    s_brains[3].target = &s_players[0];
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(partner->candidateAccepted[0] == 1 && partner->candidateDistances[0] == 100 &&
                   partner->candidateAccepted[1] == 1 && partner->candidateDistances[1] == 1000,
               "while Player 1 is not the monkey the partner fights as any bot");
    G_MonkeyMark(s_players[0].record);
    s_players[1].record->partner = PARTNER_NONE;
    (void)Nav_CollectEnemyTargets(partner);
    Test_Check(partner->candidateCount == 3 && partner->candidates[0] == &s_players[0] &&
                   partner->candidateAccepted[1] == 1 && partner->candidateDistances[1] == 100,
               "a bot that is no partner counts Player 1 among its enemies and fights the nearest");
}

/** Tells whether a bot that fights a player goes on with it when it has no other to pick. */
static bool keeps_fighting(AiController *brain, SharedPlayer *player) {
    brain->candidateCount = 0;
    brain->target = &player->actor;
    (void)Target_UpdateTargetSelection(brain);
    return brain->target == &player->actor;
}

/** Tells whether a bot takes a player as a candidate and notices it. */
static bool hunts(AiController *brain, const SharedPlayer *player) {
    (void)Nav_CollectEnemyTargets(brain);
    for (int i = 0; i < brain->candidateCount; ++i) {
        if (brain->candidates[i] == (const void *)player) {
            return brain->candidateAccepted[i] != 0;
        }
    }
    return false;
}

/** In a regular Trial with two players the opponents hunt every person and the partner, with and without teams. Without teams
 * all fighters hold the same rank, which then says nothing, and the partner hunts the person as it hunts an opponent. With
 * teams it leaves the person alone. */
static void trial_opponents(void) {
    enum { FIRST = 0, SECOND = 1, OPPONENTS = 2, FIGHTERS = 4 };
    for (int row = 0; row < 4; ++row) {
        const bool teams = row % 2 != 0, partnered = row / 2 != 0;
        seat(FIGHTERS);
        g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
        g_gameSettings.counters.teams = teams;
        for (int i = 0; i < FIGHTERS; ++i) {
            const bool person = i == FIRST || (i == SECOND && !partnered);
            s_players[i].computerControlled = !person;
            s_players[i].record->enabled = 1;
            s_players[i].record->locked = !person;
            s_players[i].record->rank = teams && i >= OPPONENTS;
        }
        s_players[SECOND].record->partner = partnered ? PARTNER_CHOSEN : PARTNER_NONE;
        for (int bot = OPPONENTS; bot < FIGHTERS; ++bot) {
            for (int player = FIRST; player <= SECOND; ++player) {
                Test_Check(hunts(&s_brains[bot], &s_players[player]), "an opponent takes both players as targets");
                Test_Check(keeps_fighting(&s_brains[bot], &s_players[player]), "and goes on fighting either of them");
            }
            const int other = OPPONENTS + FIGHTERS - 1 - bot;
            Test_Check(hunts(&s_brains[bot], &s_players[other]) == !teams &&
                           keeps_fighting(&s_brains[bot], &s_players[other]) == !teams,
                       "opponents fight each other only without teams");
        }
        if (partnered) {
            Test_Check(hunts(&s_brains[SECOND], &s_players[FIRST]) == !teams &&
                           keeps_fighting(&s_brains[SECOND], &s_players[FIRST]) == !teams,
                       "the bot of Player 2 fights the person only without teams");
            Test_Check(hunts(&s_brains[SECOND], &s_players[OPPONENTS]) &&
                           keeps_fighting(&s_brains[SECOND], &s_players[OPPONENTS]),
                       "and fights the opponents");
        }
    }
}

static void nearest_and_ties(void) {
    seat(SEATS);
    AiController *brain = &s_brains[0];
    Test_Check(Target_FindNearestFlaggedTarget(brain) == -1, "no candidate has no nearest");
    Test_Check(Target_CountAcceptedTargets(brain) == 0, "no candidate is counted");
    brain->candidateCount = -5;
    Test_Check(Target_FindNearestFlaggedTarget(brain) == -1, "a negative count has no nearest");

    for (int slot = 0; slot < SEATS - 1; ++slot) {
        offer(slot, slot + 1, 700, 1);
    }
    Test_Check(Target_FindNearestFlaggedTarget(brain) == 0, "the first of equal distances wins");
    Test_Check(Target_CountAcceptedTargets(brain) == SEATS - 1, "a full match is counted");
    brain->candidateDistances[5] = 699;
    Test_Check(Target_FindNearestFlaggedTarget(brain) == 5, "a nearer candidate wins");
    brain->candidateAccepted[5] = 0;
    Test_Check(Target_FindNearestFlaggedTarget(brain) == 0,
               "an unaccepted candidate is passed over");
    for (int slot = 0; slot < SEATS - 1; ++slot) {
        s_players[slot + 1].actor.flags = 0;
    }
    Test_Check(Target_FindNearestFlaggedTarget(brain) == -1,
               "an actor that is no player is not targeted");

    Test_Check(Target_IsPreferredTargetAccepted(brain) == 0, "no preferred target");
    brain->preferred = &s_players[6];
    Test_Check(Target_IsPreferredTargetAccepted(brain) == 0, "an unaccepted preferred target");
    brain->preferred = &s_players[1];
    Test_Check(Target_IsPreferredTargetAccepted(brain) == 1, "an accepted preferred target");
}

static void selection(void) {
    seat(4);
    AiController *brain = &s_brains[0];
    Test_Check(Target_UpdateTargetSelection(brain) == 1 && brain->target == NULL,
               "nothing to select");

    offer(0, 1, 500, 1);
    offer(1, 2, 500, 1);
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &s_players[1], "a tie goes to the first candidate");
    Test_Check(brain->targetPosition.x == 100.0f, "the target position is copied");

    brain->candidateDistances[1] = 100;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &s_players[1], "a candidate no nearer than the target keeps it");

    s_players[1].health = 0;
    brain->candidateAccepted[0] = 0;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &s_players[2], "a dead target is dropped");

    s_players[2].fxFlags = 0x20;
    brain->candidateAccepted[1] = 0;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == NULL, "a hidden target is dropped with nothing left");

    seat(4);
    g_gameSettings.counters.teams = 1;
    s_players[1].record->rank = s_players[0].record->rank;
    brain->target = &s_players[1];
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == NULL, "a team mate is dropped");

    seat(4);
    offer(0, 1, 100, 1);
    offer(1, 2, 200, 1);
    brain->target = &s_players[1];
    brain->preferred = &s_players[2];
    s_players[2].actor.position0.x = 100.0f;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &s_players[2], "the preferred target wins an equal distance");

    seat(2);
    offer(0, 1, 5000, 0);
    brain->candidateAccepted[0] = 1;
    s_players[1].actor.position0.x = 4000.0f;
    brain->target = &s_players[1];
    brain->state = 1;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == NULL, "a pursued target past 3072 units is given up");

    seat(2);
    offer(0, 1, 100, 1);
    brain->target = &s_players[1];
    s_players[1].actor.position0 = (CVector3){NAN, INFINITY, -INFINITY};
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &s_players[1], "hostile coordinates keep the only target");
    Test_Check(isnan(brain->targetPosition.x) && isinf(brain->targetPosition.y),
               "and are copied as they are");
}

static void flag_marker(void) {
    seat(4);
    void *brain[1] = {&s_players[0]};
    s_roll = 1.0f;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 0,
               "no marker is sought outside a flag match");
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 1, "a high roll seeks the free marker");
    Test_Check(G_FlagClaim(s_players[0].record), "the bot takes the flag");
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 0, "its carrier does not seek");
    G_FlagCapture(s_players[0].record);
    s_marker_holder = &s_players[1];
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 0, "a carried marker is not sought");
    s_marker_holder = NULL;
    s_roll = g_teamMarkerSeekBaseThreshold;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 0,
               "a roll on the threshold does not seek");
    s_roll = 1.0f;
    s_aggression = NAN;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(brain) == 0, "a NaN aggression does not seek");
}

int main(void) {
    collection_counts();
    scoring_bands();
    sight_limit();
    partner_guards_monkey();
    trial_opponents();
    nearest_and_ties();
    selection();
    flag_marker();
    (void)printf("bot_edges_targets: collection, scoring, the partner guard, selection and the flag marker\n");
    return 0;
}
