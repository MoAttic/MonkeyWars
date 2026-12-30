#ifndef SYSTEM_VISDATA_H
#define SYSTEM_VISDATA_H
#include "TYPES.H"
struct Frustum {
    f32 planes[6][4];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/LEVEL_ACTOR.H"
void Visdata_BuildFrustumPlanes(PlaneEquation *planes, CVector3 *eye, CVector3 *c0, CVector3 *c1, CVector3 *c2, CVector3 *c3);
void Visdata_BuildPlaneFromPoints(void *planeEquation, void *rightVector, void *middleVector, void *leftVector);
s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);
s32 Visdata_GetVisibilityCellState(ResourceBitGrid *resourceGrid, s32 cellX, s32 cellY);
s32 Visdata_ReadNextVisibilityBit(ResourceBitGrid *resourceGrid);
void Visdata_SelectVisibilityCell(ResourceBitGrid *resourceGrid, s32 x, s32 y);
s32 Visdata_TestPointsAgainstFivePlanes(Frustum *frustum, s32 count, CVector3 *points);
s32 Visdata_TestPointsAgainstFrustum(CQuatern *planes, s32 n, CVector3 *points);
int Visdata_TestVisibilityGridBit(ResourceBitGrid *g,int x,int y,int z);
#endif
