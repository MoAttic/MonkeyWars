#include "PORT/STORAGE_VIEW.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "SYSTEM/DEFS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "particle/PARTICLE_BUILDMATRIX.H"

/* Spawns the effects that template block 2 of the system lists for a kind: for each template in the kind's range it filters by player mask, existing owner effects, anchor distance, mode, team flags and a percent chance, builds a spawn matrix (source matrix, mirror, translation or rotation), then for a random count allocates effects, fills their timing, spread, colour, render and direction fields from the template's packed floats, links them into their group, aims shots at the held target for kinds 0x2D and 0x4F, and plays their sound. Returns the number spawned. */

/* These canonical scalar owners are immutable ROM rodata. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 22
extern GUEST_PTR_FIELD(void *) g_collisionCurrentActor;
#define g_collisionCurrentActor STORAGE_VIEW(g_collisionCurrentActor, EffectTarget *)
#endif
extern GUEST_PTR_FIELD(void *) g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, EffectTarget)

extern CVector3 g_particleZeroVector;

#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)


extern f32 g_particleInitialVelocityScale;

extern void Graphu64_TransformDirection(MatrixF *, CVector3 *, CVector3 *);
extern void Graphu64_IdentityMatrix(MatrixF *);
extern CQuatern Gobjinst_BuildTargetAimOrientation(EffectActor *, CVector3);
extern void BuildDirectionMatrix(MatrixF *, CVector3 *);
extern void Graphu64_ConvertMatrixToFloat(MatrixF *, PackedMatrixWords *);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Particle_Release(EffectSystem *, ParticleEffect *);
#if __SIZEOF_POINTER__ > 4
extern void List_InsertBeforeIntrusive(IntrusiveList *, s32, s32);
#else
extern void List_InsertBeforeIntrusive(IntrusiveList *, int, int);
#endif
extern void Textload_LocateTextureResource(u32 *, s32);
extern void GameObject_ResetActorMotion(ParticleEffect *);
extern f32 Rumble_SamplePackedFloatRange(s32);
#define Rumble_SamplePackedFloatRange(cell) Rumble_SamplePackedFloatRange(VALUE_BITS(s32, cell))

#if defined(VERSION_EU)
#include "COMMON.H"
#else
#endif

extern void Playerai_StartTransitionState(void *, int);
extern void Fx_AttachActorRibbon(void *, ParticleEffect *, s32);
extern void *Gdynlight_AllocateWorldLight(void *, s32);
extern void Particle_PlayAttachedSound(ParticleEffect *, s32);
extern int SoundElement_PlaySoundAtPosition(s16, CVector3, s32, s32);
extern void Gregion_ShiftColorHue(s8, u8, u8, u8, u8 *, u8 *, u8 *);

extern void Gregion_DarkenColor(u8, u8, u8, u8, u8 *, u8 *, u8 *);

static inline s32 effect_spawn_random_count(s32 range) {
    return range != 0 ? Graphu64_NextRandom() % (range + 1) : 0;
}

static inline ParticleEffect *effect_spawn_find_owned(IntrusiveList *list, void *ownerId, EffectEntry *entry) {
    ParticleEffect *effect;

#if __SIZEOF_POINTER__ > 4
    effect = GUEST_GET(list->head, ParticleEffect *);
#else
#line 66
    effect = list->head;
#endif
#line 67
    if (entry != 0) {
#if __SIZEOF_POINTER__ > 4
        for (; effect != 0; effect = GUEST_GET(effect->next, ParticleEffect *)) {
#else
#line 68
        for (; effect != 0; effect = effect->next) {
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(effect->ownerId, void *)== ownerId && GUEST_GET(effect->entry, EffectEntry *)== entry) {
#else
#line 69
            if (effect->ownerId == ownerId && effect->entry == entry) {
#endif
#line 70
                return effect;
            }
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        for (; effect != 0; effect = GUEST_GET(effect->next, ParticleEffect *)) {
#else
#line 74
        for (; effect != 0; effect = effect->next) {
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(effect->ownerId, void *)== ownerId) {
#else
#line 75
            if (effect->ownerId == ownerId) {
#endif
#line 76
                return effect;
            }
        }
    }
    return 0;
}

static inline ParticleEffect *effect_spawn_allocate(EffectSystem *sys, u8 index) {
    ParticleEffect *effect;
    IntrusiveList *list;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(sys->free.head)== 0) {
#else
#line 88
    if (sys->free.head == 0) {
#endif
#line 89
        for (i = 0; i <= index; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD((&sys->lists[i])->tail)!= 0) {
#else
#line 90
            if ((&sys->lists[i])->tail != 0) {
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
                Particle_Release(sys, GUEST_GET((&sys->lists[i])->tail, ParticleEffect *));
#else
#line 91
                Particle_Release(sys, (&sys->lists[i])->tail);
#endif
#line 92
                break;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    effect = GUEST_GET(sys->free.head, ParticleEffect *);
#else
#line 96
    effect = sys->free.head;
#endif
#line 97
    if (effect == 0) {
        return 0;
    }
    List_RemoveIntrusive(&sys->free, effect);
    list = &sys->lists[index];
    List_PrependIntrusive(list, effect);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(effect->list, list);
#else
#line 103
    effect->list = list;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(effect->groupNext, 0);
#else
#line 104
    effect->groupNext = 0;
#endif
#line 105
    effect->reserved1F0 = 0;
    effect->flags = 0x100;
    return effect;
}

static inline void effect_spawn_aim(ParticleEffect *effect, EffectTarget *aimTarget, CVector3 *vel, s32 sourceType) {
    MatrixF targetMtx;
    MatrixF targetInv;
    CVector3 up;
    EffectActor *targetActor;
    s32 targetTeam;

    if (aimTarget->matrixIndex != -1) {
        effect->mode = -4;
#if __SIZEOF_POINTER__ > 4
        targetActor = GUEST_GET(g_currentActorInstance.actor, EffectActor *);
#else
#line 119
        targetActor = g_currentActorInstance.actor;
#endif
#line 120
        targetTeam = aimTarget->victimTeam;
#if __SIZEOF_POINTER__ > 4
        Graphu64_ConvertMatrixToFloat(&targetMtx, &GUEST_GET(targetActor->u60.link.matrixArray, PackedMatrixWords *)[g_currentActorInstance.matrixIndex]);
#else
#line 121
        Graphu64_ConvertMatrixToFloat(&targetMtx, &targetActor->u60.link.matrixArray[g_currentActorInstance.matrixIndex]);
#endif
#line 122
        Graphu64_InvertAffineMatrix(targetInv.m[0], targetMtx.m[0]);
        Graphu64_TransformPoint(&targetInv, &aimTarget->pos, &effect->startPosition);
        up = g_particleZeroVector;
        Graphu64_NormalizeVec3(&up.x);
        Graphu64_TransformDirection(&targetInv, &up, vel);
#if __SIZEOF_POINTER__ > 4
        effect->followedActor = GUEST_WORD(s32, targetActor);
#else
#line 127
        effect->followedActor = (s32) targetActor;
#endif
#line 128
        effect->flags |= 0x10000;
        effect->boundMatrixIndex = g_currentActorInstance.matrixIndex;
        if (effect->kind == 86 && targetTeam == sourceType) {
            effect->flags |= 0x4000000;
        }
    }
}

s32 Particle_SpawnEffectGroup(EffectSystem *sys, EffectActor *source, EffectActor *owner, s32 *refCount, s32 followTarget, s32 kind,
                  CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags) {
    MatrixF mtx;
    CVector3 dir;
    CVector3 dirOut;
    CVector3 offset;
    CVector3 offsetOut;
    CVector3 delta;
    CQuatern quat;
    EffectTarget target;
    CVector3 aimDelta;
    s32 first;
    s32 last;
    u8 h, sv, v;
    u8 r, g, b;
    u8 r0, g0, b0;
    u8 r1, g1, b1;
    s32 count;
    s32 j;
    s32 n;
    s32 mode;
    s32 i;
    EffectActor *anchor;
    void *ownerId;
    s32 extra;
    s32 life;
    s32 layer;
    s32 ok;
    s32 hue;
    u8 sat;
    u8 val;
    s32 spread;
    u32 *bits;
    u8 mask;
    s32 resource;
    EffectBlock *block;
    s32 numEntries;
    EffectEntry *entries;
    EffectEntry *entry;
    ParticleEffect *effect;
    CCollisionInfo2_t *render;
    CVector3 *vel;
    EffectTarget *aimTarget;
    GameplayCamera *camera;
    f32 distSq;
    f32 scale;
    f32 depth;
    s32 sourceType;
    s32 sound;
#if __SIZEOF_POINTER__ > 4
    u32 target_pin;
#endif

    if (g_transientPlayerList.frozen != 0) {
        return 0;
    }
    count = 0;
    resource = sys->resource;
#if __SIZEOF_POINTER__ > 4
    target_pin = guest_pin(&target);
    GUEST_SET_WORD(g_collisionCurrentActor, target_pin);
#else
#line 191
    g_collisionCurrentActor = &target;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(sys->last, 0);
#else
#line 192
    sys->last = 0;
#endif
#line 193
#if __SIZEOF_POINTER__ > 4
    block = SetN64_GetPackSection(GUEST_PTR(resource, void *), 1);
    numEntries = block->count;
    if (Defs_FindSortedGroupRange(block->entries, numEntries, kind, &first, &last) != 0) {
        entries = ((EffectBlock *)SetN64_GetPackSection(GUEST_PTR(resource, void *), 2))->entries;
#else
#line 193
    block = SetN64_GetPackSection(GUEST_PTR(resource, void *), 1);
    numEntries = block->count;
    if (Defs_FindSortedGroupRange(block->entries, numEntries, kind, &first, &last) != 0) {
        entries = ((EffectBlock *)SetN64_GetPackSection(GUEST_PTR(resource, void *), 2))->entries;
#endif
#line 197
        anchor = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(g_transientPlayerList.actorList)!= 0) {
#else
#line 198
        if (g_transientPlayerList.actorList != 0) {
#endif
#line 199
#if __SIZEOF_POINTER__ > 4
            anchor = GUEST_GET(g_transientPlayerList.actorList, EffectActor *);
#else
#line 199
            anchor = g_transientPlayerList.actorList;
#endif
#line 200
        }
        ownerId = 0;
        if (owner != 0) {
            switch (owner->type) {
                case 1:
                case 2:
                    ownerId = owner;
                    break;
                case 0:
#if __SIZEOF_POINTER__ > 4
                    ownerId = GUEST_GET(owner->u60.link.owner, void *);
#else
#line 209
                    ownerId = owner->u60.link.owner;
#endif
#line 210
                    owner = 0;
                    break;
            }
        }
        mask = 1;
        if (g_frontendScreenStatus.settings.local != 0) {
            mask = 2;
        }
        for (i = first; i <= last; i++) {
            entry = &entries[i];
            ok = (entry->playerMask & mask) != 0;
            if ((entry->flags & 0x80) && ownerId != 0) {
#if __SIZEOF_POINTER__ > 4
                if (effect_spawn_find_owned(&sys->lists[GUEST_GET(entry->params, struct EffectParams *)->listIndex], ownerId, entry) != 0) {
#else
#line 222
                if (effect_spawn_find_owned(&sys->lists[entry->params->listIndex], ownerId, entry) != 0) {
#endif
#line 223
                    ok = 0;
                }
            }
            if (anchor != 0) {
                Graphu64_SubtractVectors(&delta, &pos, &anchor->pos);
            } else {
                delta.x = delta.y = delta.z = 0.0f;
            }
            distSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            if (entry->flags & 0x400000) {
                if (262144.0f <= distSq) {
                    ok = 0;
                }
            } else if (entry->flags & 0x200000) {
                if (distSq <= 262144.0f) {
                    ok = 0;
                }
            }
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(entry->params, struct EffectParams *)->attachmentMode) {
#else
#line 241
            switch (entry->params->attachmentMode) {
#endif
#line 242
                case 6:
                    mode = -7;
                    break;
                case 5:
                    mode = -6;
                    break;
                case 0:
                    mode = -4;
                    break;
                case 1:
                    mode = -5;
                    break;
                default:
                    switch (requestedMode) {
                        case -5:
                        case -3:
                        case -2:
                            mode = requestedMode;
                            break;
                        default:
                            mode = -3;
                            break;
                    }
                    break;
                case 3:
                    if (0.0f <= (f32) requestedMode) {
                        mode = requestedMode;
                    } else {
                        ok = 0;
                        mode = 0;
                    }
                    break;
                case 4:
                    if (source->type == 2 && source->effectMode == -8) {
                        requestedMode = -8;
                        g_particleSharedInitialDirection = source->followDirection;
                    }
                    mode = requestedMode;
                    break;
            }
            if (entry->flags & 0x2000000) {
                if (g_gameSettings.bloodMode == 0 || !(spawnFlags & 1)) {
                    ok = 0;
                }
            }
            if (entry->flags & 0x4000000) {
                if (g_gameSettings.bloodMode != 0) {
                    ok = 0;
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(entry->params, struct EffectParams *)->chance != 100) {
#else
#line 292
            if (entry->params->chance != 100) {
#endif
#line 293
#if __SIZEOF_POINTER__ > 4
                if (Graphu64_NextRandom() % 1000 + 1 > GUEST_GET(entry->params, struct EffectParams *)->chance * 10) {
#else
#line 293
                if (Graphu64_NextRandom() % 1000 + 1 > entry->params->chance * 10) {
#endif
#line 294
                    ok = 0;
                }
            }
            if (!ok) {
                continue;
            }
            extra = 0;
            if (entry->flags & 0x8000) {
                switch (source->type) {
                    case 2:
                        if (!(source->flags & 0x100000)) {
                            if (g_playerWeaponClassMode == 1) {
#if __SIZEOF_POINTER__ > 4
                                camera = GUEST_GET(g_gameplayCameraList.camera, GameplayCamera *);
#else
#line 306
                                camera = g_gameplayCameraList.camera;
#endif
#line 307
                                Graphu64_TransformPoint(camera->worldToView, &source->pos, &aimDelta);
                                depth = aimDelta.z;
                                if (depth < 0.0f) {
                                    depth = -depth;
                                }
                                Particle_BuildMatrix((Shared_Particle *)source, &source->u60.matrices[g_lightingBufferIndex], camera, depth);
                            } else {
                                Particle_BuildMatrix((Shared_Particle *)source, &source->u60.matrices[g_lightingBufferIndex], 0, 0.0f);
                            }
                            source->flags |= 0x100000;
                        }
                        Graphu64_ConvertMatrixToFloat(&mtx, &source->u60.matrices[g_lightingBufferIndex]);
                        scale = 0.09765625f;
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET(source->model, struct EffectActorModel *)->scaleModeFlag != 0) {
#else
#line 320
                        if (source->model->scaleModeFlag != 0) {
#endif
#line 321
                            scale = 2.857143f;
                        }
                        ScaleMatrixLocal(&mtx, scale, scale, scale);
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET(source->model, struct EffectActorModel *)->flags & 8) {
#else
#line 324
                        if (source->model->flags & 8) {
#endif
#line 325
                            TranslateMatrix(&mtx, 0.0f, -source->offsetBase * source->offsetScale, 0.0f);
                        }
                        break;
                    case 1:
                        extra = 0x400000;
                        Graphu64_BuildScaleMatrix(&mtx, -1.0f, 1.0f, -1.0f);
                        break;
                    default:
                        Graphu64_BuildTranslationMatrix(&mtx, source->pos.x, source->pos.y, source->pos.z);
                        break;
                }
            } else if (entry->flags & 0x1000000) {
                Graphu64_IdentityMatrix(&mtx);
            } else {
                if (entry->flags & 0x40000) {
                    quat = Gobjinst_BuildTargetAimOrientation(owner, pos);
                } else {
                    quat = rotation;
                }
                MatrixFromQuaternion(&quat.x, &mtx.m[0][0]);
            }
#if __SIZEOF_POINTER__ > 4
            n = GUEST_GET(entry->params, struct EffectParams *)->countBase + effect_spawn_random_count(GUEST_GET(entry->params, struct EffectParams *)->countRange);
#else
#line 346
            n = entry->params->countBase + effect_spawn_random_count(entry->params->countRange);
#endif
#line 347
            for (j = 0; j < n; j++) {
#if __SIZEOF_POINTER__ > 4
                life = GUEST_GET(entry->params, struct EffectParams *)->lifeBase + effect_spawn_random_count(GUEST_GET(entry->params, struct EffectParams *)->lifeRange);
#else
#line 348
                life = entry->params->lifeBase + effect_spawn_random_count(entry->params->lifeRange);
#endif
#line 349
                if (life == 0) {
                    continue;
                }
#if __SIZEOF_POINTER__ > 4
                effect = effect_spawn_allocate(sys, GUEST_GET(entry->params, struct EffectParams *)->listIndex);
#else
#line 352
                effect = effect_spawn_allocate(sys, entry->params->listIndex);
#endif
#line 353
                if (effect == 0) {
                    break;
                }
                count++;
                Textload_LocateTextureResource(&effect->textureAndLayer, entry->textureId);
                GameObject_ResetActorMotion(effect);
                effect->reserved110 = 0;
                effect->reserved114 = 0;
                effect->kind = kind;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(effect->entry, entry);
#else
#line 362
                effect->entry = entry;
#endif
#line 363
                effect->mode = mode;
                if (source->type == 2) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(effect->source, source);
#else
#line 365
                    effect->source = source;
#endif
#line 366
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(effect->source, 0);
#else
#line 367
                    effect->source = 0;
#endif
#line 368
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(effect->ownerId, ownerId);
#else
#line 369
                effect->ownerId = ownerId;
#endif
#line 370
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(effect->owner, owner);
#else
#line 370
                effect->owner = owner;
#endif
#line 371
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(effect->refCount, refCount);
#else
#line 371
                effect->refCount = refCount;
#endif
#line 372
                if (refCount != 0) {
                    (*refCount)++;
                }
                effect->followedActor = followTarget;
                effect->reserved13C = 0;
                effect->flags = (effect->flags & ~0xE600) | (spawnFlags | extra);
                bits = &effect->textureAndLayer;
                layer = 0;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(effect->entry, EffectEntry *)->flags & 0x2000000) {
#else
#line 380
                if (effect->entry->flags & 0x2000000) {
#endif
#line 381
                    if (effect->flags & 2) {
                        layer = 2;
                    } else if (g_gameSettings.bloodMode == 2) {
                        layer = 1;
                    }
                }
                *bits |= (u32)layer << 30;
                effect->releaseRequested = 0;
#if __SIZEOF_POINTER__ > 4
                spread = GUEST_GET(entry->params, struct EffectParams *)->emitSpread;
#else
#line 389
                spread = entry->params->emitSpread;
#endif
#line 390
                if (spread < 0) {
                    effect->spreadAngle = spread;
                } else {
                    effect->spreadAngle = -(f32) effect_spawn_random_count(spread);
                }
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[0] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[2]) * g_particleAngularVelocityScale;
#else
#line 395
                effect->sampledAngularRates[0] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[2]) * g_particleAngularVelocityScale;
#endif
#line 396
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[2] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[1]) * 0.41887906f;
#else
#line 396
                effect->sampledAngularRates[2] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[1]) * 0.41887906f;
#endif
#line 397
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[4] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[0]);
#else
#line 397
                effect->sampledAngularRates[4] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[0]);
#endif
#line 398
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[1] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[5]) * g_particleAngularVelocityScale;
#else
#line 398
                effect->sampledAngularRates[1] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[5]) * g_particleAngularVelocityScale;
#endif
#line 399
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[3] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[4]) * 0.41887906f;
#else
#line 399
                effect->sampledAngularRates[3] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[4]) * 0.41887906f;
#endif
#line 400
#if __SIZEOF_POINTER__ > 4
                effect->sampledAngularRates[5] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedAngularRanges, CharacterScreenCell *)[3]);
#else
#line 400
                effect->sampledAngularRates[5] = Rumble_SamplePackedFloatRange(entry->packedAngularRanges[3]);
#endif
#line 401
                if (entry->flags & 2) {
                    effect->initialLifeOffset = effect_spawn_random_count(life);
                } else {
                    effect->initialLifeOffset = 0.0f;
                }
#if __SIZEOF_POINTER__ > 4
                effect->animationParameter = GUEST_GET(entry->params, struct EffectParams *)->animationParameter;
#else
#line 406
                effect->animationParameter = entry->params->animationParameter;
#endif
#line 407
                effect->life = life;
                effect->reserved14E = 0;
                effect->reserved14F = -1;
                if (aim == 0) {
#if __SIZEOF_POINTER__ > 4
                    dir.x = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[0]);
#else
#line 411
                    dir.x = Rumble_SamplePackedFloatRange(entry->direction[0]);
#endif
#line 412
#if __SIZEOF_POINTER__ > 4
                    dir.y = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[1]);
#else
#line 412
                    dir.y = Rumble_SamplePackedFloatRange(entry->direction[1]);
#endif
#line 413
#if __SIZEOF_POINTER__ > 4
                    dir.z = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[2]);
#else
#line 413
                    dir.z = Rumble_SamplePackedFloatRange(entry->direction[2]);
#endif
#line 414
                    Graphu64_NormalizeVec3(&dir.x);
                    if (dir.x != 0.0f || dir.y != 0.0f || dir.z != 0.0f) {
                        Graphu64_TransformPoint(&mtx, &dir, &dirOut);
                    } else {
                        dirOut = dir;
                    }
                    if (mode == -8) {
                        effect->direction = g_particleSharedInitialDirection;
                        Graphu64_NormalizeVec3(&effect->direction.x);
                    } else {
                        effect->direction = dirOut;
                    }
                }
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[0] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[0]);
#else
#line 427
                effect->sampledRangesA[0] = Rumble_SamplePackedFloatRange(entry->packedRangesA[0]);
#endif
#line 428
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[1] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[2]);
#else
#line 428
                effect->sampledRangesA[1] = Rumble_SamplePackedFloatRange(entry->packedRangesA[2]);
#endif
#line 429
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[2] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[4]);
#else
#line 429
                effect->sampledRangesA[2] = Rumble_SamplePackedFloatRange(entry->packedRangesA[4]);
#endif
#line 430
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[3] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[1]);
#else
#line 430
                effect->sampledRangesA[3] = Rumble_SamplePackedFloatRange(entry->packedRangesA[1]);
#endif
#line 431
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[4] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[3]);
#else
#line 431
                effect->sampledRangesA[4] = Rumble_SamplePackedFloatRange(entry->packedRangesA[3]);
#endif
#line 432
#if __SIZEOF_POINTER__ > 4
                effect->sampledRangesA[5] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesA, CharacterScreenCell *)[5]);
#else
#line 432
                effect->sampledRangesA[5] = Rumble_SamplePackedFloatRange(entry->packedRangesA[5]);
#endif
#line 433
                if (entry->rangeModeFlag != 0) {
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[0]);
#else
#line 434
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(entry->packedRangesB[0]);
#endif
#line 435
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[2]);
#else
#line 435
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(entry->packedRangesB[2]);
#endif
#line 436
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[4]);
#else
#line 436
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(entry->packedRangesB[4]);
#endif
#line 437
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[1]);
#else
#line 437
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(entry->packedRangesB[1]);
#endif
#line 438
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[3]);
#else
#line 438
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(entry->packedRangesB[3]);
#endif
#line 439
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[5]);
#else
#line 439
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(entry->packedRangesB[5]);
#endif
#line 440
                } else {
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[0]);
#else
#line 441
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(entry->packedRangesB[0]);
#endif
#line 442
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[2]);
#else
#line 442
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(entry->packedRangesB[2]);
#endif
#line 443
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[4]);
#else
#line 443
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(entry->packedRangesB[4]);
#endif
#line 444
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[1]);
#else
#line 444
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(entry->packedRangesB[1]);
#endif
#line 445
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[3]);
#else
#line 445
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(entry->packedRangesB[3]);
#endif
#line 446
#if __SIZEOF_POINTER__ > 4
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(GUEST_GET(entry->packedRangesB, CharacterScreenCell *)[5]);
#else
#line 446
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(entry->packedRangesB[5]);
#endif
#line 447
                }
                if ((entry->flags & 0x80000) && entry->alphaMode == 1) {
                    effect->alphaByte = 0;
                    effect->alpha = 0.0f;
                } else {
                    effect->alphaByte = 0xFF;
                    effect->alpha = 255.0f;
                }
                effect->reserved14 = 0;
                effect->pos = pos;
#if __SIZEOF_POINTER__ > 4
                offset.x = Rumble_SamplePackedFloatRange(GUEST_GET(entry->offset, CharacterScreenCell *)[0]);
#else
#line 457
                offset.x = Rumble_SamplePackedFloatRange(entry->offset[0]);
#endif
#line 458
#if __SIZEOF_POINTER__ > 4
                offset.y = Rumble_SamplePackedFloatRange(GUEST_GET(entry->offset, CharacterScreenCell *)[1]);
#else
#line 458
                offset.y = Rumble_SamplePackedFloatRange(entry->offset[1]);
#endif
#line 459
#if __SIZEOF_POINTER__ > 4
                offset.z = Rumble_SamplePackedFloatRange(GUEST_GET(entry->offset, CharacterScreenCell *)[2]);
#else
#line 459
                offset.z = Rumble_SamplePackedFloatRange(entry->offset[2]);
#endif
#line 460
                if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
                    Graphu64_TransformPoint(&mtx, &offset, &offsetOut);
                    if (!(entry->flags & 0x8000)) {
                        Graphu64_AddVec3(&offsetOut, &pos, &offsetOut);
                    }
                    effect->pos = offsetOut;
                }
                if (aim != 0) {
                    Graphu64_SubtractVectors(&aimDelta, aim, &effect->pos);
                    Graphu64_NormalizeVec3(&aimDelta.x);
                    BuildDirectionMatrix(&mtx, &aimDelta);
                    if (mode == -8) {
                        effect->direction = g_particleSharedInitialDirection;
                        Graphu64_NormalizeVec3(&effect->direction.x);
                    } else {
#if __SIZEOF_POINTER__ > 4
                        dir.x = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[0]);
#else
#line 475
                        dir.x = Rumble_SamplePackedFloatRange(entry->direction[0]);
#endif
#line 476
#if __SIZEOF_POINTER__ > 4
                        dir.y = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[1]);
#else
#line 476
                        dir.y = Rumble_SamplePackedFloatRange(entry->direction[1]);
#endif
#line 477
#if __SIZEOF_POINTER__ > 4
                        dir.z = Rumble_SamplePackedFloatRange(GUEST_GET(entry->direction, CharacterScreenCell *)[2]);
#else
#line 477
                        dir.z = Rumble_SamplePackedFloatRange(entry->direction[2]);
#endif
#line 478
                        Graphu64_NormalizeVec3(&dir.x);
                        if (dir.x != 0.0f || dir.y != 0.0f || dir.z != 0.0f) {
                            Graphu64_TransformPoint(&mtx, &dir, &dirOut);
                        } else {
                            dirOut = dir;
                        }
                        effect->direction = dirOut;
                    }
                }
                effect->previousPosition = effect->pos;
                effect->startPosition = effect->pos;
#if __SIZEOF_POINTER__ > 4
                Graphu64_ScaleVector(&effect->velocity, &dirOut, Rumble_SamplePackedFloatRange(GUEST_GET(entry->motion, struct EffectMotion *)->speed));
#else
#line 489
                Graphu64_ScaleVector(&effect->velocity, &dirOut, Rumble_SamplePackedFloatRange(entry->motion->speed));
#endif
#line 490
                if (entry->flags & 0x20) {
                    Graphu64_AddVec3(&effect->velocity, &effect->velocity, &inheritedVelocity);
                }
                hue = 0;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeHue != 0) {
#else
#line 494
                if (entry->color->m_RandomizeHue != 0) {
#endif
#line 495
#if __SIZEOF_POINTER__ > 4
                    hue = Graphu64_NextRandom() % (GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeHue * 2) - (u8) GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeHue;
#else
#line 495
                    hue = Graphu64_NextRandom() % (entry->color->m_RandomizeHue * 2) - (u8) entry->color->m_RandomizeHue;
#endif
#line 496
                }
#if __SIZEOF_POINTER__ > 4
                sat = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeSaturation != 0 ? Graphu64_NextRandom() % GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeSaturation : 0;
#else
#line 497
                sat = entry->color->m_RandomizeSaturation != 0 ? Graphu64_NextRandom() % entry->color->m_RandomizeSaturation : 0;
#endif
#line 498
#if __SIZEOF_POINTER__ > 4
                val = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeValue != 0 ? Graphu64_NextRandom() % GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_RandomizeValue : 0;
#else
#line 498
                val = entry->color->m_RandomizeValue != 0 ? Graphu64_NextRandom() % entry->color->m_RandomizeValue : 0;
#endif
#line 499
#if __SIZEOF_POINTER__ > 4
                r = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_WhiteColor[0];
#else
#line 499
                r = entry->color->m_WhiteColor[0];
#endif
#line 500
#if __SIZEOF_POINTER__ > 4
                g = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_WhiteColor[1];
#else
#line 500
                g = entry->color->m_WhiteColor[1];
#endif
#line 501
#if __SIZEOF_POINTER__ > 4
                b = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_WhiteColor[2];
#else
#line 501
                b = entry->color->m_WhiteColor[2];
#endif
#line 502
                Gregion_ShiftColorHue(hue, r, g, b, &h, &sv, &v);
                Gregion_DesaturateColor(sat, h, sv, v, &r, &g, &b);
                Gregion_DarkenColor(val, r, g, b, &r0, &g0, &b0);
#if __SIZEOF_POINTER__ > 4
                r = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_BlackColor[0];
#else
#line 505
                r = entry->color->m_BlackColor[0];
#endif
#line 506
#if __SIZEOF_POINTER__ > 4
                g = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_BlackColor[1];
#else
#line 506
                g = entry->color->m_BlackColor[1];
#endif
#line 507
#if __SIZEOF_POINTER__ > 4
                b = GUEST_GET(entry->color, struct CROMParticleColor_t *)->m_BlackColor[2];
#else
#line 507
                b = entry->color->m_BlackColor[2];
#endif
#line 508
                Gregion_ShiftColorHue(hue, r, g, b, &h, &sv, &v);
                Gregion_DesaturateColor(sat, h, sv, v, &r, &g, &b);
                Gregion_DarkenColor(val, r, g, b, &r1, &g1, &b1);
                effect->rgb0[0] = r0;
                effect->rgb0[1] = g0;
                effect->rgb0[2] = b0;
                effect->rgb1[0] = r1;
                effect->rgb1[1] = g1;
                effect->rgb1[2] = b1;
                render = &effect->render;
                *render = g_effectRenderDefaults;
                render->WallBehavior = entry->wallBehavior;
                render->InstanceBehavior = entry->instanceBehavior;
                render->GroundBehavior = entry->groundBehavior;
#if __SIZEOF_POINTER__ > 4
                render->GravityAcceleration = Rumble_SamplePackedFloatRange(GUEST_GET(entry->motion, struct EffectMotion *)->gravity);
#else
#line 522
                render->GravityAcceleration = Rumble_SamplePackedFloatRange(entry->motion->gravity);
#endif
#line 523
#if defined(VERSION_EU)
                render->BounceReturnEnergy = Menu_ExpandFloatHighWord(entry->motion->bounceEnergy);
                render->GroundFriction = Menu_ExpandFloatHighWord(entry->motion->groundFriction);
                render->AirFriction = Menu_ExpandFloatHighWord(entry->motion->airFriction);
                render->WaterFriction = Menu_ExpandFloatHighWord(entry->motion->waterFriction);
#else
#if __SIZEOF_POINTER__ > 4
                render->BounceReturnEnergy = Menu_ExpandFloatHighWord(GUEST_GET(entry->motion, struct EffectMotion *)->bounceEnergy);
#else
#line 529
                render->BounceReturnEnergy = Menu_ExpandFloatHighWord(entry->motion->bounceEnergy);
#endif
#line 530
#if __SIZEOF_POINTER__ > 4
                render->GroundFriction = Menu_ExpandFloatHighWord(GUEST_GET(entry->motion, struct EffectMotion *)->groundFriction);
#else
#line 530
                render->GroundFriction = Menu_ExpandFloatHighWord(entry->motion->groundFriction);
#endif
#line 531
#if __SIZEOF_POINTER__ > 4
                render->AirFriction = Menu_ExpandFloatHighWord(GUEST_GET(entry->motion, struct EffectMotion *)->airFriction);
#else
#line 531
                render->AirFriction = Menu_ExpandFloatHighWord(entry->motion->airFriction);
#endif
#line 532
#if __SIZEOF_POINTER__ > 4
                render->WaterFriction = Menu_ExpandFloatHighWord(GUEST_GET(entry->motion, struct EffectMotion *)->waterFriction);
#else
#line 532
                render->WaterFriction = Menu_ExpandFloatHighWord(entry->motion->waterFriction);
#endif
#line 533
#endif
                if (render->WallBehavior == 8 || render->GroundBehavior == 8 || render->InstanceBehavior == 8) {
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(effect->owner)!= 0 && GUEST_GET(effect->owner, struct BarrelAnchorActorView *)->type == 1 && (GUEST_GET(effect->owner, struct EffectActor *)->actorFlags & 0x300000)) {
#else
#line 535
                    if (effect->owner != 0 && effect->owner->type == 1 && (effect->owner->actorFlags & 0x300000)) {
#endif
#line 536
#if __SIZEOF_POINTER__ > 4
                        Playerai_StartTransitionState(GUEST_PTR((s32)GUEST_GET_WORD(GUEST_GET(effect->owner, struct Shared_ParticleOwner *)->player), void *), GUEST_WORD(int, effect));
#else
#line 536
                        Playerai_StartTransitionState(GUEST_PTR(effect->owner->player, void *), GUEST_WORD(int, effect));
#endif
#line 537
                    }
                }
                if (kind == 257 || kind == 296) {
                    render->dwFlags |= 4;
                }
                if (entry->flags & 0x100000) {
                    render->dwFlags |= 0x40000;
                }
                if (entry->flags & 0x800) {
                    render->dwFlags |= 0x2000;
                }
                if (entry->flags & 0x40000000) {
                    render->dwFlags |= 0x4000;
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(entry->params, struct EffectParams *)->groupMode != 3) {
#else
#line 551
                if (entry->params->groupMode != 3) {
#endif
#line 552
                    ParticleEffect *other;

#if __SIZEOF_POINTER__ > 4
                    for (other = GUEST_GET(sys->groups.head, ParticleEffect *); other != 0; other = GUEST_GET(other->groupNext, ParticleEffect *)) {
#else
#line 554
                    for (other = sys->groups.head; other != 0; other = other->groupNext) {
#endif
#line 555
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET_WORD(other->entry)== GUEST_GET_WORD(effect->entry)) {
#else
#line 555
                        if (other->entry == effect->entry) {
#endif
#line 556
                            break;
                        }
                    }
                    if (other != 0) {
#if __SIZEOF_POINTER__ > 4
                        List_InsertBeforeIntrusive(&sys->groups, GUEST_WORD(s32, other), GUEST_WORD(s32, effect));
#else
                        List_InsertBeforeIntrusive(&sys->groups, GUEST_WORD(int, other), GUEST_WORD(int, effect));
#endif
#if __SIZEOF_POINTER__ > 4
                    } else if (GUEST_GET(effect->entry, EffectEntry *)->flags & 0x2000) {
#else
#line 561
                    } else if (effect->entry->flags & 0x2000) {
#endif
#line 562
                        List_PrependIntrusive(&sys->groups, effect);
                    } else {
                        List_AppendIntrusive(&sys->groups, effect);
                    }
                    effect->flags |= 0x1000000;
                }
#if __SIZEOF_POINTER__ > 4
                if ((g_effectCallbackFlags[GUEST_GET(entry->model, struct EffectModel *)->callbackKind].flags & 1) || kind == 104) {
#else
#line 568
                if ((g_effectCallbackFlags[entry->model->callbackKind].flags & 1) || kind == 104) {
#endif
#line 569
                    render->dwFlags |= 0x20000;
                }
                vel = &effect->velocity;
                Graphu64_ScaleVector(vel, vel, g_particleInitialVelocityScale);
                if ((kind == 45 || kind == 79) && (sourceType = source->type) == 2) {
                    aimTarget = &g_currentActorInstance;
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(aimTarget->actor)!= 0) {
#else
#line 575
                    if (aimTarget->actor != 0) {
#endif
#line 576
                        effect_spawn_aim(effect, aimTarget, vel, sourceType);
                    }
                }
                effect->initialMotion = g_particleInitialMotionValue;
                Particle_Attach((Shared_Particle *)effect, 0, 0);
                if (entry->ribbonId != -1) {
                    Fx_AttachActorRibbon(&g_actorParticleScene, effect, entry->ribbonId);
                }
                if (entry->lightId != -1) {
                    effect->lightHandle = GUEST_WORD(s32, Gdynlight_AllocateWorldLight(&g_dynamicLightPool, entry->lightId));
                } else {
                    effect->lightHandle = 0;
                }
                if (!(effect->flags & 0x200000) && (sound = entry->sound) != 0) {
                    switch (effect->kind) {
                        case 34:
                        case 95:
                        case 96:
                            Particle_PlayAttachedSound(effect, sound);
                            break;
                        default:
                            SoundElement_PlaySoundAtPosition(sound, effect->pos, 0, -1);
                            break;
                    }
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(sys->last, effect);
#else
#line 601
                sys->last = effect;
#endif
#line 602
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_collisionCurrentActor, &g_currentActorInstance);
    n64c_guest_unpin(target_pin);
#else
#line 605
    g_collisionCurrentActor = &g_currentActorInstance;
#endif
    return count;
}
