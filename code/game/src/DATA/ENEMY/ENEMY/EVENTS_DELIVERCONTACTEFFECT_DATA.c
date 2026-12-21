#include <stdint.h>
#include "include_asm.h"

/* g_EventsDelivercontacteffectWords2_EventsDelivercontacteffectData.CPP */
#if defined(VERSION_US)
#if defined(VERSION_US)
unsigned short D_src_a9295539[68] = {
    0xE300, 0x1001, 0x0000, 0x0000, 0xD7FF, 0x0002, 0x8000, 0x8000, 0xD9F9, 0xFBFF, 0x0000, 0x0000,
    0xD9FF, 0xFFFF, 0x0021, 0x0004, 0xFCFF, 0x97FF, 0xFFFF, 0xFE38, 0xE200, 0x001C, 0xC810, 0x4E50,
    0xDB04, 0x0004, 0x0000, 0x0001, 0xDB04, 0x000C, 0x0000, 0x0001, 0xDB04, 0x0014, 0x0000, 0xFFFF,
    0xDB04, 0x001C, 0x0000, 0xFFFF, 0x0100, 0x4008, 0x8014, 0x08E0, 0x0600, 0x0204, 0x0004, 0x0600,
    0xDB04, 0x0004, 0x0000, 0x0005, 0xDB04, 0x000C, 0x0000, 0x0005, 0xDB04, 0x0014, 0x0000, 0xFFFB,
    0xDB04, 0x001C, 0x0000, 0xFFFB, 0xDF00, 0x0000, 0x0000, 0x0000,
};
#endif
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded us-rev1 data; explicit withholding in other holders. */
unsigned int g_EventsDelivercontacteffectWords2[34] = {
    0xE3001001, 0x00000000, 0xD7FF0002, 0x80008000, 0xD9F9FBFF, 0x00000000, 0xD9FFFFFF, 0x00210004,
    0xFCFF97FF, 0xFFFFFE38, 0xE200001C, 0xC8104E50, 0xDB040004, 0x00000001, 0xDB04000C, 0x00000001,
    0xDB040014, 0x0000FFFF, 0xDB04001C, 0x0000FFFF, 0x01004008, 0x801469A0, 0x06000204, 0x00040600,
    0xDB040004, 0x00000005, 0xDB04000C, 0x00000005, 0xDB040014, 0x0000FFFB, 0xDB04001C, 0x0000FFFB,
    0xDF000000, 0x00000000,
};
#endif

/* g_EventsDelivercontacteffectWords1_EventsDelivercontacteffectData.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800D0F00_unclaimed_D1BA0_unclaimed_D1E68_unclaimed_D1F78 */
unsigned int g_EventsDelivercontacteffectWords1[2] = {
    0x3F169CFB, 0x3F162965,
};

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
extern void Events_IgnoreEvent();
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
#line 71
/* A contact effect table row: the handler address and its delivery flags. */
typedef struct EffectCallbackRow {
    void *handler;
    unsigned int flags;
} EffectCallbackRow;
EffectCallbackRow g_effectCallbackFlags[37] = {
    (void *)Events_PlayClipEvent, 0x00000000, (void *)Events_SpawnActorEffect, 0x00000000, (void *)Events_ApplyDirectDamage, 0x00000004, (void *)Events_ApplyRadialDamage, 0x00000006,
    (void *)Events_ApplyRadialDamageWithKnockback, 0x00000006, (void *)Events_PreserveEventArgument, 0x0000000A, (void *)Events_RunFirstNodeOperation, 0x00000010, (void *)Events_RunSecondNodeOperation, 0x00000010,
    (void *)Events_SpawnActorEffect, 0x00000000, (void *)Events_StartCameraFadeAtPoint, 0x00000000, (void *)Events_ConsumeEventArgument, 0x00000000, (void *)Events_RequestActorPosition, 0x00000000,
    (void *)Events_StartEnabledCameraEmitter, 0x00000000, (void *)Events_StartDisabledCameraEmitter, 0x00000000, (void *)Events_PostGameplayMessage, 0x00000000, (void *)Events_ApplyFlag100RadialDamage, 0x00000006,
    (void *)Events_ApplyFlag100RadialKnockback, 0x00000006, (void *)Events_ApplyFlag200RadialDamage, 0x00000007, (void *)Events_ApplyFlag200RadialKnockback, 0x00000007, (void *)Events_ApplyFlag400RadialDamage, 0x00000006,
    (void *)Events_ApplyFlag400RadialKnockback, 0x00000006, (void *)Events_StartActorEmitter, 0x00000000, (void *)Events_IgnoreEvent, 0x00000000, (void *)Events_PlayTeamClip, 0x00000000,
    (void *)Events_SpawnFilteredActorEffect, 0x00000000, (void *)Events_FireWithinHeightRange, 0x00000007, (void *)Events_SetActorEventBit, 0x00000000, (void *)Events_ClearActorEventBit, 0x00000000,
    (void *)Events_SpawnAttachedEffect, 0x00000000, (void *)Events_PlayTeamEffect, 0x00000000, (void *)Events_StopClipEvent, 0x00000000, (void *)Events_SetActorLoopingSound, 0x00000000,
    (void *)Events_StopActorLoopingSound, 0x00000000, (void *)Events_IncrementNearbyPlayerCounter, 0x00000002, (void *)Events_SpawnPositionedEffect, 0x00000000, (void *)Events_SetActorEffectMode, 0x00000000,
    (void *)Events_DeactivateActor, 0x00000000,
};
#line 83
#endif

/* g_EventsDelivercontacteffectWords3_EventsDelivercontacteffectData.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800D0F00_unclaimed_D1BA0_unclaimed_D1E68_unclaimed_D1F78_unclaimed_D20A8 */
unsigned int g_EventsDelivercontacteffectWords3[2] = {
    0x3EDF9547, 0x3EDE6595,
};
#endif
