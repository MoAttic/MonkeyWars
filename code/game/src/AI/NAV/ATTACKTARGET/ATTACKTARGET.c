#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/REC.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "AI/NAV/SIGHT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "TYPES.H"
#include "stddef.h"
#include "AI/NAV/ATTACKTARGET/ATTACKTARGET.H"

extern CNavData g_navigationGraph;
extern SharedPlayer *Playerai_GetPlayerByIndex(void *pool, u32 playerIndex);
extern f32 Graphu64_GetPointDistance(void *firstPoint, void *secondPoint);
extern f32 Scaled_GetScaledAttackRange(AiController *controller);
extern f32 Scaled_GetScaledAggression(AiController *controller);
extern f32 Barrel_GetSignedAngleToPoint(SharedPlayer *actor, CVector3 point);
extern s32 Route_GetRouteRelation(void *table, s32 from, s32 to);
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index);

enum {
    HEALTH_POINT = 256, /* health is 24.8 fixed point */
    NO_DISTANCE = -1,
    TRIAL_HUNTER = 12, /* the trial character that hunts its target wherever it is */
    HIT_REMEMBERED = 451 /* attackedTimer counts down from 500, so a hit counts for 50 frames */
};

/* Where a target stands to the heading of a bot: how near it must be, and how much farther it counts than one ahead. */
typedef struct NoticeBand {
    f32 reach;
    f32 weight;
} NoticeBand;
static const NoticeBand AHEAD = {1536.0f, 1.0f};
static const NoticeBand BESIDE = {921.6f, 1.1f};
static const NoticeBand BEHIND = {512.0f, 1.2f};

static const f32 FAVORED_WEIGHT = 0.8f; /* a tagged player and a human count as nearer */
static const f32 CALM_WEIGHT = 0.5f;    /* what the calm of a character adds to the distance of who hit it */
static const f32 GUARD_REACH = 1024.0f; /* how near the monkey a player stands to threaten it */
static const f32 GUARD_WEIGHT = 0.5f;   /* a threat to the monkey a partner guards counts as this much nearer */

s32 Nav_CollectEnemyTargets(AiController *self) {
    SharedPlayer *player = self->player;
    for (s32 i = 0; i < AI_CANDIDATE_SLOTS; ++i) {
        self->candidates[i] = NULL;
        self->candidateAccepted[i] = 0;
        self->candidateDistances[i] = NO_DISTANCE;
    }
    s32 count = 0;
    for (u32 seat = 0; seat < COM_SEAT_MAX; ++seat) {
        SharedPlayer *other = Playerai_GetPlayerByIndex(g_gameSession.menu, seat);
        if (!other || other == player || other->health < HEALTH_POINT) continue;
        if (g_gameSettings.counters.teams && other->record->rank == player->record->rank) continue;
        if (Player_AreRunMates(player, other)) continue;
        self->candidates[count] = other;
        self->candidateDistances[count] = (s32)(Graphu64_GetPointDistance(&player->actor.position0, &other->actor.position0));
        self->candidateAccepted[count] = Nav_EvaluateAttackTarget(self, count);
        ++count;
    }
    self->candidateCount = count;
    return 1;
}

static void weigh(s32 *distance, f32 weight) {
    *distance = (s32)((f32)*distance * weight);
}

static const NoticeBand *bandAt(f32 angle) {
    const f32 off = RW_ABS(angle);
    if (off <= RW_PI_F6 / 4) return &AHEAD;
    if (off <= RW_PI_F6 * 3 / 4) return &BESIDE;
    return &BEHIND;
}

static void weighByBand(s32 *distance, const NoticeBand *band) {
    if (band != &AHEAD) weigh(distance, band->weight);
}

static s32 huntsAnywhere(const AiController *brain) {
    const Shared_PlayerSettingsRecord *record = ((SharedPlayer *)brain->player)->record;
    return g_gameSettings.counters.enabled && record->controlMode && record->character == TRIAL_HUNTER;
}

/* Whether a bot notices a target it was not hit by, and can walk to it. */
static s32 notices(AiController *brain, SharedPlayer *target, s32 *distance, const NoticeBand *band, f32 range) {
    if (*distance < (s32)(range * band->reach)) {
        weighByBand(distance, band);
    } else if (!huntsAnywhere(brain)) {
        return 0;
    }
    if (G_IsMonkey(target->record)) weigh(distance, FAVORED_WEIGHT);
    if (Player_IsHumanSeat(target)) weigh(distance, FAVORED_WEIGHT);
    return Route_GetRouteRelation(&g_navigationGraph, brain->current, ((AiController *)target->aiController)->current) != 0;
}

/* The human a Trial partner guards in Frag Tag: its living run mate while that human is the monkey, else none. */
static SharedPlayer *guardedMonkey(SharedPlayer *self) {
    if (!Seat_IsTrialPartner(self->record)) return nullptr;
    for (u32 seat = 0; seat < COM_SEAT_MAX; ++seat) {
        SharedPlayer *other = Playerai_GetPlayerByIndex(g_gameSession.menu, seat);
        if (!other || other == self || other->health < HEALTH_POINT) continue;
        if (Player_IsHumanSeat(other) && G_IsMonkey(other->record) && Player_AreRunMates(self, other)) return other;
    }
    return nullptr;
}

/* Whether a player threatens the monkey: it hunts the monkey or stands within GUARD_REACH of it. */
static s32 threatens(SharedPlayer *target, SharedPlayer *monkey) {
    const AiController *hunter = (const AiController *)target->aiController;
    if (hunter != nullptr && hunter->target == &monkey->actor) return 1;
    return Graphu64_GetPointDistance(&target->actor.position0, &monkey->actor.position0) < GUARD_REACH;
}

/* Scores one attack candidate of a bot. It must be in sight range and nearer than a reach that shrinks from ahead to behind
 * and grows with the attack range of the difficulty. A player that just hit the bot is noticed from twice the reach ahead,
 * and an aggressive character counts it as nearer. A trial hunter knows where its target is without seeing it. A Trial
 * partner of a run whose human is the monkey of Frag Tag guards that human: a player in sight that hunts the monkey or stands near it
 * is noticed at any reach and counts as half as far, and no other player is noticed but one that just hit the partner. */
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index) {
    SharedPlayer *target = ((LevelActor *)brain->candidates[index])->behavior.animation;
    s32 *distance = &brain->candidateDistances[index];

    if ((u32)target->fxFlags & (u32)PLAYER_FX_CLOAKED) return 0;
    if (!huntsAnywhere(brain) && !Nav_WithinSight(brain->player, target)) return 0;
    SharedPlayer *monkey = guardedMonkey(brain->player);
    if (monkey != nullptr && threatens(target, monkey)) {
        weigh(distance, GUARD_WEIGHT);
        return 1;
    }
    const f32 range = Scaled_GetScaledAttackRange(brain);
    const NoticeBand *band = bandAt(Barrel_GetSignedAngleToPoint(brain->player, target->actor.position0));
    if (monkey == nullptr && notices(brain, target, distance, band, range)) return 1;
    if (brain->lastAttacker != target || brain->attackedTimer < HIT_REMEMBERED) return 0;
    if (*distance >= (s32)(range * AHEAD.reach) * 2) return 0;
    weighByBand(distance, band);
    weigh(distance, (1.0f - Scaled_GetScaledAggression(brain)) * CALM_WEIGHT + CALM_WEIGHT);
    return 1;
}
