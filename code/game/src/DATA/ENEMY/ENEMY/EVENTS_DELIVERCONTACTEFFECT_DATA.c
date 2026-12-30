#include <stdint.h>
#include "include_asm.h"

#if defined(VERSION_US_REV1)
extern void Events_PlayClipEvent();
extern void Events_StopClipEvent();
extern void Events_SpawnActorEffect();
extern void Events_ApplyDirectDamage();
extern void Events_ApplyRadialDamage();
extern void Events_ApplyRadialDamageWithKnockback();
extern void Events_PreserveEventArgument();
extern void Events_RunFirstNodeOperation();
extern void Events_RunSecondNodeOperation();
extern void Events_StartCameraFadeAtPoint();
extern void Events_ConsumeEventArgument();
extern void Events_RequestActorPosition();
extern void Events_StartEnabledCameraEmitter();
extern void Events_StartDisabledCameraEmitter();
extern void Events_PostGameplayMessage();
extern void Events_ApplyFlag100RadialDamage();
extern void Events_ApplyFlag100RadialKnockback();
extern void Events_ApplyFlag200RadialDamage();
extern void Events_ApplyFlag200RadialKnockback();
extern void Events_ApplyFlag400RadialDamage();
extern void Events_ApplyFlag400RadialKnockback();
extern void Events_StartActorEmitter();
extern void Events_PlayTeamClip();
extern void Events_SpawnFilteredActorEffect();
extern void Events_FireWithinHeightRange();
extern void Events_SetActorEventBit();
extern void Events_ClearActorEventBit();
extern void Events_SpawnAttachedEffect();
extern s32 Events_SpawnPositionedEffect();
extern void Events_PlayTeamEffect();
extern void Events_SetActorLoopingSound();
extern void Events_StopActorLoopingSound();
extern void Events_IncrementNearbyPlayerCounter();
extern void Events_SetActorEffectMode();
extern void Events_DeactivateActor();

/* A contact effect table row: the handler address and its delivery flags. */
typedef struct EffectCallbackRow {
    void *handler;
    unsigned int flags;
} EffectCallbackRow;
EffectCallbackRow g_effectCallbackFlags[37] = {
    {(void *)Events_PlayClipEvent, 0x00000000}, {(void *)Events_SpawnActorEffect, 0x00000000}, {(void *)Events_ApplyDirectDamage, 0x00000004}, {(void *)Events_ApplyRadialDamage, 0x00000006},
    {(void *)Events_ApplyRadialDamageWithKnockback, 0x00000006}, {(void *)Events_PreserveEventArgument, 0x0000000A}, {(void *)Events_RunFirstNodeOperation, 0x00000010}, {(void *)Events_RunSecondNodeOperation, 0x00000010},
    {(void *)Events_SpawnActorEffect, 0x00000000}, {(void *)Events_StartCameraFadeAtPoint, 0x00000000}, {(void *)Events_ConsumeEventArgument, 0x00000000}, {(void *)Events_RequestActorPosition, 0x00000000},
    {(void *)Events_StartEnabledCameraEmitter, 0x00000000}, {(void *)Events_StartDisabledCameraEmitter, 0x00000000}, {(void *)Events_PostGameplayMessage, 0x00000000}, {(void *)Events_ApplyFlag100RadialDamage, 0x00000006},
    {(void *)Events_ApplyFlag100RadialKnockback, 0x00000006}, {(void *)Events_ApplyFlag200RadialDamage, 0x00000007}, {(void *)Events_ApplyFlag200RadialKnockback, 0x00000007}, {(void *)Events_ApplyFlag400RadialDamage, 0x00000006},
    {(void *)Events_ApplyFlag400RadialKnockback, 0x00000006}, {(void *)Events_StartActorEmitter, 0x00000000}, {NULL, 0x00000000}, {(void *)Events_PlayTeamClip, 0x00000000},
    {(void *)Events_SpawnFilteredActorEffect, 0x00000000}, {(void *)Events_FireWithinHeightRange, 0x00000007}, {(void *)Events_SetActorEventBit, 0x00000000}, {(void *)Events_ClearActorEventBit, 0x00000000},
    {(void *)Events_SpawnAttachedEffect, 0x00000000}, {(void *)Events_PlayTeamEffect, 0x00000000}, {(void *)Events_StopClipEvent, 0x00000000}, {(void *)Events_SetActorLoopingSound, 0x00000000},
    {(void *)Events_StopActorLoopingSound, 0x00000000}, {(void *)Events_IncrementNearbyPlayerCounter, 0x00000002}, {(void *)Events_SpawnPositionedEffect, 0x00000000}, {(void *)Events_SetActorEffectMode, 0x00000000},
    {(void *)Events_DeactivateActor, 0x00000000},
};
#endif
