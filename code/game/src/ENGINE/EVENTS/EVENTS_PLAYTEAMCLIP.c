#include "PORT/GAME_AUDIO.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "RENDER/RANGENODE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/CONTROLLER_RUMBLE_POOL.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/EFFECT_SPAWN_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/TARGET.H"
#include "ENGINE/EVENTS/EVENTS_PLAYTEAMCLIP.H"
#include "WEAPONS/WEAPON_HOLDER.H"
extern f32 k_eventEmitterAndClipScaleConstants[2];
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
extern void Events_ApplyDamageEvent(void *, void *, s32, CVector3, Shared_DamageParameters, s32, s32, s32);
#line 19


extern void CScene_StartEventClips(void *, void *, s32, CVector3, f32, f32);
#line 22

/* Plays an effect at a position through SoundElement_PlayPositionedSoundWithScale unless g_gameSession.simFrozen is set, selecting the target from the given object's type and team masks and choosing the scale from the global option flags. Adapted from Events_PlayClipEvent with the null object test and case 2 removed, a team test for case 0, a mask test for case 1, and the scale constants changed. */


/* Effect callback that fires only near an object's height: when the event's height lies within k_eventUpperHeightRange below or k_eventLowerHeightRange above the object's y at 0xC, it forwards the event to Events_ApplyDamageEvent with mode 1 and flags 0x200. */


static inline void fire(char *sourceActor, void *target, s32 kind, CVector3 position, struct IntPair params)
{
    Events_ApplyDamageEvent((void *)sourceActor, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x200);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag400RadialKnockback payload has the size of the handler payload");
void Events_ApplyFlag400RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 0x400);
}

_Static_assert(sizeof(ParamsEventsStartActorEmitter) == sizeof(ContactEffectStyle), "Events_StartActorEmitter payload has the size of the handler payload");
void Events_StartActorEmitter(void *sourceActorArg, void *targetContextArg, s32 unused2, CVector3 emitterPosition, ContactEffectStyle emitterParamsBits) {
    (void)unused2;
    LevelActor * sourceActor = sourceActorArg;
    LevelActor *targetContext = targetContextArg;
    ParamsEventsStartActorEmitter emitterParams;
    __builtin_memcpy(&emitterParams, &emitterParamsBits, sizeof emitterParams);
    void *resource;

    if ((sourceActor->kind == 1) && ((u32)sourceActor->flags & 0x300000U)) {
        resource = &((SharedPlayer *)(targetContext->behavior.animation))->controller->effectPool;
        emitterPosition.x = 0.0f;
        emitterPosition.y = 0.0f;
        emitterPosition.z = 0.0f;
    } else {
        resource = &g_controllerRumblePool;
    }

    CScene_StartEventClips(&g_world, resource, emitterParams.value, emitterPosition,
                  (f32)emitterParams.angle * k_eventEmitterAngleConstants[1], (f32)emitterParams.scale * k_eventEmitterAndClipScaleConstants[0]);
}

_Static_assert(sizeof(EventCounterParameters) == sizeof(ContactEffectStyle), "Events_PlayTeamClip payload has the size of the handler payload");
void Events_PlayTeamClip(void *sourceActorArg, void *targetActorArg, s32 unusedEventKind, CVector3 soundPosition,
                   ContactEffectStyle clipParamsBits) {
    EventCounterParameters clipParams;
    __builtin_memcpy(&clipParams, &clipParamsBits, sizeof clipParams);
    intptr_t selected;
    f32 scale;
    (void)unusedEventKind;

    scale = k_eventEmitterAndClipScaleConstants[1];
    selected = -1;
    if (g_gameSession.simFrozen != 0 || targetActorArg == 0) {
        return;
    }

    switch (*(const u8 *)targetActorArg) {
    case 0: {
        Shared_Particle *particle = targetActorArg;
        if (sourceActorArg != 0 && *(const u8 *)sourceActorArg == 1) {
            LevelActor *src = sourceActorArg;
            if (src->definition == 0 || (u32)((struct Kind *)(src->definition))->team != (u32)clipParams.team) {
                return;
            }
        }
        selected = (intptr_t)particle->ownerId;
        break;
    }
    case 1: {
        LevelActor *actor = targetActorArg;
        if (actor->definition != 0 && ((struct Kind *)(actor->definition))->value == 1) {
            if ((u32)g_gameSettings.flags & 0x40U) {
                scale = k_teamClipFlagFortyScale;
            } else if ((u32)g_gameSettings.flags & 0x20U) {
                scale = k_teamClipFlagTwentyScale;
            }
        }
        /* A team number past the mask's 32 bits is on no actor. */
        if ((u32)clipParams.team >= 32U || ((u32)actor->behavior.handle & (1U << (u32)clipParams.team)) == 0U) {
            return;
        }
        break;
    }
    default:
        break;
    }

    G_SoundShotGain((uint32_t)clipParams.value, soundPosition, selected, Weapon_Holder(targetActorArg), scale);
}

void Events_SpawnFilteredActorEffect(void *actor, void *filterArg, s32 unusedEventKind, CVector3 position, ContactEffectStyle effectParamsBits) {
    (void)unusedEventKind;
    LevelActor *filter = filterArg;
    struct IntPair effectParams;
    __builtin_memcpy(&effectParams, &effectParamsBits, sizeof effectParams);
    LevelActor *object = actor;
    Triple packedPosition;
    switch (filter->kind) {
    case 0:
        if (object->team != effectParams.second) {
            return;
        }
        break;
    case 1:
        if ((u32)effectParams.second >= 32U || ((u32)filter->behavior.handle & (1U << (u32)effectParams.second)) == 0U) {
            return;
        }
        break;
    default:
        break;
    }
    __builtin_memcpy(&packedPosition, &position, sizeof(packedPosition));
    Barrel_SpawnActorEffect(actor, effectParams.first, packedPosition, 0);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_FireWithinHeightRange payload has the size of the handler payload");
void Events_FireWithinHeightRange(void *sourceActorArg, void *target, s32 kind, CVector3 eventPosition, ContactEffectStyle paramsBits) {
    char * sourceActor = sourceActorArg;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    LevelActor *actor = (LevelActor *)(void *)sourceActor;
    f32 d = actor->position0.y - eventPosition.y;

    if (d < 0.0f ? -d <= k_eventLowerHeightRange : d <= k_eventUpperHeightRange) {
        fire(sourceActor, target, kind, eventPosition, params);
    }
}

void Events_SetActorEventBit(void *sourceActor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    (void)unused1;
    (void)unused2;
    (void)unusedPosition;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    u8 actorKind = *(u8 *)sourceActor;
    if (actorKind == 1 && (u32)params.first < 32U) {
        ((LevelActor *)(sourceActor))->renderFlags = (s32)((u32)((LevelActor *)(sourceActor))->renderFlags | (1U << (u32)params.first));
    }
}

void Events_ClearActorEventBit(void *actor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    (void)unused1;
    (void)unused2;
    (void)unusedPosition;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    u8 actorKind = *(u8 *)actor;
    if (actorKind == 1 && (u32)params.first < 32U) {
        ((LevelActor *)(actor))->renderFlags = (s32)((u32)((LevelActor *)(actor))->renderFlags & ~(1U << (u32)params.first));
    }
}
