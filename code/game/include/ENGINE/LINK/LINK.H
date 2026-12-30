#ifndef ENGINE_LINK_LINK_H
#define ENGINE_LINK_LINK_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

void Link_ApplyPackedVertexDeltas(void *table, s32 count, CVector3 *vtx);
f32 Link_GetLightAnimationOffset(void *link);
#endif
