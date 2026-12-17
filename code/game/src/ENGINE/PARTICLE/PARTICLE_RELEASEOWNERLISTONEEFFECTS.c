#include "PORT/STORAGE_VIEW.H"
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
#include "FX/PARTICLE_ATTACHMENT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "stddef.h"
#include "TYPES.H"
#include "particle/PARTICLE_RELEASEOWNERLISTONEEFFECTS.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/MATH_HELPERS.H"
#include "particle/CAMERA_SCALE.H"
extern void Particle_UpdateMatrix(void *);

extern void Particle_FinishActorEffects(void *actor);

extern void Fx_DetachParticleSwooshes(void *effectWorld, void *detachedEntity);







extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern void Particle_Release(void *a, void *b);

extern CVector3 g_particleZeroVector;

extern unsigned char g_particlePrimaryContactPosition[];
#define g_particlePrimaryContactPosition STORAGE_VIEW(g_particlePrimaryContactPosition, Params)


/* Apply resource indices and dispatch the optional object effect. */


 /* extern */
void *Gdynlight_AllocateWorldLight(void *, s32);

 /* extern */
void Particle_PlayAttachedSound(void *, s32);

 /* extern */
void Fx_AttachActorRibbon(void *, void *, int);

/* Adds acceleration along a direction and clamps the resulting speed to its configured limit. */

f32 Gu_Sqrtf(f32);

void Graphu64_ScaleVector(CVector3 *,CVector3 *,f32);

 void Graphu64_AddVec3(CVector3 *,CVector3 *,CVector3 *);

/* Transform the measured attachment position and direction into the target frame. */
extern GUEST_PTR_FIELD(void *) g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, ParticleAttachmentState)

extern void Graphu64_ConvertMatrixToFloat(f32 *out, void *in);




extern void Graphu64_TransformDirection(void *matrix, void *input, void *output);

#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"


extern void Particle_SpawnChildEffect(void *, s32, int, s32);

/** Return the word at offset 0xFC68. */
void *Particle_GetLastSpawnedEffect(struct EffectSystem *effectSystem) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(effectSystem->last, void *);
#else
#line 81
    return (void *)effectSystem->last;
#endif
#line 82
}

void Particle_ReleaseOwnerListOneEffects(struct EffectSystem *effectSystem, s32 ownerAddress) {
    s32 *referenceCount;
    s32 light;
    s32 flags;
    u16 kind;
    ParticleEffect *next;
    ParticleEffect *effect;

#if __SIZEOF_POINTER__ > 4
    effect = GUEST_GET(effectSystem->lists[1].head, ParticleEffect *);
#else
#line 92
    effect = effectSystem->lists[1].head;
#endif
#line 93
    if (effect != 0) {
        do {
            kind = effect->kind;
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(effect->next, ParticleEffect *);
#else
#line 96
            next = effect->next;
#endif
#line 97
            if ((kind == 1054) || (kind == 1007)) {
                flags = effect->flags;
#if __SIZEOF_POINTER__ > 4
                if ((flags & 0x100) && (GUEST_GET(effect->owner, void *)== GUEST_PTR(ownerAddress, void *)) && !(flags & 0x800)) {
#else
#line 99
                if ((flags & 0x100) && (effect->owner == (void *)ownerAddress) && !(flags & 0x800)) {
#endif
#line 100
                    Particle_FinishActorEffects(effect);
                    if (effect->releaseRequested != 0) {
                        Particle_UpdateMatrix(effect);
                        Fx_DetachParticleSwooshes(&g_actorParticleScene, effect);
                    }
                    light = effect->lightHandle;
                    if (light != 0) {
#if __SIZEOF_POINTER__ > 4
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(light, struct RangeNode *));
#else
#line 107
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(light, void *));
#endif
#line 108
                        effect->lightHandle = 0;
                    }
#if __SIZEOF_POINTER__ > 4
                    referenceCount = GUEST_GET(effect->refCount, s32 *);
#else
#line 110
                    referenceCount = effect->refCount;
#endif
#line 111
                    if (referenceCount != 0) {
                        *referenceCount -= 1;
                    }
                    effect->flags = effect->flags & 0xFDFFFEFF;
#if __SIZEOF_POINTER__ > 4
                    List_RemoveIntrusive(GUEST_GET(effect->list, void *), effect);
#else
#line 115
                    List_RemoveIntrusive(effect->list, effect);
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(effect->list, 0);
#else
#line 116
                    effect->list = 0;
#endif
#line 117
                    List_PrependIntrusive(&effectSystem->free, effect);
                    if (effect->flags & 0x01000000) {
                        List_RemoveIntrusive(&effectSystem->groups, effect);
                    }
                }
            }
            effect = next;
        } while (effect != 0);
    }
}

s32 Particle_CountOwnerListOneEffects(struct EffectSystem *effectSystem, void *ownerAddress) {
    ParticleEffect *record;
    s32 count;
    u16 v;

#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(effectSystem->lists[1].head, ParticleEffect *);
#else
#line 133
    record = effectSystem->lists[1].head;
#endif
#line 134
    count = 0;
    if (record != 0) {
        do {
            v = record->kind;
#if __SIZEOF_POINTER__ > 4
            if (((v == 1007) || (v == 1054)) && (GUEST_GET(record->owner, void *) == ownerAddress)) {
#else
#line 138
            if (((v == 1007) || (v == 1054)) && (record->owner == ownerAddress)) {
#endif
#line 139
                count += 1;
            }
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, ParticleEffect *);
#else
#line 141
            record = record->next;
#endif
#line 142
        } while (record != 0);
    }
    return count;
}

void Particle_ReleaseOwnerListTwoEffects(struct EffectSystem *effectSystem, s32 ownerAddress) {
    s32 *referenceCount;
    s32 light;
    s32 flags;
    u16 kind;
    ParticleEffect *next;
    ParticleEffect *effect;

#if __SIZEOF_POINTER__ > 4
    effect = GUEST_GET(effectSystem->lists[2].head, ParticleEffect *);
#else
#line 155
    effect = effectSystem->lists[2].head;
#endif
#line 156
    if (effect != 0) {
        do {
            kind = effect->kind;
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(effect->next, ParticleEffect *);
#else
#line 159
            next = effect->next;
#endif
#line 160
            if (((kind == 1044) || (kind == 1069)) &&
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(effect->owner, void *)== GUEST_PTR(ownerAddress, void *))) {
#else
#line 161
                (effect->owner == (void *)ownerAddress)) {
#endif
#line 162
                flags = effect->flags;
                if (flags & 0x100) {
                  if (!(flags & 0x800)) {
                    Particle_FinishActorEffects(effect);
                    if (effect->releaseRequested != 0) {
                        Particle_UpdateMatrix(effect);
                        Fx_DetachParticleSwooshes(&g_actorParticleScene, effect);
                    }
                    light = effect->lightHandle;
                    if (light != 0) {
#if __SIZEOF_POINTER__ > 4
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(light, struct RangeNode *));
#else
#line 172
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(light, void *));
#endif
#line 173
                        effect->lightHandle = 0;
                    }
#if __SIZEOF_POINTER__ > 4
                    referenceCount = GUEST_GET(effect->refCount, s32 *);
#else
#line 175
                    referenceCount = effect->refCount;
#endif
#line 176
                    if (referenceCount != 0) {
                        *referenceCount -= 1;
                    }
                    effect->flags =
                        effect->flags & 0xFDFFFEFF;
#if __SIZEOF_POINTER__ > 4
                    List_RemoveIntrusive(GUEST_GET(effect->list, void *), effect);
#else
#line 181
                    List_RemoveIntrusive(effect->list, effect);
#endif
#line 182
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(effect->list, 0);
#else
#line 182
                    effect->list = 0;
#endif
#line 183
                    List_PrependIntrusive(&effectSystem->free, effect);
                    if (effect->flags & 0x01000000) {
                        List_RemoveIntrusive(&effectSystem->groups, effect);
                    }
                  }
                }
            }
            effect = next;
        } while (effect != 0);
    }
}

int Particle_GetEffectResource(void *particle) {
    ObjParticleInitializeAttachmentsAndSound *actor = particle;
#if __SIZEOF_POINTER__ > 4
    return ((int)GUEST_GET_WORD(actor->effectResource));
#else
#line 197
    return (int)actor->effectResource;
#endif
#line 198
}

s32 Particle_GetRenderLayer(void *particle) {
    ObjParticleInitializeAttachmentsAndSound *object = particle;
    s32 result;

    result = 0;
#if __SIZEOF_POINTER__ > 4
    if ((*GUEST_GET(object->effectFlags, s32 *)) & 0x02000000) {
#else
#line 205
    if ((*object->effectFlags) & 0x02000000) {
#endif
#line 206
        if (object->flags & 2) {
            result = 2;
        } else if (g_gameSettings.bloodMode == 2) {
            result = 1;
        }
    }
    return result;
}

void Particle_InitializeObjectLinks(void *particle) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct ParticleObjectLinkView *) ((s8 *) particle))->actorDefinition), &g_particleActorDefinition);
#else
#line 216
    (((struct ParticleObjectLinkView *) ((s8 *) particle))->actorDefinition) = &g_particleActorDefinition;
#endif
#line 217
    (((struct ParticleObjectLinkView *) ((s8 *) particle))->kind) = 2;
    (((struct ParticleObjectLinkView *) ((s8 *) particle))->flags) = 0;
    (((struct ParticleObjectLinkView *) ((s8 *) particle))->reservedWord1DC) = 0;
    (((struct ParticleObjectLinkView *) ((s8 *) particle))->reservedWord1E4) = 0;
}

void Particle_ReleaseObjectAndSound(void *object) {
    Particle_Release(&g_actorParticleEffectSystem, object);
    Particle_StopSound(object);
}

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);
extern unsigned char g_particleSecondaryContactPosition[];
#define g_particleSecondaryContactPosition STORAGE_VIEW(g_particleSecondaryContactPosition, Triple)
extern s32 SoundElement_PlaySoundAtPosition(s16, CVector3, s32, s32);
void Particle_SpawnAtSharedContactPoint(ObjParticleInitializeAttachmentsAndSound *source, s32 kind) {
    CQuatern q;
    CVector3 pos;

#if __SIZEOF_POINTER__ > 4
    if ((*GUEST_GET(source->effectFlags, s32 *) & 0x10) != 0) {
#else
#line 236
    if ((*source->effectFlags & 0x10) != 0) {
#endif
#line 237
        pos = g_particleZeroVector;
    } else {
        pos = source->rotation;
    }
    q = Graphu64_BuildDirectionQuaternion(&pos);
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)source,
#if __SIZEOF_POINTER__ > 4
                  GUEST_GET(source->effectResource, struct EffectActor *),
#else
#line 243
                  (struct EffectActor *)source->effectResource,
#endif
#line 244
#if __SIZEOF_POINTER__ > 4
                  GUEST_PTR(source->effectIndex, s32 *),
#else
#line 244
                  (s32 *)source->effectIndex,
#endif
#line 245
                  source->effectCount, kind,
                  pos, q, *(CVector3 *)&g_particlePrimaryContactPosition.v, 0, g_particlePrimaryContactPosition.w,
                  (source->flags & 0x200006) | 1);
}

void Particle_SpawnWithModeMinusThree(ObjParticleInitializeAttachmentsAndSound *source, s32 kind) {
    CQuatern rotation;
    CVector3 position;

#if __SIZEOF_POINTER__ > 4
    if ((*GUEST_GET(source->effectFlags, s32 *) & 0x10) != 0) {
#else
#line 254
    if ((*source->effectFlags & 0x10) != 0) {
#endif
#line 255
        position = g_particleZeroVector;
    } else {
        position = source->rotation;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&position);
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)source,
#if __SIZEOF_POINTER__ > 4
                  GUEST_GET(source->effectResource, struct EffectActor *),
#else
#line 261
                  (struct EffectActor *)source->effectResource,
#endif
#line 262
#if __SIZEOF_POINTER__ > 4
                  GUEST_PTR(source->effectIndex, s32 *),
#else
#line 262
                  (s32 *)source->effectIndex,
#endif
#line 263
                  source->effectCount, kind,
                  position, rotation, *(CVector3 *)&g_particleSecondaryContactPosition, 0, -3,
                  (source->flags & 0x200006) | 1);
}

void Particle_SpawnWithModeMinusTwo(ObjParticleInitializeAttachmentsAndSound *source, s32 kind) {
    CQuatern rotation;
    CVector3 position;

#if __SIZEOF_POINTER__ > 4
    if ((*GUEST_GET(source->effectFlags, s32 *) & 0x10) != 0) {
#else
#line 272
    if ((*source->effectFlags & 0x10) != 0) {
#endif
#line 273
        position = g_particleZeroVector;
    } else {
        position = source->rotation;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&position);
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)source,
#if __SIZEOF_POINTER__ > 4
                  GUEST_GET(source->effectResource, struct EffectActor *),
#else
#line 279
                  (struct EffectActor *)source->effectResource,
#endif
#line 280
#if __SIZEOF_POINTER__ > 4
                  GUEST_PTR(source->effectIndex, s32 *),
#else
#line 280
                  (s32 *)source->effectIndex,
#endif
#line 281
                  source->effectCount, kind,
                  position, rotation, *(CVector3 *)&g_particleSecondaryContactPosition, 0, -2,
                  (source->flags & 0x200006) | 1);
}

void Particle_SpawnWithModeMinusFive(ObjParticleInitializeAttachmentsAndSound *source, s32 kind) {
    CQuatern rotation;
    CVector3 position;

#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(source->effectFlags, s32 *) & 0x10) {
#else
#line 290
    if (*source->effectFlags & 0x10) {
#endif
#line 291
        position = g_particleZeroVector;
    } else {
        position = source->rotation;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&position);
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)source,
#if __SIZEOF_POINTER__ > 4
                  GUEST_GET(source->effectResource, struct EffectActor *),
#else
#line 297
                  (struct EffectActor *)source->effectResource,
#endif
#line 298
#if __SIZEOF_POINTER__ > 4
                  GUEST_PTR(source->effectIndex, s32 *),
#else
#line 298
                  (s32 *)source->effectIndex,
#endif
#line 299
                  source->effectCount, kind,
                  position, rotation, *(CVector3 *)&g_particleTertiaryContactPosition, 0, -5,
                  (source->flags & 0x200006) | 1);
}

void Particle_InitializeAttachmentsAndSound(ObjParticleInitializeAttachmentsAndSound *actor, ParamsParticleInitializeAttachmentsAndSound *parameters) {
    s32 soundId;
    s8 lightType;
    s8 resourceId;
    u16 unusedValue;
    Particle_Attach((Shared_Particle *)actor, 0, 0);
    resourceId = parameters->resourceId;
    if (resourceId != -1) {
        Fx_AttachActorRibbon(&g_actorParticleScene, actor, resourceId);
    }
    lightType = parameters->attachmentIndex;
    actor->soundHandle = lightType == -1 ? 0 : GUEST_WORD(s32, Gdynlight_AllocateWorldLight(&g_dynamicLightPool, lightType));
    if (!(actor->flags & 0x200000) && (soundId = parameters->soundId, (soundId != 0))) {
        switch(actor->modelId) {
        case 34: case 95: case 96:
            Particle_PlayAttachedSound(actor,soundId); break;
        default:
            SoundElement_PlaySoundAtPosition(soundId, *(CVector3 *)&actor->positionX, 0, -1); break;
        }
    }
}

void Particle_ReleaseAttachments(void *particle) {
    s32 attachmentLightHandle;

    if (((ObjParticleInitializeAttachmentsAndSound *)particle)->active1D9 != 0) {
        Particle_UpdateMatrix(particle);
        Fx_DetachParticleSwooshes(&g_actorParticleScene, particle);
    }
    attachmentLightHandle = ((ObjParticleInitializeAttachmentsAndSound *)particle)->soundHandle;
    if (attachmentLightHandle != 0) {
#if __SIZEOF_POINTER__ > 4
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(attachmentLightHandle, struct RangeNode *));
#else
#line 335
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(attachmentLightHandle, void *));
#endif
#line 336
        ((ObjParticleInitializeAttachmentsAndSound *)particle)->soundHandle = 0;
    }
}

void Particle_ApplyDirectionalAcceleration(DirectionalAccelerationParticle *particle) {
 CVector3 delta, direction;
 CVector3 *velocity, *dir;
 int condition;
 f32 accel, length, limit;
#if __SIZEOF_POINTER__ > 4
 accel=RW_BITS_TO_FLOAT(GUEST_GET(GUEST_GET(particle->link, struct LinkParticleApplyDirectionalAcceleration *)->params, struct ParamsParticleApplyDirectionalAcceleration *)->accel);
#else
#line 345
 accel=RW_BITS_TO_FLOAT(particle->link->params->accel);
#endif
#line 346
 if(accel != 0.0f) {
 dir=&direction;
 direction=particle->direction;
 Graphu64_ScaleVector(&delta,dir,accel);
 velocity=&particle->velocity;
 Graphu64_AddVec3(velocity,velocity,&delta);
 length=Gu_Sqrtf(particle->velocity.x*particle->velocity.x+particle->velocity.y*particle->velocity.y+particle->velocity.z*particle->velocity.z);
#if __SIZEOF_POINTER__ > 4
 limit=RW_BITS_TO_FLOAT(GUEST_GET(GUEST_GET(particle->link, struct LinkParticleApplyDirectionalAcceleration *)->params, struct ParamsParticleApplyDirectionalAcceleration *)->limit);
#else
#line 353
 limit=RW_BITS_TO_FLOAT(particle->link->params->limit);
#endif
#line 354
 if(accel>0.0f) { if(!(limit<length)) goto done; } else { if(!(length<limit)) goto done; } Graphu64_ScaleVector(velocity,dir,limit); done:;
 }
}

void Particle_FlagKind86ModeTwo(void *particle, s32 mode) {
    if (((((struct ParticleKindFlagsView *) ((s8 *) particle))->modelId) == 86) && (mode == 2)) {
        (((struct ParticleKindFlagsView *) ((s8 *) particle))->flags) = (s32) ((((struct ParticleKindFlagsView *) ((s8 *) particle))->flags) | 0x04000000);
    }
}

void Particle_CaptureSharedTrailState(void *particle) {
    ((ObjParticleInitializeAttachmentsAndSound *)particle)->flags |= 0x20000;
    ((TrailActor *)particle)->origin = g_particleContactState.first;
    ((TrailActor *)particle)->position = g_particleContactState.second;
}

void Particle_AttachToCurrentTarget(void *particle, f32 *attachmentMatrix, s32 attachmentMode) {
    f32 source[16];
    f32 matrix[16];
    CVector3 direction;
    void *actor;
    s32 mode;
    Shared_ParticleTarget *current;
    f32 *matrix_ptr;
    SceneState *scene;
    CVector3 *direction_ptr;

    actor = particle;
    mode = attachmentMode;
#if __SIZEOF_POINTER__ > 4
    current = GUEST_GET(g_currentActorInstance.current, Shared_ParticleTarget *);
#else
#line 383
    current = g_currentActorInstance.current;
#endif
#line 384
    if (attachmentMatrix != 0) {
        Graphu64_InvertAffineMatrix(matrix, attachmentMatrix);
    } else {
        Graphu64_ConvertMatrixToFloat(source,
#if __SIZEOF_POINTER__ > 4
            &GUEST_GET(current->drawMatrices, PackedMatrixWords *)[g_currentActorInstance.frame]);
#else
#line 388
            &current->drawMatrices[g_currentActorInstance.frame]);
#endif
#line 389
        Graphu64_InvertAffineMatrix(matrix, source);
    }
    matrix_ptr = matrix;
    scene = &g_particleContactState;
    Graphu64_TransformPoint(matrix_ptr, scene, &((Shared_Particle *)actor)->attachmentPosition);
    direction_ptr = &direction;
    direction = scene->direction;
    Graphu64_NormalizeVec3((f32 *)direction_ptr);
    Graphu64_TransformDirection(matrix_ptr, direction_ptr, &((Shared_Particle *)actor)->inst.velocity);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((Shared_Particle *)actor)->target, current);
#else
#line 398
    ((Shared_Particle *)actor)->target = current;
#endif
#line 399
    ((Shared_Particle *)actor)->flags |= 0x10000;
    ((Shared_Particle *)actor)->collisionNode = scene->actor_byte;
    if (((Shared_Particle *)actor)->inst.type == 86 && mode == 2) {
        ((Shared_Particle *)actor)->flags |= 0x04000000;
    }
}

/** Return eventId, but treat the sentinel value 0xA as 0. */
s32 Particle_MapEventTenToZero(s32 eventId) {
    if (eventId == 10) {
        return 0;
    }
    return eventId;
}

void Particle_DispatchActorContactEvents(void *actor) {
    struct IntPair pair;
    s32 surfaceIndexBytes;
    struct Shared_ParticleEvents *events;
    s32 surfaceEventIndex;
    s32 effectId;
    s32 model;
    s32 soundId;
    struct Shared_ParticleDesc *particleDescription;
    void *eventParameterAddress;
    void *eventHalfwordAddress;

#if __SIZEOF_POINTER__ > 4
    particleDescription = GUEST_GET(((Shared_Particle *)actor)->desc, struct Shared_ParticleDesc *);
#else
#line 426
    particleDescription = ((Shared_Particle *)actor)->desc;
#endif
#line 427
    if (Particle_HasSurfaceFlag(actor) != 0) {
        surfaceEventIndex = 12;
    } else {
        surfaceEventIndex = 10;
    }
    surfaceIndexBytes = surfaceEventIndex * 2;
#if __SIZEOF_POINTER__ > 4
    events = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *);
#else
#line 433
    events = particleDescription->events;
#endif
#line 434
    eventHalfwordAddress = (char *)events + surfaceIndexBytes;
    model = events->particles[surfaceEventIndex];
    effectId = events->effects[surfaceEventIndex];
    eventParameterAddress = (char *)events + (surfaceEventIndex * 8);
    pair = events->parameters[surfaceEventIndex];
#if __SIZEOF_POINTER__ > 4
    soundId = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *)->sounds[surfaceEventIndex];
#else
#line 439
    soundId = particleDescription->events->sounds[surfaceEventIndex];
#endif
#line 440
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(actor, actor, effectId, -1,
                     ((Shared_Particle *)actor)->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(actor, model, ((Shared_Particle *)actor)->space, 1);
    }
    if (soundId != 0xFFFF) {
        SoundElement_PlaySoundAtPosition((s16)soundId,
                      ((Shared_Particle *)actor)->inst.pos, 0, -1);
    }
}

void Particle_DispatchSpatialContactEvents(void *particle) {
    struct IntPair pair;
    s32 surfaceIndexBytes;
    struct Shared_ParticleEvents *events;
    s32 surfaceEventIndex;
    s32 effectId;
    s32 childParticleType;
    s32 soundId;
    struct Shared_ParticleDesc *particleDescription;
    void *eventParameterAddress;
    void *eventHalfwordAddress;

#if __SIZEOF_POINTER__ > 4
    particleDescription = GUEST_GET(((Shared_Particle *)particle)->desc, struct Shared_ParticleDesc *);
#else
#line 465
    particleDescription = ((Shared_Particle *)particle)->desc;
#endif
#line 466
    if (Particle_HasSurfaceFlag(particle) != 0) {
        surfaceEventIndex = 13;
    } else {
        surfaceEventIndex = 11;
    }
    surfaceIndexBytes = surfaceEventIndex * 2;
#if __SIZEOF_POINTER__ > 4
    events = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *);
#else
#line 472
    events = particleDescription->events;
#endif
#line 473
    eventHalfwordAddress = (char *)events + surfaceIndexBytes;
    childParticleType = events->particles[surfaceEventIndex];
    effectId = events->effects[surfaceEventIndex];
    eventParameterAddress = (char *)events + (surfaceEventIndex * 8);
    pair = events->parameters[surfaceEventIndex];
#if __SIZEOF_POINTER__ > 4
    soundId = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *)->sounds[surfaceEventIndex];
#else
#line 478
    soundId = particleDescription->events->sounds[surfaceEventIndex];
#endif
#line 479
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1,
                     ((Shared_Particle *)particle)->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (childParticleType != 0xFFFF) {
        Particle_SpawnChildEffect(particle, childParticleType, ((Shared_Particle *)particle)->space, 1);
    }
    if (soundId != 0xFFFF) {
        SoundElement_PlaySoundAtPosition((s16)soundId,
                      ((Shared_Particle *)particle)->inst.pos,
#if __SIZEOF_POINTER__ > 4
                      GUEST_WORD(s32, &((Shared_Particle *)particle)->inst.pos), GUEST_WORD(s32, particle));
#else
#line 489
                      (s32)&((Shared_Particle *)particle)->inst.pos, (s32)particle);
#endif
#line 490
    }
}

void Particle_DispatchParticleContactEvents(void *particle) {
    struct IntPair pair;
    s32 surfaceIndexBytes;
    struct Shared_ParticleEvents *events;
    s32 surfaceEventIndex;
    s32 effectId;
    s32 childParticleType;
    s32 soundId;
    struct Shared_ParticleDesc *particleDescription;
    void *eventParameterAddress;
    void *eventHalfwordAddress;

#if __SIZEOF_POINTER__ > 4
    particleDescription = GUEST_GET(((Shared_Particle *)particle)->desc, struct Shared_ParticleDesc *);
#else
#line 505
    particleDescription = ((Shared_Particle *)particle)->desc;
#endif
#line 506
    if (Particle_HasSurfaceFlag(particle) != 0) {
        surfaceEventIndex = 12;
    } else {
        surfaceEventIndex = 10;
    }
    surfaceIndexBytes = surfaceEventIndex * 2;
#if __SIZEOF_POINTER__ > 4
    events = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *);
#else
#line 512
    events = particleDescription->events;
#endif
#line 513
    eventHalfwordAddress = (char *)events + surfaceIndexBytes;
    childParticleType = events->particles[surfaceEventIndex];
    effectId = events->effects[surfaceEventIndex];
    eventParameterAddress = (char *)events + (surfaceEventIndex * 8);
    pair = events->parameters[surfaceEventIndex];
#if __SIZEOF_POINTER__ > 4
    soundId = GUEST_GET(particleDescription->events, struct Shared_ParticleEvents *)->sounds[surfaceEventIndex];
#else
#line 518
    soundId = particleDescription->events->sounds[surfaceEventIndex];
#endif
#line 519
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1,
                     ((Shared_Particle *)particle)->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (childParticleType != 0xFFFF) {
        Particle_SpawnChildEffect(particle, childParticleType, ((Shared_Particle *)particle)->space, 1);
    }
    if (soundId != 0xFFFF) {
        SoundElement_PlaySoundAtPosition((s16)soundId,
                      ((Shared_Particle *)particle)->inst.pos, 0, -1);
    }
}

int Particle_HasSurfaceFlag(void *particle) {
    char pad[0x10];
    return ((u32)((Shared_Particle *)particle)->flags >> 2) & 1;
}

int Particle_ReturnZero(void) {
    char pad[0x10];
    return 0;
}

/* Size scale for a particle seen through a camera: the out-of-line copy of the inline particleCameraScale
 * (particle/CAMERA_SCALE.H), which Particle_BuildMatrix inlines. */
f32 Particle_CameraScale(Shared_Particle *particle, f32 distFromCamera, GameplayCamera *camera) {
    return particleCameraScale(particle, distFromCamera, camera);
}
