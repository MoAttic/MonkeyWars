#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/REC.H"
#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"

#include "stddef.h"
#include "TYPES.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/LEVEL_ACTOR.H"

extern SharedPlayer *Playerai_GetPlayerByIndex(void *pool, u32 playerIndex);
f32 Graphu64_GetPointDistance(void *firstPoint, void *secondPoint);
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index);

s32 Nav_CollectEnemyTargets(AiController *self) {
    SharedPlayer *player = self->player;
    int i;
    for (i = 0; i < 10; ++i) {
        self->candidates[i] = NULL;
        self->candidateAccepted[i] = 0;
        self->candidateDistances[i] = -1;
    }
    int count = 0;
    for (i = 0; i < 8; ++i) {
        SharedPlayer *other = Playerai_GetPlayerByIndex(g_gameSession.menu, i);
        if (!other || other == player || (other->health >> 8) <= 0) continue;
        if (g_gameSettings.counters.teams &&
            ((struct Record *)other->record)->team == ((struct Record *)player->record)->team) continue;
        self->candidates[count] = other;
        self->candidateDistances[count] = Graphu64_GetPointDistance(&player->actor.position0, &other->actor.position0);
        self->candidateAccepted[count] = Nav_EvaluateAttackTarget(self, count);
        ++count;
    }
    self->candidateCount = count;
    return 1;
}

extern CNavData g_navigationGraph;
extern f32 Scaled_GetScaledAttackRange(AiController *controller);
extern f32 Scaled_GetScaledAggression(AiController *controller);
extern f32 Barrel_GetSignedAngleToPoint(SharedPlayer *actor, CVector3 point);
extern s32 Route_GetRouteRelation(void *table, s32 from, s32 to);

/* Scores one attack candidate of a computer player. Its weighted distance (candidateDistances) is compared
   with a near, middle or far cutoff picked by the angle off the heading (cutoffs scale with the difficulty
   attack range); an accepted candidate is weighted by the bonus and human-target factors and kept when a
   route links the two. A candidate that hit this player in the last 50 frames is accepted again, its
   distance weighted by the angle band and the aggression. */
s32 Nav_EvaluateAttackTarget(AiController *brain, s32 index) {
    SharedPlayer *target = ((LevelActor *)brain->candidates[index])->behavior.animation;
#line 90
    s32 accept = 0;
    s32 nearLimit, middleLimit, farLimit;
    s32 range;
    f32 speed, angle, scale;

    if (target->fxFlags & 0x20) return 0;
    speed = Scaled_GetScaledAttackRange(brain);
    nearLimit = speed * 1536.0f;
    middleLimit = speed * 921.6f;
    farLimit = speed * 512.0f;
    angle = RW_ABS(Barrel_GetSignedAngleToPoint(((SharedPlayer *)(brain->player)), target->actor.position0));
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
    if (g_gameSettings.counters.enabled && ((struct AiProfile *)(((SharedPlayer *)brain->player)->record))->enabled && ((struct AiProfile *)(((SharedPlayer *)brain->player)->record))->character == 12) accept = 1;
#line 118
    if (accept) {
        if (g_gameSettings.counters.m_bFragTagOn && ((struct AiProfile *)(target->record))->bonus)
#line 120
            brain->candidateDistances[index] = brain->candidateDistances[index] * 0.8f;
        if (target->computerControlled == 0)
            brain->candidateDistances[index] = brain->candidateDistances[index] * 0.8f;
        if (Route_GetRouteRelation(&g_navigationGraph, brain->current, ((struct AiController *)(target->aiController))->current)) return 1;
#line 124
    }
    if (((SharedPlayer *)(brain->lastAttacker))!= target || brain->attackedTimer < 451) return 0;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
