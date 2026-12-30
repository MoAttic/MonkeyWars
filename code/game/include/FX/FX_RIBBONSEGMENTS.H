#ifndef FX_FX_RIBBONSEGMENTS_H
#define FX_FX_RIBBONSEGMENTS_H
#include "TYPES.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local);
void Fx_DrawTexturedRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera);
void Fx_UpdateLinkedNodeTransforms(void *ownerChain);
s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
void Fx_UpdateRibbonMatrices(void *ribbon, void *camera);
#endif
