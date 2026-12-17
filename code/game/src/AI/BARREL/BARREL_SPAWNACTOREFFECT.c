#include "PORT/STORAGE_VIEW.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/REC.H"
#include "COMMON/AIPROFILE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"

/* 80213ED4_6.CPP */
/* The call sites in Events_SpawnFilteredActorEffect, Ghot_DispatchAttachmentEffects and Events_SpawnActorEffect
 * pass a fourth incoming slot; the callee never reads it. The signature here
 * is the one those callers and this definition agree on across the ROM. */

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern void InstHdr_CopyActorPositionAndModel(void *actor, Triple input, Triple *output,
                          s32 *actorField, s32 unused0, s32 unused1);
extern CQuatern Gobjinst_BuildActorAimQuaternion(CActor_t *actor);
extern s32 Gobjinst_GetModelRenderMode(CActor_t *actor);
extern CQuatern Simpinst_BuildGroundRotation(CActor_t *actor);

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused0) {
    Triple copiedInput;
    CVector3 position;
    CQuatern rotation;
    s32 actorField;
    CActor_t *typedActor;
    s32 mode;
    s32 eventValue;
    s32 value;

    typedActor = 0;
    mode = 1;
    InstHdr_CopyActorPositionAndModel(actor, input, &copiedInput, &actorField, 0, mode);
    eventValue = 0;

    switch (((CActor_t *)actor)->type) {
    case 0:
    case 2:
        position.x = position.y = position.z = 0.0f;
        rotation.x = rotation.y = rotation.z = 0.0f;
        rotation.w = k_barrelEffectQuaternionValues[1];
        break;

    case 1:
        typedActor = actor;
        position = typedActor->position;
        rotation = Gobjinst_BuildActorAimQuaternion(typedActor);
        eventValue = typedActor->eventValue;
        if (Gobjinst_GetModelRenderMode(typedActor) == 5) {
            mode = 3;
        }
        break;

    case 3:
        position = ((CActor_t *)actor)->position;
        rotation = Simpinst_BuildGroundRotation(actor);
        break;
    }

    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, (struct EffectActor *)actor, 0, eventValue, kind,
                  position, rotation, *(CVector3 *)&copiedInput, 0, -1, mode);

    if ((((CActor_t *)actor)->type == 1) && (typedActor->objectId == 1036)) {
        value = typedActor->eventCount - 1;
        if (value < 0) {
            value = 0;
        }
        typedActor->eventCount = value;
    }
}

/* 80213ED4_7.CPP */
#if __SIZEOF_POINTER__ > 4
void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield) {
    u32 radiusBits;
    __builtin_memcpy(&radiusBits, &radius, sizeof(radiusBits));
    (((struct DamagePacketWords *) ((s8 *) packet))->source) = GUEST_WORD(s32, damageSource);
    (((struct DamagePacketWords *) ((s8 *) packet))->damage) = damage;
    (((struct DamagePacketWords *) ((s8 *) packet))->radiusBits) = (s32)radiusBits;
    (((struct DamagePacketWords *) ((s8 *) packet))->damageFlags) = damageFlags;
    (((struct DamagePacketWords *) ((s8 *) packet))->shield) = GUEST_WORD(s32, shield);
}
#else
void Barrel_FillDamagePacket(void *packet, s32 damageSource, s32 damage, f32 radius, s32 damageFlags, s32 shield) {
    (((struct DamagePacketWords *) ((s8 *) packet))->source) = damageSource;
    (((struct DamagePacketWords *) ((s8 *) packet))->damage) = damage;
    __builtin_memcpy(&((struct DamagePacketWords *)packet)->radiusBits, &radius, sizeof(radius));
    (((struct DamagePacketWords *) ((s8 *) packet))->damageFlags) = damageFlags;
    (((struct DamagePacketWords *) ((s8 *) packet))->shield) = shield;
}
#endif

/* 80213ED4_8.CPP */
extern void Barrel_StopActorLoopingSound(void *actor, void *soundState);
extern void Actor_ApplySupportingPlatformMotion(SourceBarrelUpdateActorController *, DestBarrelUpdateActorController *);
extern void Actor_UpdateActorStateAnimation(SourceBarrelUpdateActorController *, DestBarrelUpdateActorController *);

void Barrel_UpdateActorController(SourceBarrelUpdateActorController *src, DestBarrelUpdateActorController *dst) {
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET_WORD(dst->aux)!= 0) && (GUEST_GET(dst->aux, CompactOptionsPageView *)->flagWord == -1)) {
#else
#line 92
    if ((dst->aux != 0) && (dst->aux->flagWord == -1)) {
#endif
#line 93
        Barrel_StopActorLoopingSound(src, dst);
    }
    if (dst->timer != 0) {
        dst->timer--;
        g_frameElapsedTime = 0.0f;
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if ((src->active != 0) && (GUEST_GET_WORD(src->kind)!= 0)) {
#else
#line 100
    if ((src->active != 0) && (src->kind != 0)) {
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(src->kind, s32 *) == 2) {
#else
#line 101
        if (*src->kind == 2) {
#endif
#line 102
            dst->old_position = src->position;
            dst->height = src->height;
        }
        dst->position = src->position;
        dst->value += g_frameElapsedTime;
        if (src->flags & 0x10000) {
            Actor_ApplySupportingPlatformMotion(src, dst);
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(dst->callback)!= 0) {
#else
#line 110
        if (dst->callback != 0) {
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
            GUEST_GET_CB(dst->callback, void (*)(SourceBarrelUpdateActorController *, struct DestBarrelUpdateActorController *))(src, dst);
#else
#line 111
            dst->callback(src, dst);
#endif
#line 112
        }
        Actor_UpdateActorStateAnimation(src, dst);
#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(src->kind, s32 *) != 2) {
#else
#line 114
        if (*src->kind != 2) {
#endif
#line 115
            dst->old_position = src->position;
            dst->height = src->height;
        }
    }
}

/* 80213ED4_9.CPP */
extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);
extern f32 Gu_Sqrtf(f32);

void Barrel_ComputeTargetOffset(Player *player, ActorMotionState *motionState, CAIMovementInfo *result) {
    Graphu64_SubtractVectors(&result->first, &player->pos,
                  &motionState->position);
    result->first_normalized = result->first;
    Graphu64_NormalizeVec3(&result->first_normalized.x);
    result->first_length = Gu_Sqrtf(
        result->first.x * result->first.x +
        result->first.y * result->first.y +
        result->first.z * result->first.z);
    result->flat.x = result->first.x;
    result->flat.y = 0.0f;
    result->flat.z = result->first.z;
    result->flat_normalized = result->flat;
    Graphu64_NormalizeVec3(&result->flat_normalized.x);
    result->flat_length = Gu_Sqrtf(
        result->flat.x * result->flat.x +
        result->flat.y * result->flat.y +
        result->flat.z * result->flat.z);
    result->height = player->heading -
                     motionState->height;
}
