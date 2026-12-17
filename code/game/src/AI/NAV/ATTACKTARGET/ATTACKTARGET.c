#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"

#include "stddef.h"
#include "TYPES.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/MATH_HELPERS.H"

typedef struct Team {
    char pad0[0x92];
    u8 id;
} Team;

#if __SIZEOF_POINTER__ > 4
typedef struct Racer {
    char pad0[0x8];
    f32 pos[3];
    char pad14[0x5D8 - 0x14];
    N64cGuestPtr team;
    char pad5DC[0x5E4 - 0x5DC];
    s32 stateBits;
} Racer;
#else
#line 16
typedef struct Racer {
    char pad0[0x8];
    f32 pos[3];
    char pad14[0x5D8 - 0x14];
    Team *team;
    char pad5DC[0x5E4 - 0x5DC];
    s32 stateBits;
} Racer;
#endif

#include "GAME/PLAYER_RULES.H"

typedef struct MatchWorld {
    char pad0[0x1860];
    Rules rules;
} MatchWorld;

#if __SIZEOF_POINTER__ > 4
typedef struct Chaser {
    N64cGuestPtr self;
    char pad4[0x34];
    s32 count;
    N64cGuestPtr target[12];
    s32 cost[10];
    s32 dist[10];
} Chaser;
#else
#line 32
typedef struct Chaser {
    Racer *self;
    char pad4[0x34];
    s32 count;
    Racer *target[12];
    s32 cost[10];
    s32 dist[10];
} Chaser;
#endif

Racer *Playerai_GetPlayerByIndex(MatchWorld *world, u32 playerIndex);
f32 Graphu64_GetPointDistance(void *firstPoint, void *secondPoint);
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index);

s32 Nav_CollectEnemyTargets(Chaser *self) {
    s32 i;
    s32 count;
    Racer *other;
    MatchWorld *world;
    Rules *rules;

    for (i = 0; i < 10; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(self->target[i], NULL);
#else
#line 53
        self->target[i] = NULL;
#endif
        self->cost[i] = 0;
        self->dist[i] = -1;
    }
    count = 0;
    i = count;
    world = (MatchWorld *)&g_playerViewRenderContext;
    rules = &world->rules;
    for (; i < 8; i++) {
        other = Playerai_GetPlayerByIndex(world, i);
#if __SIZEOF_POINTER__ > 4
        if (other != NULL && other != GUEST_GET(self->self, Racer *)
#else
#line 63
        if (other != NULL && other != self->self
#endif
#if __SIZEOF_POINTER__ > 4
            && (rules->teams == 0 || GUEST_GET(other->team, Team *)->id != GUEST_GET(GUEST_GET(self->self, Racer *)->team, Team *)->id)
#else
#line 64
            && (rules->teams == 0 || other->team->id != self->self->team->id)
#endif
            && (other->stateBits >> 8) > 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(self->target[count], other);
#else
#line 66
            self->target[count] = other;
#endif
#if __SIZEOF_POINTER__ > 4
            self->dist[count] = Graphu64_GetPointDistance(&GUEST_GET(self->self, Racer *)->pos, &other->pos);
#else
#line 67
            self->dist[count] = Graphu64_GetPointDistance(&self->self->pos, &other->pos);
#endif
            self->cost[count] = Nav_EvaluateAttackTarget((AiController *)self, count);
            count++;
        }
    }
    self->count = count;
    return 1;
}


extern CNavData g_navigationGraph;
extern f32 Scaled_GetScaledAttackRange(AiController *controller);
extern f32 Scaled_GetScaledAggression(AiController *controller);
extern f32 Barrel_GetSignedAngleToPoint(Player *actor, CVector3 point);
extern s32 Route_GetRouteRelation(void *table, s32 from, s32 to);

/* Scores one attack candidate of a computer player. Its weighted distance (candidateDistances) is compared
   with a near, middle or far cutoff picked by the angle off the heading (cutoffs scale with the difficulty
   attack range); an accepted candidate is weighted by the bonus and human-target factors and kept when a
   route links the two. A candidate that hit this player in the last 50 frames is accepted again, its
   distance weighted by the angle band and the aggression. */
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index) {
#if __SIZEOF_POINTER__ > 4
    Player *target = GUEST_GET(GUEST_GET(brain->candidates[index], AiTarget *)->player, Player *);
#else
#line 89
    Player *target = brain->candidates[index]->player;
#endif
#line 90
    s32 accept = 0;
    s32 nearLimit, middleLimit, farLimit;
    s32 range;
    f32 speed, angle, scale;

    if (target->reactionFlags & 0x20) return 0;
    speed = Scaled_GetScaledAttackRange(brain);
    nearLimit = speed * 1536.0f;
    middleLimit = speed * 921.6f;
    farLimit = speed * 512.0f;
#if __SIZEOF_POINTER__ > 4
    angle = RW_ABS(Barrel_GetSignedAngleToPoint(GUEST_GET(brain->player, Player *), target->pos));
#else
#line 100
    angle = RW_ABS(Barrel_GetSignedAngleToPoint(brain->player, target->pos));
#endif
#line 101
    if (angle <= RW_PI_F6 / 4) {
        if (brain->candidateDistances[index] < nearLimit) accept = 1;
        range = 0;
    } else if (RW_PI_F6 / 4 < angle && angle <= RW_PI_F6 * 3 / 4) {
        if (brain->candidateDistances[index] < middleLimit) {
            brain->candidateDistances[index] = brain->candidateDistances[index] * 1.1f;
            accept = 1;
        }
        range = 1;
    } else {
        if (brain->candidateDistances[index] < farLimit) {
            brain->candidateDistances[index] = brain->candidateDistances[index] * 1.2f;
            accept = 1;
        }
        range = 2;
    }
#if __SIZEOF_POINTER__ > 4
    if (g_gameSettings.counters.enabled && GUEST_GET(GUEST_GET(brain->player, Player *)->profile, struct AiProfile *)->enabled && GUEST_GET(GUEST_GET(brain->player, Player *)->profile, struct AiProfile *)->character == 12) accept = 1;
#else
#line 117
    if (g_gameSettings.counters.enabled && brain->player->profile->enabled && brain->player->profile->character == 12) accept = 1;
#endif
#line 118
    if (accept) {
#if __SIZEOF_POINTER__ > 4
        if (g_gameSettings.counters.m_bFragTagOn && GUEST_GET(target->profile, struct AiProfile *)->bonus)
#else
#line 119
        if (g_gameSettings.counters.m_bFragTagOn && target->profile->bonus)
#endif
#line 120
            brain->candidateDistances[index] = brain->candidateDistances[index] * 0.8f;
        if (target->computer == 0)
            brain->candidateDistances[index] = brain->candidateDistances[index] * 0.8f;
#if __SIZEOF_POINTER__ > 4
        if (Route_GetRouteRelation(&g_navigationGraph, brain->current, GUEST_GET(target->controller, struct AiController *)->current)) return 1;
#else
#line 123
        if (Route_GetRouteRelation(&g_navigationGraph, brain->current, target->controller->current)) return 1;
#endif
#line 124
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(brain->lastAttacker, Player *)!= target || brain->attackedTimer < 451) return 0;
#else
#line 125
    if (brain->lastAttacker != target || brain->attackedTimer < 451) return 0;
#endif
#line 126
    if (brain->candidateDistances[index] < nearLimit * 2) {
        accept = 1;
        switch (range) {
        case 0:
            break;
        case 1:
            scale = 1.1f;
            brain->candidateDistances[index] = brain->candidateDistances[index] * scale;
            break;
        case 2:
            scale = 1.2f;
            brain->candidateDistances[index] = brain->candidateDistances[index] * scale;
            break;
        }
        brain->candidateDistances[index] = brain->candidateDistances[index] * ((1.0f - Scaled_GetScaledAggression(brain)) * 0.5f + 0.5f);
        return 1;
    }
    return 0;
}
#if defined(VERSION_US)
unsigned int k_AttacktargetEncodedWords[1] = {
    0x4F506571,
};
#endif

#if defined(VERSION_DE)
unsigned char g_AttacktargetTrailingBytes[4] = { 0x32, 0xEC, 0x15, 0x93 };
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_AI_NAV_ATTACKTARGET_ATTACKTARGET_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_AI_NAV_ATTACKTARGET_ATTACKTARGET_C.H"
#endif
#endif
/* end of guest layout checks */
