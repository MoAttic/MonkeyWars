#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "RENDER/RANGENODE.H"
#include "TYPES.H"
#include "ENGINE/EVENTS/EVENTS_INCREMENTNEARBYPLAYERCOUNTER.H"

/* Calls Barrel_SetLoopingSound_EventsIncrementnearbyplayercounter on an object, its block at offset 0x170 and a stack argument when the pause word is clear, the object exists and its first byte is one. Adapted from Events_StopActorLoopingSound with the pause-word test, the callee and the extra stack argument changed, and the call wrapped in do-while(0) so the stack argument loads at entry. */


extern void Barrel_SetLoopingSound(u8 *, u8 *, s32);

void Events_SetActorLoopingSound(void *unused, void *objectArg, s32 third, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    (void)unused;
    (void)third;
    (void)unusedPosition;
    u8 * object = objectArg;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    if (g_gameSession.simFrozen == 0 && object != 0 && object[0] == 1) {
        do {
            Barrel_SetLoopingSound(object, (u8 *)&((LevelActor *)(void *)object)->behavior.flags, params.first);
        } while (0);
    }
}

/* Calls Barrel_StopActorLoopingSound on an object and its block at offset 0x170 when the object exists and its
   first byte is one. The fourth argument is a record passed by value whose first word lands in
   its home slot. */


extern void Barrel_StopActorLoopingSound(u8 *, u8 *);

void Events_StopActorLoopingSound(void *unused, u8 *object, s32 third, struct IntPair pair) {
    (void)unused;
    (void)third;
    (void)pair;
    if (object != 0 && object[0] == 1) {
        Barrel_StopActorLoopingSound(object, (u8 *)&((LevelActor *)(void *)object)->behavior.flags);
    }
}

/* Damages the owner of a live actor (kind 1 with either blast bit of 0x300000 set) that is inside
   the blast: the radius is blastRadius scaled by k_nearbyPlayerBlastConstants[1], and when the squared radius still covers
   the squared distance from the owner's position at 8 to player's position at 8, the remaining
   fraction of the squared radius times blastDamage is applied through Playerai_AddCappedEventCounter. */











extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
extern void Playerai_AddCappedEventCounter(void *, s32);

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_IncrementNearbyPlayerCounter payload has the size of the handler payload");
void Events_IncrementNearbyPlayerCounter(void *sourceActorArg, void *playerArg, s32 unusedKind, CVector3 unusedPosition, ContactEffectStyle blastParamsBits) {
    (void)unusedKind;
    (void)unusedPosition;
    LevelActor * sourceActor = sourceActorArg;
    SharedPlayer * player = playerArg;
    struct IntPair blastParams;
    __builtin_memcpy(&blastParams, &blastParamsBits, sizeof blastParams);
    CVector3 delta;
    SharedPlayer *owner;
    f32 range;
    f32 dist;

    if (sourceActor->kind == 1 && ((u32)sourceActor->flags & 0x300000U) != 0U) {
        owner = (SharedPlayer *)sourceActor->behavior.animation;
        if (owner->score != 0) {
            range = (f32)blastParams.first * k_nearbyPlayerBlastConstants[1];
            Graphu64_SubtractVectors(&delta, &owner->actor.position0, &player->actor.position0);
            dist = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            range = range * range;
            /* A blast of no radius covers nothing: its remaining fraction would be 0 / 0. */
            if (!(range > 0.0f) || range < dist) {
                return;
            }
            Playerai_AddCappedEventCounter(owner, (s32)((u32)(s32)(((range - dist) / range) * (f32)blastParams.second) & 0xFFFFU));
        }
    }
}

void Events_SetActorEffectMode(void *actorArg, void *unusedTarget, s32 unusedKind, CVector3 unusedPosition, ContactEffectStyle blastParamsBits) {
    (void)unusedTarget;
    (void)unusedKind;
    (void)unusedPosition;
    LevelActor * actor = actorArg;
    struct IntPair blastParams;
    __builtin_memcpy(&blastParams, &blastParamsBits, sizeof blastParams);
    actor->behavior.pending = (u8)blastParams.first;
}

/* Calls Barrel_StopActorLoopingSound on an object and its block at 0x170, sets bit 0x20 in that block's first word, clears flags 0x10000, 0x2000 and 0x100 at offset 0x100, and calls Animpool_ReleaseSceneEffect when flag 0x80000 remains set. Adapted from Link_DeactivateActorState with the block taken at offset 0x170 of the object, a by-value record added as the fourth argument, and each flag update written as a compound assignment to memory. */


extern void Animpool_ReleaseSceneEffect(void *node);




void Events_DeactivateActor(u8 *object, s32 second, s32 third, struct IntPair pair) {
    (void)second;
    (void)third;
    (void)pair;
    Barrel_StopActorLoopingSound(object, (u8 *)&((LevelActor *)(void *)object)->behavior.flags);
    ((LevelActor *)(void *)object)->behavior.flags = ((u32)((LevelActor *)(void *)object)->behavior.flags | 0x20U);
    ((LevelActor *)(void *)object)->flags = (s32)((u32)((LevelActor *)(void *)object)->flags & ~(0x10000U | 0x2000U | 0x100U));
    if ((u32)((LevelActor *)(void *)object)->flags & 0x80000U) {
        Animpool_ReleaseSceneEffect(object);
    }
}
