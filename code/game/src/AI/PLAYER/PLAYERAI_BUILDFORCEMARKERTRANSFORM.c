#include "COMMON/INTEGERSTATE1250.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECV5.H"
#include "TYPES.H"
#include <math.h>
#include "COMMON/PLAYER_CALLS.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "AI/PLAYER/PLAYERAI_BUILDFORCEMARKERTRANSFORM.H"

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

extern void BuildDirectionMatrix(Matrix *, CVector3 *);

extern void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale);

extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void SwapMatrixUpForward(Matrix *object);

extern void Graphu64_ConvertMatrixToFixed(void *, void *);

extern s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId);

extern s32 Scene_GetIndexedModelResource(void *world, s32 type);

extern void Geometry_QueueDirectModel(s32 model, void *transform, void *lighting, s32 flags, s32 materialOverride);

void *Playerai_FindNearestForceMarker(CPlayerPool *forcePlayerList, void *position) {
    CVector3 markerDelta;
    SharedPlayer *node;
    void *bestNode;
    /* Double: the square of a finite float overflows a float. */
    double bestDist;
    double distSq;

    node = (SharedPlayer *)(forcePlayerList->m_ActiveList.head);
#line 39
    bestDist = 0.0;
    bestNode = 0;
    if (node != 0) {
        do {
            if (node->controlKind != 0 &&
                node->zoom != 0.0f) {
                Graphu64_SubtractVectors(&markerDelta, position, &node->aimPosition);
                distSq = (double)markerDelta.x * (double)markerDelta.x + (double)markerDelta.y * (double)markerDelta.y +
                         (double)markerDelta.z * (double)markerDelta.z;
                const bool nearer = bestNode == 0 || distSq < bestDist;
                if (!isnan(distSq) && nearer) {
                    bestNode = node;
                    bestDist = distSq;
                }
            }
            node = ((SharedPlayer *)(node->next));
#line 53
        } while (node != 0);
    }
    return bestNode;
}

void Playerai_BuildForceMarkerTransform(char *actorView, s32 unused1, CVector3 *direction) {
    (void)unused1;
    SharedPlayer *actor = (SharedPlayer *)(void *)actorView;
    Matrix matrix;
    CVector3 offset;

    BuildDirectionMatrix(&matrix, direction);
    Graphu64_ScaleVector(&offset, direction, 5.12f);
    Graphu64_AddVec3(&offset, &offset, &actor->aimPosition);
    TranslateMatrix(&matrix, offset.x, offset.y, offset.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, actor->markerTransform);
}

/** Report whether the floating field at offset 0x11FC is positive. */
int Playerai_HasForceMarker(char *object) {
    SharedPlayer *actor = (void *)object;
    return actor->zoom > 0.0f;
}

void Playerai_DrawForceMarker(char *player) {
    SharedPlayer *object = (SharedPlayer *)(void *)player;
    s32 index;

    if (object->zoomMode != 0) {
        index = Scene_FindModelIdIndex(&g_world, 3204);
    } else {
        index = Scene_FindModelIdIndex(&g_world, 3205);
    }
    if (index != -1) {
        Geometry_QueueDirectModel(Scene_GetIndexedModelResource(&g_world, index),
                      ((SharedPlayer *)(void *)player)->markerTransform, &g_defaultParticleLighting, 0, -1);
#line 89
    }
}

void Playerai_ClearDamageTimers(void *player) {
    SharedPlayer *owner = (SharedPlayer *)player;
    for (s32 i = 0; i < 5; i++) {
        owner->damageTimers[i].m_FramesRemaining = 0.0f;
    }
}

void Playerai_ResetDamageTimers(void *player) {
    Playerai_ClearDamageTimers(player);
}

/* Starts a timer in the first of the player's five damage-over-time slots whose remaining time is not
   positive: records the source, target, a zero elapsed value and the tag, sets the duration to rate
   times g_playerDamageTimerDurationScale and the step to target over duration. */
void Playerai_StartDamageTimer(void *obj, float target, float rate, void *source, int tag) {
    SharedPlayer *player = (SharedPlayer *)obj;
    const float frames = rate * g_playerDamageTimerDurationScale;
    /* A duration that is not a number would hold its slot for good, and one of zero divides by zero. */
    if (!isfinite(target) || !isfinite(frames) || !(frames > 0.0f)) {
        return;
    }
    for (int i = 0; i < 5; i++) {
        PlayerDamageTimer *t = &player->damageTimers[i];
        if (t->m_FramesRemaining <= 0.0f) {
            t->m_pDamageSource = source;
            t->m_TotalDamage = target;
            t->m_DamageIssued = 0.0f;
            t->m_bIsInflator = tag;
            t->m_FramesRemaining = frames;
            t->m_DamagePerFrame = target / t->m_FramesRemaining;
            return;
        }
    }
}
