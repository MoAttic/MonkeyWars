#ifndef ENGINE_GREGION_GREGION_H
#define ENGINE_GREGION_GREGION_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

struct ModelTreeNode;

void Region_ComputePointBounds(f32 *pointBounds, s32 pointCount, CVector3 *pointCursor);
f32 Region_SetNodeGroupHeight(struct ModelTreeNode *modelTreeNode, f32 height);
#endif
