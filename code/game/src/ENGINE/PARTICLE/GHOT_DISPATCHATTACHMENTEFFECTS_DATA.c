#include "PORT/GAME_AUDIO.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "SYSTEM/DEFS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "particle/PARTICLE_BUILDMATRIX.H"

/* Spawns the effects that template block 2 of the system lists for a kind: for each template in the kind's range it filters by player mask, existing owner effects, anchor distance, mode, team flags and a percent chance, builds a spawn matrix (source matrix, mirror, translation or rotation), then for a random count allocates effects, fills their timing, spread, colour, render and direction fields from the template's packed floats, links them into their group, aims shots at the held target for kinds 0x2D and 0x4F, and plays their sound. Returns the number spawned. */

/* These canonical scalar owners are immutable ROM rodata. */

extern void *g_collisionCurrentActor;

extern CVector3 g_particleZeroVector;



extern f32 g_particleInitialVelocityScale;

extern void Graphu64_TransformDirection(MatrixF *, CVector3 *, CVector3 *);
extern void Graphu64_IdentityMatrix(MatrixF *);
extern CQuatern Gobjinst_BuildTargetAimOrientation(EffectActor *, CVector3);
extern void BuildDirectionMatrix(MatrixF *, CVector3 *);
extern void Graphu64_ConvertMatrixToFloat(MatrixF *, PackedMatrixWords *);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Particle_Release(EffectSystem *, ParticleEffect *);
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
extern void Gregion_ShiftColorHue(s8, u8, u8, u8, u8 *, u8 *, u8 *);

extern void Gregion_DarkenColor(u8, u8, u8, u8, u8 *, u8 *, u8 *);

static inline s32 effect_spawn_random_count(s32 range) {
    return range != 0 ? Graphu64_NextRandom() % (range + 1) : 0;
}

static inline ParticleEffect *effect_spawn_find_owned(IntrusiveList *list, void *ownerId, EffectEntry *entry) {
    ParticleEffect *effect;

    effect = ((ParticleEffect *)(list->head));
#line 67
    if (entry != 0) {
        for (; effect != 0; effect = ((ParticleEffect *)(effect->next))) {
#line 69
            if (((void *)(effect->ownerId))== ownerId && ((EffectEntry *)(effect->entry))== entry) {
#line 70
                return effect;
            }
        }
    } else {
        for (; effect != 0; effect = ((ParticleEffect *)(effect->next))) {
#line 75
            if (((void *)(effect->ownerId))== ownerId) {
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

    if (((uintptr_t)(sys->free.head))== 0) {
#line 89
        for (i = 0; i <= index; i++) {
            if (((uintptr_t)((&sys->lists[i])->tail))!= 0) {
#line 91
                Particle_Release(sys, ((ParticleEffect *)((&sys->lists[i])->tail)));
#line 92
                break;
            }
        }
    }
    effect = ((ParticleEffect *)(sys->free.head));
#line 97
    if (effect == 0) {
        return 0;
    }
    List_RemoveIntrusive(&sys->free, effect);
    list = &sys->lists[index];
    List_PrependIntrusive(list, effect);
    ((effect->list) = (list));
#line 104
    ((effect->groupNext) = (void *)(0));
#line 105
    effect->reserved1F0 = 0;
    effect->flags = 0x100;
    return effect;
}

/* A pack reference of an effect record is a byte offset into section 0 of the pack: resolve it, zero stays zero. */
static inline void *effect_ref(void *resource, u32 ref) {
    return ref != 0 ? (char *)GetPackSection(resource, 0) + ref : 0;
}
static inline void effect_spawn_aim(ParticleEffect *effect, CollisionResult *aimTarget, CVector3 *vel, s32 sourceType) {
    MatrixF targetMtx;
    MatrixF targetInv;
    CVector3 up;
    EffectActor *targetActor;
    s32 targetTeam;

    if (aimTarget->matrixIndex != -1) {
        effect->mode = -4;
        targetActor = ((EffectActor *)(g_currentActorInstance.actor));
#line 120
        targetTeam = aimTarget->bounds.effectKind;
        Graphu64_ConvertMatrixToFloat(&targetMtx, &((PackedMatrixWords *)(targetActor->u60.link.matrixArray))[g_currentActorInstance.matrixIndex]);
#line 122
        Graphu64_InvertAffineMatrix(targetInv.m[0], targetMtx.m[0]);
        Graphu64_TransformPoint(&targetInv, &aimTarget->origin, &effect->startPosition);
        up = g_particleZeroVector;
        Graphu64_NormalizeVec3(&up.x);
        Graphu64_TransformDirection(&targetInv, &up, vel);
        effect->followedActor = ((s32)(targetActor));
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
    CollisionResult target;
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
    CollisionResult *aimTarget;
    GameplayCamera *camera;
    f32 distSq;
    f32 scale;
    f32 depth;
    s32 sourceType;
    s32 sound;
    u32 target_pin;

    if (g_gameSettings.gameplayMenuOpen != 0) {
        return 0;
    }
    count = 0;
    resource = sys->resource;
    target_pin = ((uintptr_t)(&target));
    ((g_collisionCurrentActor) = (void *)(target_pin));
    ((sys->last) = (void *)(0));
#line 193
    block = GetPackSection(((void *)(resource)), 1);
    numEntries = block->count;
    if (Defs_FindSortedGroupRange(block->entries, numEntries, kind, &first, &last) != 0) {
        entries = ((EffectBlock *)GetPackSection(((void *)(resource)), 2))->entries;
#line 197
        anchor = 0;
        if (((uintptr_t)(g_transientPlayerList))!= 0) {
#line 199
            anchor = ((EffectActor *)(g_transientPlayerList));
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
                    ownerId = ((void *)(owner->u60.link.owner));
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
                if (effect_spawn_find_owned(&sys->lists[((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->listIndex], ownerId, entry) != 0) {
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
            switch (((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->attachmentMode) {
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
            if (((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->chance != 100) {
#line 293
                if (Graphu64_NextRandom() % 1000 + 1 > ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->chance * 10) {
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
                            if (g_playerWeaponClassMode.classMode == 1) {
                                camera = ((GameplayCamera *)(g_gameplayCameraList));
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
                        if (((struct EffectActorModel *)(source->model))->scaleModeFlag != 0) {
#line 321
                            scale = 2.857143f;
                        }
                        ScaleMatrixLocal(&mtx, scale, scale, scale);
                        if (((struct EffectActorModel *)(source->model))->flags & 8) {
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
            n = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->countBase + effect_spawn_random_count(((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->countRange);
#line 347
            for (j = 0; j < n; j++) {
                life = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->lifeBase + effect_spawn_random_count(((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->lifeRange);
#line 349
                if (life == 0) {
                    continue;
                }
                effect = effect_spawn_allocate(sys, ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->listIndex);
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
                ((effect->entry) = (entry));
#line 363
                effect->mode = mode;
                if (source->type == 2) {
                    ((effect->source) = (source));
#line 366
                } else {
                    ((effect->source) = (void *)(0));
#line 368
                }
                ((effect->ownerId) = (ownerId));
#line 370
                ((effect->owner) = (owner));
#line 371
                ((effect->refCount) = (refCount));
#line 372
                if (refCount != 0) {
                    (*refCount)++;
                }
                effect->followedActor = followTarget;
                effect->reserved13C = 0;
                effect->flags = (effect->flags & ~0xE600) | (spawnFlags | extra);
                bits = &effect->textureAndLayer;
                layer = 0;
                if (((EffectEntry *)(effect->entry))->flags & 0x2000000) {
#line 381
                    if (effect->flags & 2) {
                        layer = 2;
                    } else if (g_gameSettings.bloodMode == 2) {
                        layer = 1;
                    }
                }
                *bits |= (u32)layer << 30;
                effect->releaseRequested = 0;
                spread = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->emitSpread;
#line 390
                if (spread < 0) {
                    effect->spreadAngle = spread;
                } else {
                    effect->spreadAngle = -(f32) effect_spawn_random_count(spread);
                }
                effect->sampledAngularRates[0] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[2]) * g_particleAngularVelocityScale;
#line 396
                effect->sampledAngularRates[2] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[1]) * 0.41887906f;
#line 397
                effect->sampledAngularRates[4] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[0]);
#line 398
                effect->sampledAngularRates[1] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[5]) * g_particleAngularVelocityScale;
#line 399
                effect->sampledAngularRates[3] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[4]) * 0.41887906f;
#line 400
                effect->sampledAngularRates[5] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[3]);
#line 401
                if (entry->flags & 2) {
                    effect->initialLifeOffset = effect_spawn_random_count(life);
                } else {
                    effect->initialLifeOffset = 0.0f;
                }
                effect->animationParameter = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->animationParameter;
#line 407
                effect->life = life;
                effect->reserved14E = 0;
                effect->reserved14F = -1;
                if (aim == 0) {
                    dir.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[0]);
#line 412
                    dir.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[1]);
#line 413
                    dir.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[2]);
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
                effect->sampledRangesA[0] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[0]);
#line 428
                effect->sampledRangesA[1] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[2]);
#line 429
                effect->sampledRangesA[2] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[4]);
#line 430
                effect->sampledRangesA[3] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[1]);
#line 431
                effect->sampledRangesA[4] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[3]);
#line 432
                effect->sampledRangesA[5] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[5]);
#line 433
                if (entry->rangeModeFlag != 0) {
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[0]);
#line 435
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[2]);
#line 436
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[4]);
#line 437
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[1]);
#line 438
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[3]);
#line 439
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[5]);
#line 440
                } else {
                    effect->sampledRangesB[0] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[0]);
#line 442
                    effect->sampledRangesB[1] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[2]);
#line 443
                    effect->sampledRangesB[2] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[4]);
#line 444
                    effect->sampledRangesB[3] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[1]);
#line 445
                    effect->sampledRangesB[4] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[3]);
#line 446
                    effect->sampledRangesB[5] = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[5]);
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
                offset.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->offsetRef)))[0]);
#line 458
                offset.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->offsetRef)))[1]);
#line 459
                offset.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->offsetRef)))[2]);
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
                        dir.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[0]);
#line 476
                        dir.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[1]);
#line 477
                        dir.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->directionRef)))[2]);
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
                Graphu64_ScaleVector(&effect->velocity, &dirOut, Rumble_SamplePackedFloatRange(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->speed));
#line 490
                if (entry->flags & 0x20) {
                    Graphu64_AddVec3(&effect->velocity, &effect->velocity, &inheritedVelocity);
                }
                hue = 0;
                if (((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeHue != 0) {
#line 495
                    hue = Graphu64_NextRandom() % (((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeHue * 2) - (u8) ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeHue;
#line 496
                }
                sat = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeSaturation != 0 ? Graphu64_NextRandom() % ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeSaturation : 0;
#line 498
                val = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeValue != 0 ? Graphu64_NextRandom() % ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_RandomizeValue : 0;
#line 499
                r = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_WhiteColor[0];
#line 500
                g = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_WhiteColor[1];
#line 501
                b = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_WhiteColor[2];
#line 502
                Gregion_ShiftColorHue(hue, r, g, b, &h, &sv, &v);
                Gregion_DesaturateColor(sat, h, sv, v, &r, &g, &b);
                Gregion_DarkenColor(val, r, g, b, &r0, &g0, &b0);
                r = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_BlackColor[0];
#line 506
                g = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_BlackColor[1];
#line 507
                b = ((struct CROMParticleColor_t *)(effect_ref(resource, entry->colorRef)))->m_BlackColor[2];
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
                render->GravityAcceleration = Rumble_SamplePackedFloatRange(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->gravity);
#line 523
#if defined(VERSION_EU)
                render->BounceReturnEnergy = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->bounceEnergy);
                render->GroundFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->groundFriction);
                render->AirFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->airFriction);
                render->WaterFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->waterFriction);
#else
                render->BounceReturnEnergy = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->bounceEnergy);
#line 530
                render->GroundFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->groundFriction);
#line 531
                render->AirFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->airFriction);
#line 532
                render->WaterFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->waterFriction);
#line 533
#endif
                if (render->WallBehavior == 8 || render->GroundBehavior == 8 || render->InstanceBehavior == 8) {
                    if (((uintptr_t)(effect->owner))!= 0 && ((struct BarrelAnchorActorView *)(effect->owner))->type == 1 && (((struct EffectActor *)(effect->owner))->actorFlags & 0x300000)) {
#line 536
                        Playerai_StartTransitionState(((void *)((s32)((uintptr_t)(((struct Shared_ParticleOwner *)(effect->owner))->player)))), ((int)(effect)));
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
                if (((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->groupMode != 3) {
#line 552
                    ParticleEffect *other;

                    for (other = ((ParticleEffect *)(sys->groups.head)); other != 0; other = ((ParticleEffect *)(other->groupNext))) {
#line 555
                        if (((uintptr_t)(other->entry))== ((uintptr_t)(effect->entry))) {
#line 556
                            break;
                        }
                    }
                    if (other != 0) {
                        List_InsertBeforeIntrusive(&sys->groups, other, effect);
                    } else if (((EffectEntry *)(effect->entry))->flags & 0x2000) {
#line 562
                        List_PrependIntrusive(&sys->groups, effect);
                    } else {
                        List_AppendIntrusive(&sys->groups, effect);
                    }
                    effect->flags |= 0x1000000;
                }
                if ((g_effectCallbackFlags[((struct EffectModel *)(effect_ref(resource, entry->impactRef)))->callbackKind].flags & 1) || kind == 104) {
#line 569
                    render->dwFlags |= 0x20000;
                }
                vel = &effect->velocity;
                Graphu64_ScaleVector(vel, vel, g_particleInitialVelocityScale);
                if ((kind == 45 || kind == 79) && (sourceType = source->type) == 2) {
                    aimTarget = &g_currentActorInstance;
                    if (((uintptr_t)(aimTarget->actor))!= 0) {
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
                    effect->lightHandle = ((s32)(Gdynlight_AllocateWorldLight(&g_dynamicLightPool, entry->lightId)));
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
                            G_SoundAt(sound, effect->pos, -1);
                            break;
                    }
                }
                ((sys->last) = (effect));
#line 602
            }
        }
    }
    ((g_collisionCurrentActor) = (&g_currentActorInstance));
    ((void)(target_pin));
    return count;
}
