#ifndef FX_FX_DRAWCOLOREDRIBBON_H
#define FX_FX_DRAWCOLOREDRIBBON_H
#include "TYPES.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/EFFECTCONTRIBUTION.H"

/**
 * Lets a ribbon that shows a random frame draw a new one when an authored frame is due. The update of a tick calls it,
 * so every draw until the next authored frame shows the same frame.
 *
 * @param state Live ribbon with its pack record.
 */
void Fx_AdvanceRibbonFrame(ItemMenuRenderNode *state);
void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId);
void Fx_DetachParticleSwooshes(RibbonWorld *effectWorld, Shared_Particle *detachedEntity);
void Fx_DrawColoredRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera);
void Fx_DrawLinkedGeometry(RibbonWorld *pool, GameplayCamera *camera);
s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frame_count);

/**
 * Moves the points of every ribbon that several particles share to their particles and renews their life. It needs the
 * matrices the particles have on this tick.
 *
 * @param world The ribbons of the world.
 */
void Fx_StepLinkedRibbons(RibbonWorld *world);
#endif
