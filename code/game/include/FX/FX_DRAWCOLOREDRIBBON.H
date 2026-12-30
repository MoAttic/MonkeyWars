#ifndef FX_FX_DRAWCOLOREDRIBBON_H
#define FX_FX_DRAWCOLOREDRIBBON_H
#include "TYPES.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/EFFECTCONTRIBUTION.H"

void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId);
void Fx_DetachParticleSwooshes(RibbonWorld *effectWorld, Shared_Particle *detachedEntity);
void Fx_DrawColoredRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera);
void Fx_DrawLinkedGeometry(RibbonWorld *pool, GameplayCamera *camera);
s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frame_count);
#endif
