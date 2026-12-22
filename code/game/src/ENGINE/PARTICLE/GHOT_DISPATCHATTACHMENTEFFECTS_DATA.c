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
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"

/* Spawns the effects that template block 2 of the system lists for a kind: for each template in the kind's range it filters by player mask, existing owner effects, anchor distance, mode, team flags and a percent chance, builds a spawn matrix (source matrix, mirror, translation or rotation), then for a random count allocates effects, fills their timing, spread, colour, render and direction fields from the template's packed floats, links them into their group, aims shots at the held target for kinds 0x2D and 0x4F, and plays their sound. Returns the number spawned. */

/* These canonical scalar owners are immutable ROM rodata. */

#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"

extern CVector3 g_particleZeroVector;



extern f32 g_particleInitialVelocityScale;

extern void Graphu64_TransformDirection(MatrixF *, CVector3 *, CVector3 *);
extern void Graphu64_IdentityMatrix(MatrixF *);
extern CQuatern Gobjinst_BuildTargetAimOrientation(LevelActor *, CVector3);
extern void BuildDirectionMatrix(MatrixF *, CVector3 *);
extern void Graphu64_ConvertMatrixToFloat(MatrixF *, PackedMatrixWords *);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Particle_Release(EffectSystem *, Shared_Particle *);
extern void Textload_LocateTextureResource(u32 *, s32);
extern void GameObject_ResetActorMotion(Shared_Particle *);
extern f32 Rumble_SamplePackedFloatRange(s32);
#define Rumble_SamplePackedFloatRange(cell) Rumble_SamplePackedFloatRange(VALUE_BITS(s32, cell))

#if defined(VERSION_EU)
#include "COMMON.H"
#else
#endif

extern void Playerai_StartTransitionState(void *, int);
extern void Fx_AttachActorRibbon(void *, Shared_Particle *, s32);
extern void *Gdynlight_AllocateWorldLight(void *, s32);
extern void Particle_PlayAttachedSound(Shared_Particle *, s32);
extern void Gregion_ShiftColorHue(s8, u8, u8, u8, u8 *, u8 *, u8 *);

extern void Gregion_DarkenColor(u8, u8, u8, u8, u8 *, u8 *, u8 *);

static inline s32 effect_spawn_random_count(s32 range) {
    return range != 0 ? Graphu64_NextRandom() % (range + 1) : 0;
}

static inline Shared_Particle *effect_spawn_find_owned(IntrusiveList *list, void *ownerId, EffectEntry *entry) {
    Shared_Particle *effect;

    effect = ((Shared_Particle *)(list->head));
#line 67
    if (entry != 0) {
        for (; effect != 0; effect = ((Shared_Particle *)(effect->next))) {
#line 69
            if (((void *)(effect->effectOwnerId))== ownerId && ((EffectEntry *)(effect->desc))== entry) {
#line 70
                return effect;
            }
        }
    } else {
        for (; effect != 0; effect = ((Shared_Particle *)(effect->next))) {
#line 75
            if (((void *)(effect->effectOwnerId))== ownerId) {
#line 76
                return effect;
            }
        }
    }
    return 0;
}

static inline Shared_Particle *effect_spawn_allocate(EffectSystem *sys, u8 index) {
    Shared_Particle *effect;
    IntrusiveList *list;
    s32 i;

    if (((uintptr_t)(sys->free.head))== 0) {
#line 89
        for (i = 0; i <= index; i++) {
            if (((uintptr_t)((&sys->lists[i])->tail))!= 0) {
#line 91
                Particle_Release(sys, ((Shared_Particle *)((&sys->lists[i])->tail)));
#line 92
                break;
            }
        }
    }
    effect = ((Shared_Particle *)(sys->free.head));
#line 97
    if (effect == 0) {
        return 0;
    }
    List_RemoveIntrusive(&sys->free, effect);
    list = &sys->lists[index];
    List_PrependIntrusive(list, effect);
    effect->list = list;
#line 104
    effect->groupNext = NULL;
#line 105
    effect->drawLast = NULL;
    effect->flags = 0x100;
    return effect;
}

/* A pack reference of an effect record is a byte offset into section 0 of the pack: resolve it, zero stays zero. */
static inline void *effect_ref(void *resource, u32 ref) {
    return ref != 0 ? (char *)GetPackSection(resource, 0) + ref : 0;
}
static inline void effect_spawn_aim(Shared_Particle *effect, CollisionResult *aimTarget, CVector3 *vel, s32 sourceType) {
    MatrixF targetMtx;
    MatrixF targetInv;
    CVector3 up;
    LevelActor *targetActor;
    s32 targetTeam;

    if (aimTarget->matrixIndex != -1) {
        effect->space = -4;
        targetActor = ((LevelActor *)(g_currentActorInstance.actor));
#line 120
        targetTeam = aimTarget->bounds.effectKind;
        Graphu64_ConvertMatrixToFloat(&targetMtx, &((PackedMatrixWords *)(targetActor->animationMatrices))[g_currentActorInstance.matrixIndex]);
#line 122
        Graphu64_InvertAffineMatrix(targetInv.m[0], targetMtx.m[0]);
        Graphu64_TransformPoint(&targetInv, &aimTarget->origin, &effect->attachmentPosition);
        up = g_particleZeroVector;
        Graphu64_NormalizeVec3(&up.x);
        Graphu64_TransformDirection(&targetInv, &up, vel);
        effect->target = targetActor;
#line 128
        effect->flags |= 0x10000;
        effect->collisionNode = g_currentActorInstance.matrixIndex;
        if (effect->inst.type == 86 && targetTeam == sourceType) {
            effect->flags |= 0x4000000;
        }
    }
}

s32 Particle_SpawnEffectGroup(EffectSystem *sys, void *source, void *owner, s32 *refCount, s32 followTarget, s32 kind,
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
    SharedPlayer *anchor;
    Shared_Particle *particleSource;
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
    Shared_Particle *effect;
    CVector3 *vel;
    CollisionResult *aimTarget;
    GameplayCamera *camera;
    f32 distSq;
    f32 scale;
    f32 depth;
    s32 sourceType;
    s32 sound;

    if (g_gameSettings.gameplayMenuOpen != 0) {
        return 0;
    }
    count = 0;
    resource = sys->resource;
    g_collisionCurrentActor = &target;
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
            anchor = ((SharedPlayer *)(g_transientPlayerList));
#line 200
        }
        particleSource = (Shared_Particle *)source;
        ownerId = 0;
        if (owner != 0) {
            switch (((LevelActor *)(owner))->kind) {
                case 1:
                case 2:
                    ownerId = owner;
                    break;
                case 0:
                    ownerId = ((void *)(((LevelActor *)(owner))->owner));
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
                Graphu64_SubtractVectors(&delta, &pos, &anchor->actor.position0);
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
                    if (((LevelActor *)(source))->kind == 2 && particleSource->space == -8) {
                        requestedMode = -8;
                        g_particleSharedInitialDirection = particleSource->direction;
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
                switch (((LevelActor *)(source))->kind) {
                    case 2:
                        if (!(particleSource->flags & PARTICLE_FLAG_MATRIX_BUILT)) {
                            if (g_playerWeaponClassMode.classMode == 1) {
                                camera = ((GameplayCamera *)(g_gameplayCameraList));
#line 307
                                Graphu64_TransformPoint(camera->worldToView, &particleSource->inst.pos, &aimDelta);
                                depth = aimDelta.z;
                                if (depth < 0.0f) {
                                    depth = -depth;
                                }
                                Particle_BuildMatrix(particleSource, &particleSource->mtx[g_lightingBufferIndex], camera, depth);
                            } else {
                                Particle_BuildMatrix(particleSource, &particleSource->mtx[g_lightingBufferIndex], 0, 0.0f);
                            }
                            particleSource->flags |= PARTICLE_FLAG_MATRIX_BUILT;
                        }
                        Graphu64_ConvertMatrixToFloat(&mtx, &particleSource->mtx[g_lightingBufferIndex]);
                        scale = 0.09765625f;
                        if (((struct EffectActorModel *)(particleSource->desc))->scaleModeFlag != 0) {
#line 321
                            scale = 2.857143f;
                        }
                        ScaleMatrixLocal(&mtx, scale, scale, scale);
                        if (((struct EffectActorModel *)(particleSource->desc))->flags & 8) {
#line 325
                            TranslateMatrix(&mtx, 0.0f, -particleSource->size.y * particleSource->size.z, 0.0f);
                        }
                        break;
                    case 1:
                        extra = 0x400000;
                        Graphu64_BuildScaleMatrix(&mtx, -1.0f, 1.0f, -1.0f);
                        break;
                    default:
                        Graphu64_BuildTranslationMatrix(&mtx, ((LevelActor *)(source))->position0.x, ((LevelActor *)(source))->position0.y, ((LevelActor *)(source))->position0.z);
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
                Textload_LocateTextureResource((u32 *)&effect->model, entry->textureId);
                GameObject_ResetActorMotion(effect);
                effect->resource = 0;
                effect->resourceSize = 0;
                effect->inst.type = kind;
                effect->desc = entry;
#line 363
                effect->space = mode;
                if (((LevelActor *)(source))->kind == 2) {
                    effect->source = source;
#line 366
                } else {
                    effect->source = NULL;
#line 368
                }
                effect->effectOwnerId = ownerId;
#line 370
                effect->owner = owner;
#line 371
                effect->ownerId = (s32)(uintptr_t)refCount;
#line 372
                if (refCount != 0) {
                    (*refCount)++;
                }
                effect->target = (void *)(uintptr_t)followTarget;
                effect->flags = (effect->flags & ~0xE600) | (spawnFlags | extra);
                bits = (u32 *)&effect->model;
                layer = 0;
                if (((EffectEntry *)(effect->desc))->flags & 0x2000000) {
#line 381
                    if (effect->flags & 2) {
                        layer = 2;
                    } else if (g_gameSettings.bloodMode == 2) {
                        layer = 1;
                    }
                }
                *bits |= (u32)layer << 30;
                effect->activeSwooshes = 0;
                spread = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->emitSpread;
#line 390
                if (spread < 0) {
                    effect->time = spread;
                } else {
                    effect->time = -(f32) effect_spawn_random_count(spread);
                }
                effect->sineAngleX = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[2]) * g_particleAngularVelocityScale;
#line 396
                effect->sineAngleSpeedX = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[1]) * 0.41887906f;
#line 397
                effect->sineAmplitudeX = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[0]);
#line 398
                effect->sineAngleY = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[5]) * g_particleAngularVelocityScale;
#line 399
                effect->sineAngleSpeedY = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[4]) * 0.41887906f;
#line 400
                effect->sineAmplitudeY = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->sineWaveRef)))[3]);
#line 401
                if (entry->flags & 2) {
                    effect->frame = effect_spawn_random_count(life);
                } else {
                    effect->frame = 0.0f;
                }
                effect->lifetime = ((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->animationParameter;
#line 407
                effect->life = life;
                effect->spriteFrame = 0;
                effect->fixedSpriteFrame = -1;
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
                effect->size.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[0]);
#line 428
                effect->size.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[2]);
#line 429
                effect->size.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[4]);
#line 430
                effect->growth.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[1]);
#line 431
                effect->growth.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[3]);
#line 432
                effect->growth.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->scaleRef)))[5]);
#line 433
                if (entry->rangeModeFlag != 0) {
                    effect->rot.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[0]);
#line 435
                    effect->rot.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[2]);
#line 436
                    effect->rot.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[4]);
#line 437
                    effect->rotSpeed.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[1]);
#line 438
                    effect->rotSpeed.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[3]);
#line 439
                    effect->rotSpeed.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[5]);
#line 440
                } else {
                    effect->rot.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[0]);
#line 442
                    effect->rot.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[2]);
#line 443
                    effect->rot.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[4]);
#line 444
                    effect->rotSpeed.x = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[1]);
#line 445
                    effect->rotSpeed.y = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[3]);
#line 446
                    effect->rotSpeed.z = Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(effect_ref(resource, entry->rotationRef)))[5]);
#line 447
                }
                if ((entry->flags & 0x80000) && entry->alphaMode == 1) {
                    effect->opacity = 0;
                    effect->alpha = 0.0f;
                } else {
                    effect->opacity = 0xFF;
                    effect->alpha = 255.0f;
                }
                effect->inst.pos = pos;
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
                    effect->inst.pos = offsetOut;
                }
                if (aim != 0) {
                    Graphu64_SubtractVectors(&aimDelta, aim, &effect->inst.pos);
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
                effect->prevPos = effect->inst.pos;
                effect->attachmentPosition = effect->inst.pos;
                Graphu64_ScaleVector(&effect->inst.velocity, &dirOut, Rumble_SamplePackedFloatRange(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->speed));
#line 490
                if (entry->flags & 0x20) {
                    Graphu64_AddVec3(&effect->inst.velocity, &effect->inst.velocity, &inheritedVelocity);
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
                effect->prim[0] = r0;
                effect->prim[1] = g0;
                effect->prim[2] = b0;
                effect->env[0] = r1;
                effect->env[1] = g1;
                effect->env[2] = b1;
                effect->collisionFlags = g_effectRenderDefaults.dwFlags;
                effect->mode0 = g_effectRenderDefaults.InstanceBehavior;
                effect->mode1 = g_effectRenderDefaults.WallBehavior;
                effect->mode2 = g_effectRenderDefaults.GroundBehavior;
                effect->restGate = g_effectRenderDefaults.GravityAcceleration;
                effect->bounceReturnEnergy = g_effectRenderDefaults.BounceReturnEnergy;
                effect->rotationScale = g_effectRenderDefaults.GroundFriction;
                effect->airFriction = g_effectRenderDefaults.AirFriction;
                effect->waterFriction = g_effectRenderDefaults.WaterFriction;
                effect->mode1 = entry->wallBehavior;
                effect->mode0 = entry->instanceBehavior;
                effect->mode2 = entry->groundBehavior;
                effect->restGate = Rumble_SamplePackedFloatRange(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->gravity);
#line 523
#if defined(VERSION_EU)
                effect->bounceReturnEnergy = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->bounceEnergy);
                effect->rotationScale = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->groundFriction);
                effect->airFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->airFriction);
                effect->waterFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)effect_ref(resource, entry->physicsRef))->waterFriction);
#else
                effect->bounceReturnEnergy = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->bounceEnergy);
#line 530
                effect->rotationScale = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->groundFriction);
#line 531
                effect->airFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->airFriction);
#line 532
                effect->waterFriction = Menu_ExpandFloatHighWord(((struct EffectMotion *)(effect_ref(resource, entry->physicsRef)))->waterFriction);
#line 533
#endif
                if (effect->mode1 == 8 || effect->mode2 == 8 || effect->mode0 == 8) {
                    if (((uintptr_t)(effect->owner))!= 0 && ((LevelActor *)(effect->owner))->kind == 1 && (((LevelActor *)(effect->owner))->flags & 0x300000)) {
#line 536
                        Playerai_StartTransitionState(((void *)((s32)((uintptr_t)(((struct Shared_ParticleOwner *)(effect->owner))->player)))), ((int)(effect)));
#line 537
                    }
                }
                if (kind == 257 || kind == 296) {
                    effect->collisionFlags |= 4;
                }
                if (entry->flags & 0x100000) {
                    effect->collisionFlags |= 0x40000;
                }
                if (entry->flags & 0x800) {
                    effect->collisionFlags |= 0x2000;
                }
                if (entry->flags & 0x40000000) {
                    effect->collisionFlags |= 0x4000;
                }
                if (((struct EffectParams *)(effect_ref(resource, entry->generalRef)))->groupMode != 3) {
#line 552
                    Shared_Particle *other;

                    for (other = ((Shared_Particle *)(sys->groups.head)); other != 0; other = ((Shared_Particle *)(other->groupNext))) {
#line 555
                        if (((uintptr_t)(other->desc))== ((uintptr_t)(effect->desc))) {
#line 556
                            break;
                        }
                    }
                    if (other != 0) {
                        List_InsertBeforeIntrusive(&sys->groups, other, effect);
                    } else if (((EffectEntry *)(effect->desc))->flags & 0x2000) {
#line 562
                        List_PrependIntrusive(&sys->groups, effect);
                    } else {
                        List_AppendIntrusive(&sys->groups, effect);
                    }
                    effect->flags |= 0x1000000;
                }
                if ((g_effectCallbackFlags[((struct EffectModel *)(effect_ref(resource, entry->impactRef)))->callbackKind].flags & 1) || kind == 104) {
#line 569
                    effect->collisionFlags |= 0x20000;
                }
                vel = &effect->inst.velocity;
                Graphu64_ScaleVector(vel, vel, g_particleInitialVelocityScale);
                if ((kind == 45 || kind == 79) && (sourceType = ((LevelActor *)(source))->kind) == 2) {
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
                    effect->handle = ((s32)(Gdynlight_AllocateWorldLight(&g_dynamicLightPool, entry->lightId)));
                } else {
                    effect->handle = 0;
                }
                if (!(effect->flags & 0x200000) && (sound = entry->sound) != 0) {
                    switch (effect->inst.type) {
                        case 34:
                        case 95:
                        case 96:
                            Particle_PlayAttachedSound(effect, sound);
                            break;
                        default:
                            G_SoundAt(sound, effect->inst.pos, -1);
                            break;
                    }
                }
                ((sys->last) = (effect));
#line 602
            }
        }
    }
    g_collisionCurrentActor = &g_currentActorInstance;
    return count;
}
