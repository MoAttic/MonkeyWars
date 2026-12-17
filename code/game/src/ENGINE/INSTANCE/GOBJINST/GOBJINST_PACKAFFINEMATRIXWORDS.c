#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/LONE/ACTOR_DEFINITION_TABLE.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "FX/ACTOR_POSE_ANGLE_TABLE.H"
#include "particle/GOBJINST_PACKAFFINEMATRIXWORDS.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern f32 Gobjinst_GetActorHeight(FadedActorRenderView *actor);

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

extern SpawnedEffectMotionView *Particle_GetLastSpawnedEffect(void *system);

extern f32 Gobjinst_GetActorRadius(FadedActorRenderView *actor);

extern void Ghot_DispatchAttachmentEffects(void *effectAttachments, s32 attachmentsRemaining, void *attachmentMatrices, void *actor, void *attachmentNodes);


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_actorTypeOperations[];
#else
#line 26
extern void *g_actorTypeOperations[];
#endif


/* Applies a blast from a source to a body when an owner is given: the strength comes from the falloff table
 * g_boneTwistImpulseCurve indexed by the source's remaining charges, times 0.5 and 0.3 and the kind (-2 for kind 5);
 * the body's reversed velocity is placed in its offset transform, an impulse at the source position is
 * built by Graphu64_BuildAxisAngleMatrix and applied through Graphu64_MultiplyAffineMatrices, the velocity is restored onto the body, and
 * the source spends a charge when its owner matches. */








extern void CopyMatrix(void *, void *);

extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void Graphu64_BuildAxisAngleMatrix(f32 *, f32, f32, f32, f32);

extern void Graphu64_MultiplyAffineMatrices(BodyGobjinstApplyBoneTwistImpulse *, f32 *, f32 *);

/* The definition takes the blend as f32, so an s32 here sends the float in the wrong register on x86_64. */
extern void Graphu64_InterpolateQuaternionArc(void *out, f32 amount, void *firstQuaternion, void *secondQuaternion);

void Gobjinst_SpawnAnimatedModelViewEffect(FadedActorRenderView *actor, ResourceLookupPointerView *lookup) {
    CVector3 position;
    SpawnedEffectMotionView *effect;
    f32 scale;
    s32 *node;

    if (Geometry_GetViewEffect() != 0) {
#if __SIZEOF_POINTER__ > 4
        node = SetN64_GetPackSection(GUEST_GET(*GUEST_GET(lookup->value, N64cGuestPtr *), void *), 2);
#else
#line 61
        node = SetN64_GetPackSection(*lookup->value, 2);
#endif
#line 62
        if ((*node != 0) &&
            (*((s32 *)SetN64_GetPackSection(SetN64_GetPackSection(node, 0), 0)) & 0x8000)) {
            position = actor->position0;
            position.y += Gobjinst_GetActorHeight(actor) * g_maskedModelViewEffectTuning[0];
            Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, (struct EffectActor *)actor, 0, 0, 148,
                          actor->position1, actor->rotation, position, 0, -1, 0);
            effect = Particle_GetLastSpawnedEffect(&g_actorParticleEffectSystem);
            if (effect != 0) {
                scale = g_maskedModelViewEffectTuning[1];
                effect->radius = Gobjinst_GetActorRadius(actor) * scale;
                effect->height = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
}

void Gobjinst_DispatchAttachmentEffects(void *actor, void *modelPack, s32 attachmentMaskIndex, s32 boneMatrices)
{
    ActorMatrixPackFlagsView *object = actor;
  AttachmentEventTableView *attachmentTable;
  s32 attachmentCount;
  s32 mask = 1 << attachmentMaskIndex;
  char *attachmentEntries;
  if ((object->matrixPackFlags) & mask)
  {
    attachmentTable = SetN64_GetPackSection(modelPack, 3);
    attachmentCount = attachmentTable->entryCount;
    if (attachmentCount != 0)
    {
      attachmentEntries = &attachmentTable->entries;
      Ghot_DispatchAttachmentEffects(attachmentEntries, attachmentCount, GUEST_PTR(boneMatrices, void *), actor, SetN64_GetPackSection(modelPack, 5));
    }
  }
}

void *Gobjinst_GetActorTypeEntry(char *actorStorage)
{
    s32 type;
    s32 i;
    s32 count;
    s32 limit;
    char *object;
    ObjectList *list;

    ActorKindDefinitionPointerView *actor = (void *)actorStorage;

#if __SIZEOF_POINTER__ > 4
    type = *GUEST_GET(actor->definition, s32 *);
#else
#line 108
    type = *actor->definition;
#endif
#line 109
    if ((unsigned int)type >= 15) {
        return 0;
    }
    if (type == 11) {
        list = (ObjectList *)&g_playerViewRenderContext;
        count = list->count;
        i = 0;
        if (count > 0) {
            limit = count;
#if __SIZEOF_POINTER__ > 4
            object = GUEST_GET(list->objects, char *);
#else
#line 118
            object = list->objects;
#endif
#line 119
            do {
                if (object == actorStorage) {
                    return 0;
                }
                if ((char *)&((SharedPlayer *)object)->views1C.view2E8_27.weapon == actorStorage) {
                    return g_actorDefinitionTable;
                }
                i++;
                object += sizeof(SharedPlayer);
            } while (i < limit);
        }
    }
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_actorTypeOperations[type], void *);
#else
#line 131
    return g_actorTypeOperations[type];
#endif
}

void Gobjinst_ApplyBoneTwistImpulse(s32 unused, BoneTwistSourceView *source, BodyGobjinstApplyBoneTwistImpulse *body, s32 owner, s32 kind) {
    CVector3 velocity;
    CVector3 position;
    f32 impulse[16];
    f32 transform[16];
    f32 strength;
    f32 reverse;
    f32 multiplier;

    if (owner == 0) {
        return;
    }
    velocity.x = body->velocity.x;
    velocity.y = body->velocity.y;
    velocity.z = body->velocity.z;
    position = source->position;
    strength = g_boneTwistImpulseCurve[25 - source->charges] * 0.5f;
    strength *= 0.3f;
    if (kind == 5) {
        strength *= -2.0f;
    } else {
        strength *= kind;
    }
    CopyMatrix(transform, body);
    reverse = -1.0f;
    Graphu64_ScaleVector(&velocity, &velocity, reverse);
    TranslateMatrix(transform, velocity.x, velocity.y, velocity.z);
    Graphu64_BuildAxisAngleMatrix(impulse, strength, position.x, position.y, position.z);
    Graphu64_MultiplyAffineMatrices(body, transform, impulse);
    Graphu64_ScaleVector(&velocity, &velocity, reverse);
    TranslateMatrix(body, velocity.x, velocity.y, velocity.z);
    if (source->owner == owner) {
        source->charges--;
    }
}

/** Lerp a 3-component vector: out = a + t * (b - a). */
void Gobjinst_InterpolatePoseTranslation(void *outVector, f32 t, void *a, void *b) {
    CVector3 *out = outVector;
    CVector3 *start = a;
    CVector3 *end = b;
    out->x = start->x + (t * (end->x - start->x));
    out->y = start->y + (t * (end->y - start->y));
    out->z = start->z + (t * (end->z - start->z));
}

/** Lerp a 4-component vector: out = a + t * (b - a). */
void Gobjinst_InterpolatePoseRotation(void *cQuatern, f32 t, void *a, void *b) {
    CQuatern *out = cQuatern;
    CQuatern *left = a;
    CQuatern *right = b;

    out->x = left->x + (t * (right->x - left->x));
    out->y = left->y + (t * (right->y - left->y));
    out->z = left->z + (t * (right->z - left->z));
    out->w = left->w + (t * (right->w - left->w));
}

#if __SIZEOF_POINTER__ > 4
#include "PORT/ANIM_CLIP.H"

/* These three sample the pose track Gastate_PrepareAnimationFrames prepared: on a 64 bit host AnimInfo holds a token for the
 * native clip (shim/assets/anim_clip.h) and record numbers, so each reads the clip and never the guest resource. A joint the
 * clip does not hold, or a track with no clip, samples as the identity. */
void Gobjinst_SampleBoneTranslation(void *poseTrack, s32 boneIndex, void *outTranslation) {
    AnimInfo *o = poseTrack;
    CVector3 *out = outTranslation;
    unsigned int token = GUEST_GET_WORD(o->boneIndexPairs);
    short translation;
    short rotation;
    const float *a;
    const float *b;
    f32 scale;

    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    if (!n64c_anim_token_bone(token, (unsigned int)boneIndex, &translation, &rotation)) {
        return;
    }
    if (translation == -1) {
        a = n64c_anim_token_initial_position(token, (unsigned int)boneIndex);
        if (a != 0) {
            out->x = a[0];
            out->y = a[1];
            out->z = a[2];
        }
        return;
    }
    a = n64c_anim_token_translation(token, translation, (unsigned int)o->translationFirst);
    b = n64c_anim_token_translation(token, translation, (unsigned int)o->translationNext);
    if (a == 0 || b == 0) {
        return;
    }
    scale = o->frameBlend;
    out->x = a[0] + scale * (b[0] - a[0]);
    out->y = a[1] + scale * (b[1] - a[1]);
    out->z = a[2] + scale * (b[2] - a[2]);
}

void Gobjinst_SampleBoneRotation(void *poseTrack, s32 boneIndex, CQuatern *outRotation) {
    AnimInfo *o = poseTrack;
    unsigned int token = GUEST_GET_WORD(o->boneIndexPairs);
    short translation;
    short rotation;
    const float *a;
    const float *b;
    f32 scale;

    outRotation->x = 0.0f;
    outRotation->y = 0.0f;
    outRotation->z = 0.0f;
    outRotation->w = 1.0f;
    if (!n64c_anim_token_bone(token, (unsigned int)boneIndex, &translation, &rotation)) {
        return;
    }
    if (rotation == -1) {
        const short *initial = n64c_anim_token_initial_rotation(token, (unsigned int)boneIndex);

        scale = (3.0518509447574615e-05f);
        if (initial != 0) {
            outRotation->x = (f32)initial[0] * scale;
            outRotation->y = (f32)initial[1] * scale;
            outRotation->z = (f32)initial[2] * scale;
            outRotation->w = (f32)initial[3] * scale;
        }
        return;
    }
    a = n64c_anim_token_rotation(token, rotation, (unsigned int)o->rotationFirst);
    b = n64c_anim_token_rotation(token, rotation, (unsigned int)o->rotationNext);
    if (a == 0 || b == 0) {
        return;
    }
    scale = o->frameBlend;
    outRotation->x = a[0] + scale * (b[0] - a[0]);
    outRotation->y = a[1] + scale * (b[1] - a[1]);
    outRotation->z = a[2] + scale * (b[2] - a[2]);
    outRotation->w = a[3] + scale * (b[3] - a[3]);
}

void Gobjinst_SampleInterpolatedBoneRotation(BoneRotationTrackView *animation, s32 boneIndex, CQuatern *rotationOut) {
    BoneRotationTrackView *o = animation;
    unsigned int token = GUEST_GET_WORD(o->boneIndexPairs);
    short translation;
    short rotation;
    const float *a;
    const float *b;
    f32 scale;

    rotationOut->x = 0.0f;
    rotationOut->y = 0.0f;
    rotationOut->z = 0.0f;
    rotationOut->w = 1.0f;
    if (!n64c_anim_token_bone(token, (unsigned int)boneIndex, &translation, &rotation)) {
        return;
    }
    if (rotation == -1) {
        const short *initial = n64c_anim_token_initial_rotation(token, (unsigned int)boneIndex);

        scale = g_maskedModelViewEffectScale;
        if (initial != 0) {
            rotationOut->x = (f32)initial[0] * scale;
            rotationOut->y = (f32)initial[1] * scale;
            rotationOut->z = (f32)initial[2] * scale;
            rotationOut->w = (f32)initial[3] * scale;
        }
        return;
    }
    a = n64c_anim_token_rotation(token, rotation, (unsigned int)o->rotationFirst);
    b = n64c_anim_token_rotation(token, rotation, (unsigned int)o->rotationNext);
    if (a == 0 || b == 0) {
        return;
    }
    {
        f32 first[4] = {a[0], a[1], a[2], a[3]};
        f32 second[4] = {b[0], b[1], b[2], b[3]};

        Graphu64_InterpolateQuaternionArc(rotationOut, o->frameBlend, first, second);
    }
}
#else
#line 220
void Gobjinst_SampleBoneTranslation(void *poseTrack, s32 boneIndex, void *outTranslation) {
    AnimInfo *o = poseTrack;
    CVector3 *out = outTranslation;
#line 195
    BoneRotationIndexPair *indices = (void *)o->boneIndexPairs;
#line 196
    s16 idx;
    CROMInitialOrientation_t *recs;
    f32 *base;
    f32 *a;
    f32 scale;

    idx = indices[boneIndex].translation;
    if (idx == -1) {
#line 204
        recs = (void *)o->initialOrientations;
#line 205
        *out = recs[boneIndex].position;
        return;
    }
#line 208
    base = SetN64_GetPackSection(o->translationFrames, (s32) idx);
#line 209
    a = base + o->translationFirst;
    base = base + o->translationNext;

    scale = o->frameBlend;

    out->x = a[0] + scale * (base[0] - a[0]);
    out->y = a[1] + scale * (base[1] - a[1]);
    out->z = a[2] + scale * (base[2] - a[2]);
}

void Gobjinst_SampleBoneRotation(void *poseTrack, s32 boneIndex, CQuatern *outRotation) {
    char *o = (char *)poseTrack;
    s16 idx;
    char *rec;
    void *base;
    char *a;

#line 226
    idx = ((struct BoneRotationIndexPair *) (((AnimInfo *) o)->boneIndexPairs + (boneIndex * 4)))->rotationIndex;
#line 227
    if (idx == -1) {
        f32 scale;
#line 229
        rec = ((AnimInfo *)(o))->initialOrientations + boneIndex * sizeof(CROMInitialOrientation_t);
#line 230
        scale = (3.0518509447574615e-05f);
        outRotation->x = (f32)(((CROMInitialOrientation_t *)(rec))->m_RotX) * scale;
        outRotation->y = (f32)(((CROMInitialOrientation_t *)(rec))->m_RotY) * scale;
        outRotation->z = (f32)(((CROMInitialOrientation_t *)(rec))->m_RotZ) * scale;
        outRotation->w = (f32)(((CROMInitialOrientation_t *)(rec))->m_RotW) * scale;
        return;
    }
#line 237
    base = SetN64_GetPackSection(((AnimInfo *)(o))->rotationFrames, (s32)idx);
#line 238
    a = (char *)base + (((AnimInfo *)(o))->rotationFirst) * 4;
    base = (char *)base + (((AnimInfo *)(o))->rotationNext) * 4;
    {
        f32 scale;
        scale = ((AnimInfo *)(o))->frameBlend;
        outRotation->x = ((CQuatern *)(a))->x + scale * (((CQuatern *)(base))->x - ((CQuatern *)(a))->x);
        outRotation->y = ((CQuatern *)(a))->y + scale * (((CQuatern *)(base))->y - ((CQuatern *)(a))->y);
        outRotation->z = ((CQuatern *)(a))->z + scale * (((CQuatern *)(base))->z - ((CQuatern *)(a))->z);
        outRotation->w = ((CQuatern *)(a))->w + scale * (((CQuatern *)(base))->w - ((CQuatern *)(a))->w);
    }
}

void Gobjinst_SampleInterpolatedBoneRotation(BoneRotationTrackView *animation, s32 boneIndex, CQuatern *rotationOut) {
    BoneRotationTrackView *o = animation;
    BoneRotationIndexPair *indices;
    s16 idx;
    CROMInitialOrientation_t *rec;
    void *base;
    f32 scale;

#line 258
    indices = (void *)o->boneIndexPairs;
#line 259
    idx = indices[boneIndex].rotationIndex;
    if (idx == -1) {
#line 261
        rec = (void *)(o->initialOrientations + boneIndex * sizeof(CROMInitialOrientation_t));
#line 262
        scale = g_maskedModelViewEffectScale;
        rotationOut->x = (f32)rec->m_RotX * scale;
        rotationOut->y = (f32)rec->m_RotY * scale;
        rotationOut->z = (f32)rec->m_RotZ * scale;
        rotationOut->w = (f32)rec->m_RotW * scale;
        return;
    }
#line 269
    base = SetN64_GetPackSection(o->rotationFrames, (s32)idx);
#line 270
    Graphu64_InterpolateQuaternionArc(rotationOut, o->frameBlend,
                    (char *)base + o->rotationFirst * 4,
                    (char *)base + o->rotationNext * 4);
}
#endif

/* Converts the twelve used entries of a 4x4 float matrix to unsigned integers, splitting each pair into the high and low halfword arrays of a packed matrix and setting the final high word's low bit. Adapted from Graphu64_ConvertMatrixToFixed with the per-entry scale multiplies removed, the converted value scoped to each conversion block, and the g_affinePackUnsignedThresholdsRowZero thresholds changed. */
void Gobjinst_PackAffineMatrixWords(f32 *src, PackedMatrixWords *dst) {
#if RAGE_NATIVE_SETTINGS
    extern u32 n64c_f32_to_u32(f32);
    u32 *upper = dst->upper;
    u32 *lower = dst->lower;
    u32 a;
    u32 b;
    a = n64c_f32_to_u32(src[0]);
    b = n64c_f32_to_u32(src[1]);
    upper[0] = (a & 0xFFFF0000u) | (b >> 16);
    lower[0] = (a << 16) | (b & 0xFFFFu);
    a = n64c_f32_to_u32(src[2]);
    upper[1] = a & 0xFFFF0000u;
    lower[1] = a << 16;
    a = n64c_f32_to_u32(src[4]);
    b = n64c_f32_to_u32(src[5]);
    upper[2] = (a & 0xFFFF0000u) | (b >> 16);
    lower[2] = (a << 16) | (b & 0xFFFFu);
    a = n64c_f32_to_u32(src[6]);
    upper[3] = a & 0xFFFF0000u;
    lower[3] = a << 16;
    a = n64c_f32_to_u32(src[8]);
    b = n64c_f32_to_u32(src[9]);
    upper[4] = (a & 0xFFFF0000u) | (b >> 16);
    lower[4] = (a << 16) | (b & 0xFFFFu);
    a = n64c_f32_to_u32(src[10]);
    upper[5] = a & 0xFFFF0000u;
    lower[5] = a << 16;
    a = n64c_f32_to_u32(src[12]);
    b = n64c_f32_to_u32(src[13]);
    upper[6] = (a & 0xFFFF0000u) | (b >> 16);
    lower[6] = (a << 16) | (b & 0xFFFFu);
    a = n64c_f32_to_u32(src[14]);
    upper[7] = (a & 0xFFFF0000u) | 1u;
    lower[7] = a << 16;
#else
    u32 *upper = dst->upper;
    u32 *lower = dst->lower;
    s32 a;
    s32 b;
    { f32 value = (src[0]); if (!((g_affinePackUnsignedThresholdsRowZero[0]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsRowZero[0])); (a) |= 0x80000000; } };
    { f32 value = (src[1]); if (!((g_affinePackUnsignedThresholdsRowZero[1]) <= value)) { (b) = (s32)value; } else { (b) = (s32)(value - (g_affinePackUnsignedThresholdsRowZero[1])); (b) |= 0x80000000; } };
    *upper = (a & 0xFFFF0000) | ((u32)b >> 16);
    *lower = (a << 16) | (b & 0xFFFF);
    upper++;
    lower++;
    { f32 value = (src[2]); if (!((g_affinePackUnsignedThresholdsRowOne[0]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsRowOne[0])); (a) |= 0x80000000; } };
    *upper = a & 0xFFFF0000;
    *lower = a << 16;
    upper++;
    lower++;
    { f32 value = (src[4]); if (!((g_affinePackUnsignedThresholdsRowOne[1]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsRowOne[1])); (a) |= 0x80000000; } };
    { f32 value = (src[5]); if (!((g_affinePackUnsignedThresholdsRowTwo[0]) <= value)) { (b) = (s32)value; } else { (b) = (s32)(value - (g_affinePackUnsignedThresholdsRowTwo[0])); (b) |= 0x80000000; } };
    *upper = (a & 0xFFFF0000) | ((u32)b >> 16);
    *lower = (a << 16) | (b & 0xFFFF);
    upper++;
    lower++;
    { f32 value = (src[6]); if (!((g_affinePackUnsignedThresholdsRowTwo[1]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsRowTwo[1])); (a) |= 0x80000000; } };
    *upper = a & 0xFFFF0000;
    *lower = a << 16;
    upper++;
    lower++;
    { f32 value = (src[8]); if (!((g_affinePackUnsignedThresholdsRowThree[0]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsRowThree[0])); (a) |= 0x80000000; } };
    { f32 value = (src[9]); if (!((g_affinePackUnsignedThresholdsRowThree[1]) <= value)) { (b) = (s32)value; } else { (b) = (s32)(value - (g_affinePackUnsignedThresholdsRowThree[1])); (b) |= 0x80000000; } };
    *upper = (a & 0xFFFF0000) | ((u32)b >> 16);
    *lower = (a << 16) | (b & 0xFFFF);
    upper++;
    lower++;
    { f32 value = (src[10]); if (!((g_affinePackUnsignedThresholdsTranslationXY[0]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsTranslationXY[0])); (a) |= 0x80000000; } };
    *upper = a & 0xFFFF0000;
    *lower = a << 16;
    upper++;
    lower++;
    { f32 value = (src[12]); if (!((g_affinePackUnsignedThresholdsTranslationXY[1]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsTranslationXY[1])); (a) |= 0x80000000; } };
    { f32 value = (src[13]); if (!((g_affinePackUnsignedThresholdsTranslationZ[0]) <= value)) { (b) = (s32)value; } else { (b) = (s32)(value - (g_affinePackUnsignedThresholdsTranslationZ[0])); (b) |= 0x80000000; } };
    *upper = (a & 0xFFFF0000) | ((u32)b >> 16);
    *lower = (a << 16) | (b & 0xFFFF);
    upper++;
    lower++;
    { f32 value = (src[14]); if (!((g_affinePackUnsignedThresholdsTranslationZ[1]) <= value)) { (a) = (s32)value; } else { (a) = (s32)(value - (g_affinePackUnsignedThresholdsTranslationZ[1])); (a) |= 0x80000000; } };
    *upper = (a & 0xFFFF0000) | 1;
    *lower = a << 16;
#endif
}
