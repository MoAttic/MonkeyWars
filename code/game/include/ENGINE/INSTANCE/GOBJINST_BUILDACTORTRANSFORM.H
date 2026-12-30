#ifndef ENGINE_INSTANCE_GOBJINST_BUILDACTORTRANSFORM_H
#define ENGINE_INSTANCE_GOBJINST_BUILDACTORTRANSFORM_H
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
extern void Gobjinst_RestartAnimation(void *actorAnimationState);

#include "COMMON/ITEMRECAT20V1.H"
struct LevelActor;
struct Dest;
struct ActorRenderSettings;
void Gobjinst_DrawMaskedModel(struct LevelActor *actor, struct Dest *unusedShadowContext, struct ActorRenderSettings *renderSettings);
void Gobjinst_DrawMaskedModelWithLighting(void *actor, void *unusedShadowContext, void *renderSettings, Block24 *lighting);
void Gobjinst_QueueAnimation(void *actorStorage, unsigned int animationIndex);
void Gobjinst_RotatePoseMatrixBuffers(void *actorRenderState);
#endif
