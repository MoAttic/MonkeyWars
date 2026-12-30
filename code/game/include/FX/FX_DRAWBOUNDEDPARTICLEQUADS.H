#ifndef FX_FX_DRAWBOUNDEDPARTICLEQUADS_H
#define FX_FX_DRAWBOUNDEDPARTICLEQUADS_H
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/ITEMRECAT20V1.H"

void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, void *actor, char *boneMatrices);
void Fx_AddParticleRibbonSamples(RibbonWorld *ribbonWorld, Shared_Particle *particle, PackedMatrixWords *packedMatrixWords);
void *Fx_AllocateRibbonSegment(RibbonWorld *ribbonWorld, void *ribbon);
void Fx_DrawBoundedParticleQuads(RibbonWorld *scene);
void Fx_FreeRibbonSegment(RibbonWorld *ribbonWorld, ItemMenuRenderNode *ribbon, RibbonSegment *segment);
#include "TYPES.H"
void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
void Fx_DrawRedParticleQuad(const void *matrixAddress);
void Fx_ResetRibbonVertexPool(void *object);
void Fx_UpdateEffectLists(void *owner);
#endif
