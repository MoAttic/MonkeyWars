#include "ENGINE/BITS.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/VALUE_BITS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "stddef.h"
#include "TYPES.H"
#include "particle/PARTICLE_RELEASEOWNERLISTONEEFFECTS.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/MATH_HELPERS.H"
#include "particle/CAMERA_SCALE.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
extern void Particle_UpdateMatrix(void *);

extern void Particle_FinishActorEffects(void *actor);

extern void Fx_DetachParticleSwooshes(void *effectWorld, void *detachedEntity);


extern void Particle_Release(void *a, void *b);


/* Apply resource indices and dispatch the optional object effect. */


 /* extern */
void *Gdynlight_AllocateWorldLight(void *, s32);

 /* extern */
void Particle_PlayAttachedSound(void *, s32);

 /* extern */
void Fx_AttachActorRibbon(void *, void *, int);

/* Adds acceleration along a direction and clamps the resulting speed to its configured limit. */


void Graphu64_ScaleVector(CVector3 *,CVector3 *,f32);

 void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *);

/* Transform the measured attachment position and direction into the target frame. */

extern void Graphu64_ConvertMatrixToFloat(f32 *out, void *in);


extern void Graphu64_TransformDirection(void *matrix, void *input, void *output);

#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"


extern void Particle_SpawnChildEffect(void *, s32, int, s32);
void Particle_ReleaseAttachments(void *particle);

/** Return the word at offset 0xFC68. */
void *Particle_GetLastSpawnedEffect(struct EffectSystem *effectSystem) {
    return ((void *)(effectSystem->last));
#line 82
}

/* Releases the live effects of two kinds that an owner has in one list of the system. */
static void release_owner_effects(struct EffectSystem *effectSystem, s32 list, const void *ownerAddress, u16 firstKind, u16 secondKind) {
    s32 *referenceCount;
    Shared_Particle *next;
    Shared_Particle *effect;

    for (effect = (Shared_Particle *)effectSystem->lists[list].head; effect != 0; effect = next) {
        const u16 kind = effect->inst.type;
        next = (Shared_Particle *)effect->next;
        const bool wanted = kind == firstKind || kind == secondKind;
        if (!wanted || effect->owner != ownerAddress || ((u32)effect->flags & 0x900U) != 0x100) {
            continue;
        }
        Particle_FinishActorEffects(effect);
        Particle_ReleaseAttachments(effect);
        referenceCount = effect->ownerId;
        if (referenceCount != 0) {
            *referenceCount -= 1;
        }
        effect->flags = (s32)((unsigned int)effect->flags & 0xFDFFFEFFU);
        List_RemoveIntrusive(((void *)(effect->list)), effect);
        effect->list = NULL;
        List_PrependIntrusive(&effectSystem->free, effect);
        if ((u32)effect->flags & 0x01000000U) {
            List_RemoveIntrusive(&effectSystem->groups, effect);
        }
    }
}

void Particle_ReleaseOwnerListOneEffects(struct EffectSystem *effectSystem, void *ownerAddress) {
    release_owner_effects(effectSystem, 1, ownerAddress, 1054, 1007);
}

s32 Particle_CountOwnerListOneEffects(struct EffectSystem *effectSystem, void *ownerAddress) {
    Shared_Particle *record;
    s32 count;
    u16 v;

    record = ((Shared_Particle *)(effectSystem->lists[1].head));
#line 134
    count = 0;
    if (record != 0) {
        do {
            v = record->inst.type;
            const bool burns = (v == 1007) || (v == 1054);
            if (burns && (((void *)(record->owner)) == ownerAddress)) {
#line 139
                count += 1;
            }
            record = ((Shared_Particle *)(record->next));
#line 142
        } while (record != 0);
    }
    return count;
}

void Particle_ReleaseOwnerListTwoEffects(struct EffectSystem *effectSystem, void *ownerAddress) {
    release_owner_effects(effectSystem, 2, ownerAddress, 1044, 1069);
}

void *Particle_GetEffectResource(void *particle) {
    Shared_Particle *actor = particle;
    return actor->owner;
#line 198
}

s32 Particle_BloodPalette(void) {
    return g_gameSettings.bloodMode == BLOOD_GREEN ? TEXTURE_PALETTE_GREEN : TEXTURE_PALETTE_STORED;
}

s32 Particle_TexturePalette(const Shared_Particle *particle) {
    if (((u32)particle->desc->flags & (u32)EFFECT_BLOOD_COLORS) == 0U) {
        return TEXTURE_PALETTE_STORED;
    }
    if (((u32)particle->flags & 2U) != 0U) {
        return TEXTURE_PALETTE_YELLOW;
    }
    return Particle_BloodPalette();
}

void Particle_InitializeObjectLinks(void *particle) {
    Shared_Particle *p = (Shared_Particle *)particle;
    p->inst.definition = &g_particleActorDefinition;
    p->inst.kind = 2;
    p->flags = 0;
    p->initialMotion = 0.0f;
    p->list = NULL;
}

void Particle_ReleaseObjectAndSound(void *object) {
    Particle_Release(&g_world.batchSlotPool, object);
    Particle_StopSound(object);
}

void Particle_InitializeAttachmentsAndSound(Shared_Particle *actor, EffectEntry *parameters) {
    s32 soundId;
    s8 lightType;
    s8 resourceId;
    Particle_Attach((Shared_Particle *)actor, 0, 0);
    resourceId = parameters->ribbonId;
    if (resourceId != -1) {
        Fx_AttachActorRibbon(&g_actorParticleScene, actor, resourceId);
    }
    lightType = parameters->lightId;
    actor->handle = lightType == -1 ? NULL : Gdynlight_AllocateWorldLight(&g_world.resources.dynamicLightPool, lightType);
    soundId = BITS_HAS(actor->flags, 0x200000U) ? 0 : parameters->sound;
    if (soundId != 0) {
        switch(actor->inst.type) {
        case 34: case 95: case 96:
            Particle_PlayAttachedSound(actor,soundId); break;
        default:
            G_SoundAt((uint32_t)soundId, actor->inst.pos, -1); break;
        }
    }
}

void Particle_ReleaseAttachments(void *particle) {
    void *attachmentLightHandle;

    if (((Shared_Particle *)particle)->activeSwooshes != 0) {
        Particle_UpdateMatrix(particle);
        Fx_DetachParticleSwooshes(&g_actorParticleScene, particle);
    }
    attachmentLightHandle = ((Shared_Particle *)particle)->handle;
    if (attachmentLightHandle != 0) {
        Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, (struct CDLight_t *)attachmentLightHandle);
        ((Shared_Particle *)particle)->handle = NULL;
    }
}

void Particle_ApplyDirectionalAcceleration(Shared_Particle *particle) {
 CVector3 delta, direction;
 CVector3 *velocity, *dir;
 f32 accel, length, limit;
 struct ParamsParticleApplyDirectionalAcceleration *params = Effect_PackRef(g_world.batchSlotPool.resource, particle->desc->physicsRef);
 accel=RW_BITS_TO_FLOAT(params->accel);
#line 346
 if(accel != 0.0f) {
 dir=&direction;
 direction=particle->direction;
 Graphu64_ScaleVector(&delta,dir,accel);
 velocity=&particle->inst.velocity;
 Graphu64_AddVec3(velocity,velocity,&delta);
 length=sqrtf(velocity->x*velocity->x+velocity->y*velocity->y+velocity->z*velocity->z);
 limit=RW_BITS_TO_FLOAT(params->limit);
#line 354
 if(accel>0.0f) { if(!(limit<length)) goto done; } else { if(!(length<limit)) goto done; } Graphu64_ScaleVector(velocity,dir,limit); done:;
 }
}

void Particle_FlagKind86ModeTwo(void *particle, s32 mode) {
    if ((((Shared_Particle *)particle)->inst.type == 86) && (mode == 2)) {
        BITS_SET(((Shared_Particle *)particle)->flags, 0x04000000U);
    }
}

void Particle_CaptureSharedTrailState(void *particle) {
    BITS_SET(((Shared_Particle *)particle)->flags, 0x20000U);
    *(CVector3 *)&((Shared_Particle *)particle)->inst.pos = g_currentActorInstance.origin;
    *(CVector3 *)&((Shared_Particle *)particle)->inst.velocity = g_currentActorInstance.direction;
}

/** Return eventId, but treat the sentinel value 0xA as 0. */
s32 Particle_MapEventTenToZero(s32 eventId) {
    if (eventId == 10) {
        return 0;
    }
    return eventId;
}

/* Runs the effect, the child and the sound a particle has in an event slot, at the particle. One with the surface flag
 * takes the slot two further. */
static void run_particle_events(Shared_Particle *particle, s32 slot, intptr_t soundOwner) {
    if (Particle_HasSurfaceFlag(particle) != 0) {
        slot += 2;
    }
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, particle->desc->impactRef);
    const s32 model = events->particles[slot];
    const s32 effectId = events->effects[slot];
    const struct IntPair parameters = events->parameters[slot];
    const s32 soundId = events->sounds[slot];
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1,
                     particle->inst.pos, VALUE_BITS(ContactEffectStyle, parameters));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, particle->space, 1);
    }
    if (soundId != 0xFFFF) {
        G_SoundAt((uint32_t)(s16)soundId, particle->inst.pos, soundOwner);
    }
}

void Particle_DispatchActorContactEvents(void *actor) {
    run_particle_events(actor, 10, -1);
}

void Particle_DispatchSpatialContactEvents(void *particle) {
    run_particle_events(particle, 11, (intptr_t)particle);
}

void Particle_DispatchParticleContactEvents(void *particle) {
    run_particle_events(particle, 10, -1);
}

int Particle_HasSurfaceFlag(void *particle) {
    return (int)(((u32)((Shared_Particle *)particle)->flags >> 2U) & 1U);
}

/* Size scale for a particle seen through a camera: the out-of-line copy of the inline particleCameraScale
 * (particle/CAMERA_SCALE.H), which Particle_BuildMatrix inlines. */
f32 Particle_CameraScale(Shared_Particle *particle, f32 distFromCamera, GameplayCamera *camera) {
    return particleCameraScale(particle, distFromCamera, camera);
}
