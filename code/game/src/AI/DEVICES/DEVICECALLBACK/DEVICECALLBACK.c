#include "PORT/GAME_AUDIO.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/DEVICES/DEVICECALLBACK/DEVICECALLBACK.H"

struct LitModel;
extern void Geometry_QueueModelInstance(void **, void *, s32, void *, struct LitModel *, s32, uint64_t caster);




extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

void Device_RespondToActivation(LevelActor *actor, struct Dest *responseContext) {
    Rec54E0 *rec;

    rec = &((Hold54E0 *)(actor->definition))->r;
#line 31
    actor->flags = (s32)((unsigned int)actor->flags & 0xFFFEFFFF);
    Link_DispatchActorLinks(actor, 0x40000, actor);
    if (rec->activationMode == 0) {
        actor->flags &= ~0x2000;
        actor->flags &= ~0x100;
    }
    if (g_world.mode == 4) {
        if (rec->soundId != -1) {
            G_SoundAt((uint32_t)rec->soundId, actor->position0, -1);
        }
        if (rec->spawnEffectKind != -1) {
            Triple effectPosition;
            __builtin_memcpy(&effectPosition, &actor->position0, sizeof effectPosition);
            Barrel_SpawnActorEffect(actor, rec->spawnEffectKind, effectPosition, 0);
        }
        Barrel_SpawnFlaggedEffects((struct SharedPlayer *)actor, (s32 *)responseContext, 8, rec->primaryEffectMask, rec->secondaryEffectMask);
    }
}

/** Clear two flags when the controlling byte and nested flag are set. */
void Device_ClearCollisionFlagsOnHit(struct LevelActor *levelActor, struct Dest *hitState) {
    LevelActor *object = levelActor;
    BreakableDefinition *nested = ((void *)(object->definition));
#line 52
    Dest *state = hitState;
    if (state->busy != 0 &&
        (nested->flags & 0x20) != 0) {
        unsigned int flags = (unsigned int)object->flags;
        flags &= (unsigned int)~0x2000;
        flags &= (unsigned int)~0x100;
        object->flags = (s32)flags;
    }
}

/* Draw callback installed by DamageAI_InitializeDispatch; the animation lookup is
 * the same third callback argument consumed by Gobjinst_DrawActorModelWithViewEffects. */
void Device_DrawSpawnedModel(LevelActor *actor, Dest *owner, ActorRenderSettings *settings) {
    actor->behavior.handle = (s32)(1u << ((u32)owner->actionTimer & 31u));
    if (settings->drawModel != 0) {
        Geometry_QueueModelInstance(settings->view, ((void *)(actor->animationMatrices)), 1,
#line 72
                        &actor->lighting[g_lightingBufferIndex], 0, owner->actionDuration,
                        (uint64_t)(uintptr_t)actor);
    }
}

void Device_RequestAndSetActiveState(struct LevelActor *actor,
                                     struct Dest *requestContext,
                                     struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    Actor_RequestActorState(actor, requestContext, 1);
    Rumble_SetActorStateBit(&g_world, actor, 1);
}

void Device_EnableTriggerActor(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}
