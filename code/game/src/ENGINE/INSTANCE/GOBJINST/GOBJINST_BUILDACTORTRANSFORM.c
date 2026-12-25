#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MODEL_RENDER.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "TYPES.H"
#include "ENGINE/INSTANCE/GOBJINST_BUILDACTORTRANSFORM.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "LISTS/LISTS.H"

extern s32 Cinema_IsSequenceInWindow(void);
extern CQuatern Gobjinst_BuildActorDirectionTilt(void *input);


extern void MultiplyQuaternions(CQuatern *productQuaternion, CQuatern *leftQuaternion, CQuatern *rightQuaternion);
extern void MatrixFromQuaternion(f32 *, f32 *);
extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
extern s32 Graphu64_LimitVectorLength(f32 *vectorComponents, f32 maximumLength);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(void *);


void Gobjinst_BuildActorTransform(struct LevelActor *levelActor, struct Dest *unusedBehavior) {
    CQuatern trig;
    CQuatern product;
    CQuatern copy;
    CQuatern *copy_ptr;
    CQuatern *product_ptr;
    char *transform;
    f32 scale;
    f32 sine;
    f32 angle;

    copy = ((struct LevelActor *)(levelActor))->rotation;
    copy_ptr = &copy;
    if (Cinema_IsSequenceInWindow() != 0) {
        copy = Gobjinst_BuildActorDirectionTilt(levelActor);
    }

    angle = ((struct LevelActor *)(levelActor))->yaw;
    scale = (0.5f);
    sine = sinf(angle * scale);
    trig.x = 0.0f;
    trig.y = sine;
    trig.z = 0.0f;
    angle = ((struct LevelActor *)(levelActor))->yaw * scale;
    g_turretAimSine = sine;
    trig.w = cosf(angle);

    product_ptr = &product;
    MultiplyQuaternions(product_ptr, &trig, copy_ptr);
    transform = &((struct LevelActor *)(levelActor))->transform[0];
    MatrixFromQuaternion(product_ptr, transform);
    ScaleMatrixLocal(transform, ((struct LevelActor *)(levelActor))->scale.x,
                    ((struct LevelActor *)(levelActor))->scale.y,
                    ((struct LevelActor *)(levelActor))->scale.z);
    Graphu64_LimitVectorLength(&((struct LevelActor *)(levelActor))->position0.x, 20000.0f);
    TranslateMatrix(transform, ((struct LevelActor *)(levelActor))->position0.x,
                   ((struct LevelActor *)(levelActor))->position0.y,
                   ((struct LevelActor *)(levelActor))->position0.z);
    SwapMatrixUpForward(transform);
}

void Gobjinst_NoOperation(void) {
}

void Gobjinst_QueueAnimation(void *actorStorage, unsigned int animationIndex)
{
  ((struct LevelActor *)(actorStorage))->currentTrack.next = (s16)animationIndex;
  ((struct LevelActor *)(actorStorage))->currentTrack.blending = 0;
  if ((((struct LevelActor *)(actorStorage))->currentTrack.current) != animationIndex)
  {
    ((struct LevelActor *)(actorStorage))->currentTrack.active = 1;
  }
}

void Gobjinst_RestartAnimation(void *actorAnimationState) {
    LevelActor *actor = actorAnimationState;
    actor->currentTrack.active = 1;
    actor->currentTrack.time = 0;
    actor->currentTrack.blending = 0;
    actor->flags = (s32)((u32)actor->flags & ~0x400U);
}

extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);


s32 Gobjinst_RequestAnimationKind(void *a, s32 c, s32 flag) {
    s32 selectedAnimation = Gobjinst_ChooseAnimationVariant(a, c, -1);

    if (selectedAnimation != -1) {
        return Gobjinst_RequestAnimationIndex(a, selectedAnimation, flag);
    }
    return 0;
}

extern void Gobjinst_QueueAnimation(void *actor, u32 animationId);

s32 Gobjinst_RequestAnimationIndex(void *levelActor, s32 animationIndex, s32 allowDuringBlend) {
    if (animationIndex < 0 || (allowDuringBlend == 0 && ((u32)((struct LevelActor *)(levelActor))->flags & 0x400U))) {
        return 0;
    }
    Gobjinst_QueueAnimation(levelActor, (u32) animationIndex);
    return 1;
}
#include "COMMON/GOBJINST_ANIMATION_KIND.H"
extern void Lists_ClearWeightedTable(WeightedTable *object);
extern s32 Gobjinst_ChooseAnimationVariant(void *owner, s32 animationKind, s32 excludedEntry);

s16 Gobjinst_ChooseAvailableAnimationKind(void *actor, s16 *callback, s32 excludedAnimation) {
    WeightedTable eligibleKinds;
    u16 animationKind;

    Lists_ClearWeightedTable(&eligibleKinds);
    animationKind = *(u16 *) callback;
    if (*callback != -1) {
        do {
            if (Gobjinst_ChooseAnimationVariant(actor, (s32) (s16) animationKind, excludedAnimation) != -1) {
                Lists_AppendWeightedEntry(&eligibleKinds, callback[0], callback[1]);
            }
            callback += 2;
            animationKind = *(u16 *) callback;
        } while (*callback != -1);
    }
    return Lists_ChooseWeightedTableEntry(&eligibleKinds);
}

extern void **Gobjinst_RequestAnimatedModelVariant(void *actor, int variantIndex);
extern s32 Gobjinst_BuildActorPose(LevelActor *actor, void *modelPack, void *model);
extern void Cache_UnlockResource(void *cache, void *resource);

s32 Gobjinst_BuildAnimatedPose(void *actorStorage, s32 resourceRequestMode)
{
  void *resource;
  void **entry;
  void *value;
  s32 result;
  result = 0;
  if ((u32)(((struct LevelActor *)(actorStorage))->flags) & 0x40000U)
  {
    resource = Cache_RequestResource(0, ((struct LevelActor *)(actorStorage))->resource, ((struct LevelActor *)(actorStorage))->resource, ((struct LevelActor *)(actorStorage))->resourceFlags, 0, 0, 0, (&g_actorAnimatedModelResourceTuning) + 4, resourceRequestMode);
    if (resource == 0)
    {
      return result;
    }
    entry = Gobjinst_RequestAnimatedModelVariant(actorStorage, ((struct LevelActor *)(actorStorage))->team);
    if (entry != 0)
    {
      value = *entry;
      result = Gobjinst_BuildActorPose(actorStorage, ((void *)(value)), GetPackSection(*(void **)resource, 0));
#line 161
      Cache_UnlockResource(0, (void *)entry);
    }
    Cache_UnlockResource(0, resource);
#line 164
  }
  return result;
}

void Gobjinst_RotatePoseMatrixBuffers(void *actorRenderState) {
    LevelActor *actor = actorRenderState;
    actor->alternateAnimationMatrices = actor->animationMatrices;
    actor->animationMatrices = NULL;
    actor->shadow = NULL;
    actor->flags = (s32)((u32)actor->flags & ~0x200U);
}

extern s32 g_lightingBufferIndex;
extern void GameObject_DrawActorShadow(char *obj, void *unused, char *info);
extern void Gobjinst_SpawnAnimatedModelViewEffect(void *actor, void *lookup);

void Gobjinst_DrawMaskedModel(struct LevelActor *actor,
                              struct Dest *unusedShadowContext,
                              struct ActorRenderSettings *renderSettings) {
    s8 index;

    index = ((struct LevelActor *)(actor))->team;
    /* The team is the bit of the part mask: no team (-1) and any other number without a bit draw nothing. */
    if (index >= 0 && index < 32) {
        ((struct LevelActor *)(actor))->behavior.handle = (s32)(1U << (u32)index);
        if (((struct ActorRenderSettings *)(renderSettings))->drawShadow != 0) {
            GameObject_DrawActorShadow(actor, NULL, renderSettings);
#line 191
        }
        if (*(s32 *)renderSettings != 0) {
            Geometry_DrawModelResource(((void **)(((struct ActorRenderSettings *)(renderSettings))->view)),
#line 195
                          ((void *)(((struct LevelActor *)(actor))->animationMatrices)), 1,
#line 196
                          &((LevelActor *)actor)->lighting[g_lightingBufferIndex],
                          0, ((struct LevelActor *)(actor))->renderPass);
            Gobjinst_SpawnAnimatedModelViewEffect(actor, renderSettings);
        }
    }
}


void Gobjinst_DrawMaskedModelWithLighting(void *actor, void *unusedShadowContext, void *renderSettings, Block24 *lighting) {
    s8 index;

    _Static_assert(sizeof(Block24) == sizeof(Shared_ParticleLighting), "lighting block size");
    __builtin_memcpy(&((LevelActor *)actor)->lighting[g_lightingBufferIndex], lighting, sizeof(Block24));
    index = ((struct LevelActor *)(actor))->team;
    if (index >= 0 && index < 32) {
        ((struct LevelActor *)(actor))->behavior.handle = (s32)(1U << (u32)index);
        if (((struct ActorRenderSettings *)(renderSettings))->drawShadow != 0) {
            GameObject_DrawActorShadow(actor, NULL, renderSettings);
#line 214
        }
        if (*(s32 *)renderSettings != 0) {
            Geometry_DrawModelResource(((void **)(((struct ActorRenderSettings *)(renderSettings))->view)),
#line 218
                          ((void *)(((struct LevelActor *)(actor))->animationMatrices)), 1,
#line 219
                          &((LevelActor *)actor)->lighting[g_lightingBufferIndex],
                          0, ((struct LevelActor *)(actor))->renderPass);
            Gobjinst_SpawnAnimatedModelViewEffect(actor, renderSettings);
        }
    }
}
