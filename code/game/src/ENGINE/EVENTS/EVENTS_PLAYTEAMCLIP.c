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
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/TARGET.H"
extern f32 k_eventEmitterAndClipScaleConstants[2];
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
extern void Events_ApplyDamageEvent(void *, void *, s32, CVector3, Shared_DamageParameters, s32, s32, s32);
#line 19


extern void CScene_StartEventClips(void *, void *, s32, CVector3, f32, f32);
#line 22

/* Plays an effect at a position through SoundElement_PlayPositionedSoundWithScale unless the global g_simpleObjectPauseState is set, selecting the target from the given object's type and team masks and choosing the scale from the global option flags. Adapted from Events_PlayClipEvent with the null object test and case 2 removed, a team test for case 0, a mask test for case 1, and the scale constants changed. */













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
    ActorEmitterSource * sourceActor = sourceActorArg;
    ContextEventsStartActorEmitter * targetContext = targetContextArg;
    ParamsEventsStartActorEmitter emitterParams;
    __builtin_memcpy(&emitterParams, &emitterParamsBits, sizeof emitterParams);
    void *resource;

    if ((sourceActor->actorKind == 1) && (sourceActor->flags & 0x300000)) {
        resource = &((ControllerProfile *)GUEST_GET(GUEST_GET(targetContext->inner, struct Inner *)->resource, ControllerProfile *))->effectPool;
        emitterPosition.x = 0.0f;
        emitterPosition.y = 0.0f;
        emitterPosition.z = 0.0f;
    } else {
        resource = &g_controllerRumblePool;
    }

    CScene_StartEventClips(&g_world, resource, emitterParams.value, emitterPosition,
                  emitterParams.angle * k_eventEmitterAngleConstants[1], emitterParams.scale * k_eventEmitterAndClipScaleConstants[0]);
}

void Events_IgnoreEvent(int unusedSource, int unusedTarget, int unusedKind, int unusedPosition, ...)
{
  int constantTrue;
  float constantTrueFloat;
  constantTrue = 1;
  constantTrueFloat = (float) constantTrue;
  if (constantTrueFloat)
  {
  }
}

_Static_assert(sizeof(EventCounterParameters) == sizeof(ContactEffectStyle), "Events_PlayTeamClip payload has the size of the handler payload");
void Events_PlayTeamClip(void *sourceActorArg, void *targetActorArg, s32 unusedEventKind, CVector3 soundPosition,
                   ContactEffectStyle clipParamsBits) {
    EventMaskActorView *sourceActor = sourceActorArg;
    EventMaskActorView *targetActor = targetActorArg;
    EventCounterParameters clipParams;
    __builtin_memcpy(&clipParams, &clipParamsBits, sizeof clipParams);
    s32 *global = &g_gameSession.clockPaused;
    s32 selected;
    f32 scale;

    scale = k_eventEmitterAndClipScaleConstants[1];
    selected = -1;
    if (global[0] != 0) {
        return;
    }

    switch (targetActor->type) {
    case 0:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(sourceActor->kind, struct Kind *)->team != clipParams.team) {
#else
#line 97
        if (sourceActor->kind->team != clipParams.team) {
#endif
#line 98
            return;
        }
        selected = targetActor->value;
        break;
    case 1:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(targetActor->kind, struct Kind *)->value == targetActor->type) {
#else
#line 103
        if (targetActor->kind->value == targetActor->type) {
#endif
#line 104
            if (global[-371] & 0x40) {
                scale = k_teamClipFlagFortyScale;
            } else if (global[-371] & 0x20) {
                scale = k_teamClipFlagTwentyScale;
            }
        }
        if ((targetActor->mask & (1 << clipParams.team)) == 0) {
            return;
        }
        break;
    }

    SoundElement_PlayPositionedSoundWithScale(clipParams.value, soundPosition, 0, selected, scale);
}

#if __SIZEOF_POINTER__ > 4
void Events_SpawnFilteredActorEffect(void *actor, void *filterArg, s32 unusedEventKind, CVector3 position, ContactEffectStyle effectParamsBits) {
    Filter * filter = filterArg;
    struct IntPair effectParams;
    __builtin_memcpy(&effectParams, &effectParamsBits, sizeof effectParams);
    EffectSpawnModeView *object = actor;
    Triple packedPosition;
    switch (filter->type) {
    case 0:
        if (object->team != effectParams.second) {
            return;
        }
        break;
    case 1:
        if (!(filter->mask & (filter->type << effectParams.second))) {
            return;
        }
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
    LevelActor *actor = (LevelActor *)sourceActor;
    f32 d = actor->position0.y - eventPosition.y;

    if (d < 0.0f ? -d <= k_eventLowerHeightRange : d <= k_eventUpperHeightRange) {
        fire(sourceActor, target, kind, eventPosition, params);
    }
}

void Events_SetActorEventBit(void *sourceActor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    u8 actorKind = *(u8 *)sourceActor;
    if (actorKind == 1) {
        ((Field_s32_2E0 *)(sourceActor))->value = ((Field_s32_2E0 *)(sourceActor))->value | (actorKind << params.first);
    }
}

void Events_ClearActorEventBit(void *actor, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    u8 actorKind = *(u8 *)actor;
    if (actorKind == 1) {
        ((Field_s32_2E0 *)(actor))->value = ((Field_s32_2E0 *)(actor))->value & ~(actorKind << params.first);
    }
}
#else
void Events_SpawnFilteredActorEffect(void *actor, Filter *filter, s32 unusedEventKind, Triple position, struct IntPair effectParams) {
    EffectSpawnModeView *object = actor;
    switch (filter->type) {
    case 0:
        if (object->team != effectParams.second) {
            return;
        }
        break;
    case 1:
        if (!(filter->mask & (filter->type << effectParams.second))) {
            return;
        }
        break;
    }
    Barrel_SpawnActorEffect(actor, effectParams.first, position, 0);
}

void Events_FireWithinHeightRange(char *sourceActor, s32 target, s32 kind, TripleEventsFireWithinHeightRange eventPosition, struct IntPair params)
{
    LevelActor *actor = (LevelActor *)sourceActor;
    f32 d = actor->position0.y - eventPosition.y;

    if (d < 0.0f ? -d <= k_eventLowerHeightRange : d <= k_eventUpperHeightRange) {
        fire(sourceActor, GUEST_PTR(target, void *), kind, *(CVector3 *)&eventPosition, params);
    }
}

void Events_SetActorEventBit(void *sourceActor, s32 unused1, s32 unused2, s32 eventPositionBase, s32 unused4, s32 unused5, s32 unused6) {
    u8 actorKind = *(u8 *)sourceActor;
    if (actorKind == 1) {
        s32 *p = &eventPositionBase;
        ((Field_s32_2E0 *)(sourceActor))->value = ((Field_s32_2E0 *)(sourceActor))->value | (actorKind << p[3]);
    }
}

void Events_ClearActorEventBit(void *actor, s32 unused1, s32 unused2, s32 eventPositionWord, s32 unused4, s32 unused5, s32 unused6) {
    u8 actorKind = *(u8 *)actor;
    if (actorKind == 1) {
        s32 *p = &eventPositionWord;
        ((Field_s32_2E0 *)(actor))->value = ((Field_s32_2E0 *)(actor))->value & ~(actorKind << p[3]);
    }
}
#endif
