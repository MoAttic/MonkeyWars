#include <math.h>
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/REC.H"
#include "COMMON/AIPROFILE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "AI/BARREL/BARREL_SPAWNACTOREFFECT.H"

/* 80213ED4_6.CPP */
/* The call sites in Events_SpawnFilteredActorEffect, Ghot_DispatchAttachmentEffects and Events_SpawnActorEffect
 * pass a fourth incoming slot; the callee never reads it. The signature here
 * is the one those callers and this definition agree on across the ROM. */


extern void InstHdr_CopyActorPositionAndModel(void *actor, Triple input, Triple *output,
                          void **actorField, s32 unused0, s32 unused1);
extern CQuatern Gobjinst_BuildActorAimQuaternion(LevelActor *actor);
extern s32 Gobjinst_GetModelRenderMode(LevelActor *actor);
extern CQuatern Simpinst_BuildGroundRotation(LevelActor *actor);

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused0) {
    (void)unused0;
    Triple copiedInput;
    CVector3 position;
    CQuatern rotation;
    void *actorField;
    LevelActor *typedActor;
    s32 mode;
    s32 value;

    typedActor = 0;
    mode = 1;
    InstHdr_CopyActorPositionAndModel(actor, input, &copiedInput, &actorField, 0, mode);

    switch (((LevelActor *)actor)->kind) {
    case 0:
    case 2:
    default:
        /* An actor of any other kind has no aim: the effect starts at the origin with no rotation. */
        position.x = position.y = position.z = 0.0f;
        rotation.x = rotation.y = rotation.z = 0.0f;
        rotation.w = k_barrelEffectQuaternionValues[1];
        break;

    case 1:
        typedActor = actor;
        position = typedActor->position1;
        rotation = Gobjinst_BuildActorAimQuaternion(typedActor);
        if (Gobjinst_GetModelRenderMode(typedActor) == 5) {
            mode = 3;
        }
        break;

    case 3:
        position = ((LevelActor *)actor)->position1;
        rotation = Simpinst_BuildGroundRotation(actor);
        break;
    }

    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, (LevelActor *)actor, (LevelActor *)actor, 0, NULL, kind,
                  position, rotation, *(CVector3 *)&copiedInput, 0, -1, mode);

    if ((typedActor != 0) && (typedActor->type == 1036)) {
        value = typedActor->behavior.actionDuration - 1;
        if (value < 0) {
            value = 0;
        }
        typedActor->behavior.actionDuration = value;
    }
}

/* 80213ED4_7.CPP */
void Barrel_FillDamagePacket(CDamageInfo *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield) {
    packet->target = damageSource;
    packet->m_Hits = damage;
    packet->m_Radius = radius;
    packet->flags = damageFlags;
    packet->m_pNode = shield;
}

/* 80213ED4_8.CPP */
extern void Actor_ApplySupportingPlatformMotion(LevelActor *, void *, f32);
extern f32 Actor_UpdateActorStateAnimation(LevelActor *, Dest *, f32);

/** Runs one actor's state and returns the step its animation takes: none while the actor waits, and else the frame step at
 * the pace of the state. The wait counts thirtieths of a second of the same step. */
f32 Barrel_UpdateActorController(LevelActor *src, Dest *dst, f32 frameStep) {
    if (dst->pending != 0) {
        if (Game_TimerStep(&dst->pendingSeconds, Game_StepSeconds(frameStep), 1.0f / 30.0f)) {
            dst->pending--;
        }
        return 0.0f;
    }
    if ((src->behavior.table != 0) && (src->definition != 0)) {
        if (*((s32 *)(src->definition)) == 2) {
            dst->initialPosition = src->position0;
            dst->initialHeight = src->yaw;
        }
        dst->previousPosition = src->position0;
        dst->stateTimer += frameStep;
        if (((u32)src->flags & 0x10000U) != 0U) {
            Actor_ApplySupportingPlatformMotion(src, dst, frameStep);
        }
        if (dst->enter != 0) {
            dst->enter(src, dst);
        }
        frameStep = Actor_UpdateActorStateAnimation(src, dst, frameStep);
        if (*((s32 *)(src->definition)) != 2) {
            dst->initialPosition = src->position0;
            dst->initialHeight = src->yaw;
        }
    }
    return frameStep;
}

/* 80213ED4_9.CPP */
extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);

void Barrel_ComputeTargetOffset(SharedPlayer *player, Dest *motionState, CAIMovementInfo *result) {
    Graphu64_SubtractVectors(&result->first, &player->actor.position0,
                  &motionState->initialPosition);
    result->first_normalized = result->first;
    Graphu64_NormalizeVec3(&result->first_normalized.x);
    result->first_length = sqrtf(
        result->first.x * result->first.x +
        result->first.y * result->first.y +
        result->first.z * result->first.z);
    result->flat.x = result->first.x;
    result->flat.y = 0.0f;
    result->flat.z = result->first.z;
    result->flat_normalized = result->flat;
    Graphu64_NormalizeVec3(&result->flat_normalized.x);
    result->flat_length = sqrtf(
        result->flat.x * result->flat.x +
        result->flat.y * result->flat.y +
        result->flat.z * result->flat.z);
    result->height = player->actor.yaw -
                     motionState->initialHeight;
}
