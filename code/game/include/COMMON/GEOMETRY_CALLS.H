#ifndef COMMON_GEOMETRY_CALLS_H
#define COMMON_GEOMETRY_CALLS_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

/* Geometry, collision and navigation point functions that other units call. Each declaration repeats its definition. */
typedef struct LevelActor LevelActor;
typedef struct Node75 Node75;
typedef struct SurfaceHit SurfaceHit;
typedef struct CQuatern_t CQuatern;
typedef struct CNavData_t CNavData;

extern f32 CPlane_GetSlopeAngle(SurfaceHit *p, f32 x0, f32 z0, f32 x1, f32 z1);
extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern f32 Graphu64_GetTrianglePlaneHeight(Node75 *node, f32 x, f32 z);
extern void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
extern s32 Graphu64_NextEventRandom(void);
extern s32 Graphu64_NextRandom(void);
extern s32 Portal_FindNearestPointIndex(CNavData *pointSet, void *point);
extern void *Portal_GetGraphPoint(void *table, int index);
extern CVector3 *Region_GetNodeNormal(CVector3 *out, Node75 *node);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern s32 Region_TestPolygonSlopeFlag(Node75 *polygon);
extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 pos, u32 *motionSettings, f32 frameStep);
extern s32 Visdata_TestBoxAgainstFrustum(f32 (*planes)[4], f32 *boxBounds);
#endif
